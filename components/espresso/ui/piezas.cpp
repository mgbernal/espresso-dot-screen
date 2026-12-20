#include "piezas.h"

#include <cstring>

namespace espresso::ui {

namespace {
constexpr int PX[F_N] = {36, 38, 40, 44, 48, 52, 56, 62, 64, 72, 76, 88, 104, 116, 80, 120, 184, 208, 260, 300, 320};

struct Accion {
  std::function<void()> f;
};
void cb_accion(lv_event_t* e) {
  auto* a = static_cast<Accion*>(lv_event_get_user_data(e));
  if (a != nullptr && a->f) a->f();
}
void cb_libera(lv_event_t* e) { delete static_cast<Accion*>(lv_event_get_user_data(e)); }

void base(lv_obj_t* o) {
  lv_obj_remove_style_all(o);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}
}  // namespace

int px(Fte f) { return f < F_N ? PX[f] : 40; }
const lv_font_t* fnt(Fte f) { return f < F_N ? ctx().fuentes[f] : nullptr; }

Contexto& ctx() {
  static Contexto c;
  return c;
}

float suave(float p) {
  if (p <= 0) return 0;
  if (p >= 1) return 1;
  const float q = 1.f - p;
  return 1.f - q * q * q;
}

lv_obj_t* contenedor(lv_obj_t* padre, int x, int y, int w, int h, uint32_t fondo, int radio) {
  lv_obj_t* o = lv_obj_create(padre);
  base(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  if (fondo != SIN_FONDO) {
    lv_obj_set_style_bg_color(o, c(fondo), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  }
  // Sin clip_corner: obliga a LVGL a dibujar el objeto y sus hijos en capas aparte, lo más caro que hay en el P4
  if (radio > 0) lv_obj_set_style_radius(o, radio, 0);
  return o;
}

void pasivo(lv_obj_t* o) {
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

lv_obj_t* etiqueta(lv_obj_t* padre, Fte f, uint32_t color, const char* txt, int x, int y, int ancho,
                   lv_text_align_t alin) {
  lv_obj_t* l = lv_label_create(padre);
  lv_obj_remove_style_all(l);
  pasivo(l);
  if (const lv_font_t* ft = fnt(f)) lv_obj_set_style_text_font(l, ft, 0);
  lv_obj_set_style_text_color(l, c(color), 0);
  lv_obj_set_style_text_align(l, alin, 0);
  lv_obj_set_pos(l, x, y);
  if (ancho > 0) lv_obj_set_width(l, ancho);
  lv_label_set_text(l, txt);
  return l;
}

void texto(lv_obj_t* l, const char* s) {
  const char* actual = lv_label_get_text(l);
  if (actual != nullptr && strcmp(actual, s) == 0) return;
  lv_label_set_text(l, s);
}
void texto(lv_obj_t* l, const std::string& s) { texto(l, s.c_str()); }

void color_texto(lv_obj_t* l, uint32_t rgb) {
  const lv_color_t actual = lv_obj_get_style_text_color(l, LV_PART_MAIN);
  if (lv_color_eq(actual, c(rgb))) return;
  lv_obj_set_style_text_color(l, c(rgb), 0);
}
void color_fondo(lv_obj_t* o, uint32_t rgb) {
  const lv_color_t actual = lv_obj_get_style_bg_color(o, LV_PART_MAIN);
  if (lv_color_eq(actual, c(rgb))) return;
  lv_obj_set_style_bg_color(o, c(rgb), 0);
}
void mostrar(lv_obj_t* o, bool visible) {
  const bool oculto = lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN);
  if (visible && oculto) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
  if (!visible && !oculto) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}
void fijar_ancho(lv_obj_t* o, int w) {
  if (lv_obj_get_width(o) != w) lv_obj_set_width(o, w);
}

namespace {
// Distancia desde la parte alta de la línea al centro de las cifras (altura de cifra ~0,58 de la línea).
int centro_cifras(const lv_font_t* ft) {
  const int lh = lv_font_get_line_height(ft);
  return lh - ft->base_line - (int) (0.29f * lh);
}
}  // namespace

// Distancia desde el borde inferior de la línea hasta el pie de las cifras (la línea base de «0»), medida con el glifo
// real: con las cajas de línea alineadas por abajo, restar esto entre dos fuentes alinea sus líneas base.
int bajo_cifras(const lv_font_t* ft) {
  lv_font_glyph_dsc_t g;
  int ofs = 0;
  if (lv_font_get_glyph_dsc(ft, &g, '0', 0)) ofs = g.ofs_y;
  return ft->base_line + ofs;
}

void centrar_y(lv_obj_t* l, int cy) {
  const lv_font_t* ft = lv_obj_get_style_text_font(l, LV_PART_MAIN);
  if (ft == nullptr) return;
  lv_obj_set_y(l, cy - centro_cifras(ft));
}

void al_pulsar(lv_obj_t* o, std::function<void()> f) {
  auto* a = new Accion{std::move(f)};
  lv_obj_add_event_cb(o, cb_accion, LV_EVENT_CLICKED, a);
  lv_obj_add_event_cb(o, cb_libera, LV_EVENT_DELETE, a);
}
void al_repetir(lv_obj_t* o, std::function<void()> f) {
  auto* a = new Accion{std::move(f)};
  lv_obj_add_event_cb(o, cb_accion, LV_EVENT_SHORT_CLICKED, a);
  lv_obj_add_event_cb(o, cb_accion, LV_EVENT_LONG_PRESSED, a);  // un toque lento, soltado antes de la primera repetición
  lv_obj_add_event_cb(o, cb_accion, LV_EVENT_LONG_PRESSED_REPEAT, a);
  lv_obj_add_event_cb(o, cb_libera, LV_EVENT_DELETE, a);
}
void al_mantener(lv_obj_t* o, std::function<void()> f) {
  auto* a = new Accion{std::move(f)};
  lv_obj_add_event_cb(o, cb_accion, LV_EVENT_LONG_PRESSED, a);
  lv_obj_add_event_cb(o, cb_libera, LV_EVENT_DELETE, a);
}

void boton_estilo(lv_obj_t* b, Estilo e) {
  uint32_t fondo = col::SUPERFICIE, txt = col::BLANCO;
  switch (e) {
    case Estilo::Primario: fondo = col::BLANCO; txt = col::TEXTO_OSCURO; break;
    case Estilo::Secundario: break;
    case Estilo::Grano: fondo = col::GRANO; txt = col::TEXTO_OSCURO; break;
    case Estilo::Molido: fondo = col::MOLIDO; txt = col::TEXTO_OSCURO; break;
    case Estilo::Bebida: fondo = col::BEBIDA; txt = col::TEXTO_OSCURO; break;
    case Estilo::Error: fondo = col::ERROR; txt = col::TEXTO_OSCURO; break;
    case Estilo::Transparente: fondo = col::FONDO; txt = col::BLANCO; break;
  }
  lv_obj_set_style_bg_color(b, c(fondo), 0);
  lv_obj_set_style_bg_opa(b, e == Estilo::Transparente ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
  lv_obj_set_style_bg_opa(b, e == Estilo::Transparente ? LV_OPA_20 : LV_OPA_70, LV_STATE_PRESSED);
  lv_obj_t* l = boton_etiqueta(b);
  if (l != nullptr) lv_obj_set_style_text_color(l, c(txt), 0);
}

lv_obj_t* boton_etiqueta(lv_obj_t* b) {
  return lv_obj_get_child(b, 0);  // la etiqueta es siempre el primer hijo (ver boton())
}

lv_obj_t* boton(lv_obj_t* padre, const char* txt, Estilo e, int x, int y, int w, int h, std::function<void()> accion,
                Fte f) {
  lv_obj_t* b = lv_obj_create(padre);
  base(b);
  lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_radius(b, 16, 0);
  lv_obj_t* l = lv_label_create(b);
  lv_obj_remove_style_all(l);
  pasivo(l);
  if (const lv_font_t* ft = fnt(f)) lv_obj_set_style_text_font(l, ft, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  boton_estilo(b, e);
  if (accion) al_pulsar(b, std::move(accion));
  return b;
}

lv_obj_t* boton_signo(lv_obj_t* padre, bool mas, int x, int y, int d, int radio, std::function<void()> accion) {
  lv_obj_t* b = lv_obj_create(padre);
  base(b);
  lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, d, d);
  lv_obj_set_style_radius(b, radio, 0);
  lv_obj_set_style_bg_color(b, c(col::SUPERFICIE), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_70, LV_STATE_PRESSED);
  const int largo = d * 36 / 100, grosor = d >= 100 ? 8 : 6;
  lv_obj_t* h = contenedor(b, (d - largo) / 2, (d - grosor) / 2, largo, grosor, col::BLANCO, grosor / 2);
  pasivo(h);
  if (mas) {
    lv_obj_t* v = contenedor(b, (d - grosor) / 2, (d - largo) / 2, grosor, largo, col::BLANCO, grosor / 2);
    pasivo(v);
  }
  if (accion) al_repetir(b, std::move(accion));
  return b;
}

NumeroGrande numero_grande(lv_obj_t* padre, Fte fnum, Fte funi, uint32_t color, const char* unidad, int x, int cy,
                           int w) {
  NumeroGrande n;
  n.fila = contenedor(padre, x, 0, w, 0);
  lv_obj_set_height(n.fila, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(n.fila, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(n.fila, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  lv_obj_set_style_pad_column(n.fila, 8, 0);
  lv_obj_remove_flag(n.fila, LV_OBJ_FLAG_CLICKABLE);
  n.num = etiqueta(n.fila, fnum, color, "0", 0, 0);
  if (unidad != nullptr && unidad[0] != 0) {
    n.unidad = etiqueta(n.fila, funi, color, unidad, 0, 0);
    const lv_font_t *a = fnt(fnum), *b = fnt(funi);
    if (a != nullptr && b != nullptr) {  // misma línea base (la de las cifras) para número y unidad
      const int dif = bajo_cifras(a) - bajo_cifras(b);
      if (dif != 0) lv_obj_set_style_translate_y(n.unidad, -dif, 0);
    }
  }
  if (const lv_font_t* ft = fnt(fnum))  // la fila toma la altura del número: sus cifras quedan en cy
    lv_obj_set_y(n.fila, cy - centro_cifras(ft));
  return n;
}

PasoValor paso_valor(lv_obj_t* padre, int x, int y, int w, int d, Fte fvalor, uint32_t color_valor,
                     std::function<void()> menos, std::function<void()> mas) {
  PasoValor p;
  p.menos = boton_signo(padre, false, x, y, d, d >= 100 ? d / 2 : 16, std::move(menos));
  p.mas = boton_signo(padre, true, x + w - d, y, d, d >= 100 ? d / 2 : 16, std::move(mas));
  p.valor = etiqueta(padre, fvalor, color_valor, "", x + d, 0, w - 2 * d, LV_TEXT_ALIGN_CENTER);
  centrar_y(p.valor, y + d / 2);
  return p;
}

}  // namespace espresso::ui
