// Apagado y encendido de la pantalla. Al apagarla se baja la luz y se deja hecha una foto de la pantalla; al tocarla,
// la animación (core/encendido.h) la va descubriendo sobre un lienzo que LVGL copia tal cual. Mientras, una tapa opaca
// evita que LVGL dibuje lo que hay debajo y recoge los toques: el que enciende no pulsa ningún botón.
#include <esp_heap_caps.h>
#include <esp_timer.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "ui.h"

namespace espresso::ui {

namespace {
constexpr uint32_t APAGAR_MS = 450;
constexpr uint32_t FOTO_CADA_MS = 10000;  // apagada, la foto se rehace si cambió algo, sin prisa
constexpr uint32_t COMPONER_MS = 16;

bool trabajando(Paso p) {
  switch (p) {
    case Paso::Grano:
    case Paso::Molido:
    case Paso::Taza:
    case Paso::Extraccion:
    case Paso::Bascula:
    case Paso::CalCero:
    case Paso::CalGiro:
    case Paso::CalPurga: return true;
    default: return false;
  }
}

lv_indev_t* dedo() {
  lv_indev_t* in = nullptr;
  while ((in = lv_indev_get_next(in)) != nullptr)
    if (lv_indev_get_type(in) == LV_INDEV_TYPE_POINTER) return in;
  return nullptr;
}
}  // namespace

void Ui::soltar_dedo() {
  veto_swipe_ = true;
  if (pulsado_)
    if (lv_indev_t* in = dedo()) lv_indev_wait_release(in);
}

void Ui::reposo(uint32_t ms) {
  reposo_.minutos(ctx().apagar_min);
  Reposo::Entrada e;
  e.ms = ms;
  e.pulsado = pulsado_;
  e.trabajando = trabajando(v_.paso);
  e.peso = peso_;
  e.cambio_n = v_.cambio_n;
  const Reposo::Accion a = reposo_.mirar(e);
  if (ctx().apagar_ya) {
    ctx().apagar_ya = false;
    if (noche_ == Noche::No) {
      reposo_.apagar();
      apagar(ms);
    }
    return;
  }
  if (a == Reposo::Accion::Apagar) apagar(ms);
  else if (a != Reposo::Accion::Nada) encender(ms, a == Reposo::Accion::Encender);
}

void Ui::pintar_tapa(lv_event_t* e) {
  const Ui* u = static_cast<Ui*>(lv_event_get_user_data(e));
  const bool opaca = u->noche_ == Noche::Apagada || u->noche_ == Noche::Encendiendo;
  if (!opaca) return;
  if (lv_event_get_code(e) == LV_EVENT_COVER_CHECK) {
    lv_event_set_cover_res(e, LV_COVER_RES_COVER);
    return;
  }
  lv_layer_t* l = lv_event_get_layer(e);
  const lv_area_t a = {0, 0, ANCHO - 1, ALTO - 1};
  if (u->lienzo_ != nullptr) {
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = u->lienzo_;
    lv_draw_image(l, &d, &a);
  } else {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c(0);
    lv_draw_rect(l, &d, &a);
  }
}

void Ui::apagar(uint32_t ms) {
  soltar_dedo();
  if (tapa_ == nullptr) {
    tapa_ = lv_obj_create(pantalla_lv_);
    lv_obj_remove_style_all(tapa_);
    lv_obj_remove_flag(tapa_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(tapa_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(tapa_, 0, 0);
    lv_obj_set_size(tapa_, ANCHO, ALTO);
    lv_obj_add_event_cb(tapa_, &Ui::pintar_tapa, LV_EVENT_COVER_CHECK, this);
    lv_obj_add_event_cb(tapa_, &Ui::pintar_tapa, LV_EVENT_DRAW_MAIN, this);
  }
  noche_ = Noche::Apagando;
  noche_t0_ = ms;
}

void Ui::amanecer() {
  soltar_dedo();
  if (tapa_ != nullptr) lv_obj_delete(tapa_);
  tapa_ = nullptr;
  noche_ = Noche::No;
  luz_ = 1.f;
  forzar_ = true;
}

void Ui::encender(uint32_t ms, bool animado) {
  if (!animado || noche_ != Noche::Apagada || !hay_foto_ || enc_ == nullptr) {
    amanecer();
    return;
  }
  enc_->empezar(p0_.x, p0_.y);
  medida_ = Medida{0, 0, 0, medida_.foto_ms, 0, 0};
  noche_ = Noche::Encendiendo;
  noche_t0_ = ms;
  toque_enc_ = toque_;
  compuesto_ = ms - COMPONER_MS;
  luz_ = 1.f;
}

void Ui::hacer_foto(uint32_t ms) {
  if (foto_ == nullptr) foto_ = lv_draw_buf_create(ANCHO, ALTO, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
  if (enc_ == nullptr) {
    void* m = heap_caps_malloc(sizeof(Encendido), MALLOC_CAP_SPIRAM);
    if (m != nullptr) enc_ = new (m) Encendido();
  }
  foto_t_ = ms;
  if (foto_ == nullptr || lienzo_ == nullptr || enc_ == nullptr) return;  // sin memoria: se enciende sin animación
  const int64_t t = esp_timer_get_time();
  lv_obj_update_layout(raiz_);
  lv_obj_t* cv = lv_canvas_create(raiz_);
  lv_obj_add_flag(cv, LV_OBJ_FLAG_HIDDEN);
  lv_canvas_set_draw_buf(cv, foto_);
  lv_layer_t l;
  lv_canvas_init_layer(cv, &l);
  lv_obj_redraw(&l, raiz_);
  lv_canvas_finish_layer(cv, &l);
  lv_obj_delete(cv);
  hay_foto_ = true;
  medida_.foto_ms = (uint32_t) ((esp_timer_get_time() - t) / 1000);
}

void Ui::noche(uint32_t ms) {
  if (noche_ == Noche::Apagando) {
    const float p = (float) (ms - noche_t0_) / (float) APAGAR_MS;
    if (p < 1.f) {
      luz_ = (1.f - p) * (1.f - p);
      return;
    }
    luz_ = 0;
    noche_ = Noche::Apagada;
    hay_foto_ = false;
    if (lienzo_ == nullptr) lienzo_ = lv_draw_buf_create(ANCHO, ALTO, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
    if (lienzo_ != nullptr) std::memset(lienzo_->data, 0, (size_t) lienzo_->header.stride * ALTO);
    mostrar(flecha_, false);
    lv_obj_invalidate(tapa_);
    ult_vista_ = ms - VISTA_MS;
    return;
  }

  if (noche_ == Noche::Apagada) {
    if (ms - ult_vista_ < VISTA_MS) return;
    ult_vista_ = ms;
    ctx().flujo->vista(v_);
    if (actual_ == nullptr || v_.cambio_n != cambio_n_ || v_.paso != paso_actual_) {
      cambiar_pantalla(ms);
      hay_foto_ = false;
    }
    if (entrando_) {
      lv_obj_set_style_translate_y(raiz_, 0, 0);
      entrando_ = anima_prev_ = false;
    }
    const uint32_t f = firma(v_);
    if (!hay_foto_ || (f != foto_firma_ && ms - foto_t_ >= FOTO_CADA_MS)) {
      actual_->actualizar(v_);
      foto_firma_ = f;
      hacer_foto(ms);
    }
    return;
  }

  // Encendiendo
  if (ms - compuesto_ < COMPONER_MS) return;
  if (medida_.cuadros > 0 && ms - compuesto_ > medida_.pausa_ms) medida_.pausa_ms = ms - compuesto_;
  compuesto_ = ms;
  const float s = (float) (ms - noche_t0_) / 1000.f;
  // Otro toque se la salta
  if (Encendido::acabado(s) || (pulsado_ && toque_ != toque_enc_)) {
    medida_.ms = ms - noche_t0_;
    hay_medida_ = true;
    amanecer();
    return;
  }
  Encendido::Zona z[Encendido::MAX_ZONAS];
  const int64_t t = esp_timer_get_time();
  const int n = enc_->cuadro(s, reinterpret_cast<uint16_t*>(lienzo_->data), reinterpret_cast<uint16_t*>(foto_->data),
                             (int) lienzo_->header.stride / 2, z);
  const uint32_t us = (uint32_t) (esp_timer_get_time() - t);
  if (us > medida_.max_us) medida_.max_us = us;
  medida_.cuadros++;
  if (n == 0) return;
  // LVGL tarda casi 90 ms en copiar una imagen de pantalla entera; directa al panel va en una sola pasada
  if (ctx().enviar && lienzo_->header.stride == ANCHO * 2) {
    int y1 = ALTO, y2 = 0;
    for (int i = 0; i < n; i++) {
      y1 = std::min(y1, z[i].y1);
      y2 = std::max(y2, z[i].y2);
    }
    y1 &= ~1;  // dos filas = 45 líneas de caché justas
    const int64_t e = esp_timer_get_time();
    ctx().enviar(y1, y2, reinterpret_cast<uint16_t*>(lienzo_->data) + y1 * ANCHO);
    medida_.enviar_us = std::max(medida_.enviar_us, (uint32_t) (esp_timer_get_time() - e));
    return;
  }
  for (int i = 0; i < n; i++) {
    const lv_area_t a = {z[i].x1, z[i].y1, z[i].x2, z[i].y2};
    lv_obj_invalidate_area(tapa_, &a);
  }
}

bool Ui::sacar_medida(Medida& m) {
  if (!hay_medida_) return false;
  hay_medida_ = false;
  m = medida_;
  return true;
}

}  // namespace espresso::ui
