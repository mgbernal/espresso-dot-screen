// Pantalla Dosis (tablero «receta» del diseño). Posiciones del diseño: margen 40 px, filas en y = 16, 132, 269, 386, 604.
#include "ui.h"

#include <cmath>

namespace espresso::ui {

namespace {

class PDosis : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    // ---- Fila de arriba: café en uso (→ Tu café), volumen, Molino ----
    lv_obj_t* cafe = contenedor(raiz, 40, 16, 330, 92);
    lv_obj_add_flag(cafe, LV_OBJ_FLAG_CLICKABLE);
    nombre_ = etiqueta(cafe, F44, col::BLANCO, "", 0, 4);
    dot_ = etiqueta(cafe, F36, col::TEXTO3, "", 0, 54);
    al_pulsar(cafe, []() { flujo().abrir(Paso::Cafes); });

    lv_obj_t* vol = lv_obj_create(raiz);
    lv_obj_remove_style_all(vol);
    lv_obj_remove_flag(vol, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(vol, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(vol, 394, 16);
    lv_obj_set_size(vol, 92, 92);
    lv_obj_set_style_radius(vol, 16, 0);
    lv_obj_set_style_bg_color(vol, c(col::SUPERFICIE), 0);
    lv_obj_set_style_bg_opa(vol, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_opa(vol, LV_OPA_70, LV_STATE_PRESSED);
    altavoz_ = linea(vol, ALT_PTS, 7);
    onda1_ = linea(vol, ONDA1_PTS, 5);
    onda2_ = linea(vol, ONDA2_PTS, 5);
    mudo_ = linea(vol, MUDO_PTS, 2);
    // La cruz son dos trazos: el segundo va en otra línea
    mudo2_ = linea(vol, MUDO2_PTS, 2);
    // LVGL envía CLICKED también al soltar tras una pulsación larga: la larga no debe cambiar además el volumen.
    lv_obj_add_event_cb(vol, [](lv_event_t* e) { static_cast<PDosis*>(lv_event_get_user_data(e))->vol_larga_ = false; },
                        LV_EVENT_PRESSED, this);
    al_pulsar(vol, [this]() {
      if (vol_larga_) {
        vol_larga_ = false;
        return;
      }
      Contexto& x = ctx();
      x.volumen = x.volumen == 0 ? 5 : (x.volumen <= 5 ? 10 : 0);  // mudo -> medio -> máximo -> mudo
      aplicar_volumen();
    });
    al_mantener(vol, [this]() {
      vol_larga_ = true;
      flujo().abrir(Paso::Sonidos);
    });  // pulsación larga: pantalla de sonidos

    boton(raiz, "Molino", Estilo::Secundario, 510, 16, 170, 92, []() { flujo().abrir(Paso::CalInicio); }, F38);

    // ---- Dosis grande con − y + ----
    boton_signo(raiz, false, 40, 132, 112, 56, []() { flujo().dosis_delta(-1); });
    boton_signo(raiz, true, 568, 132, 112, 56, []() { flujo().dosis_delta(1); });
    dosis_ = numero_grande(raiz, F184, F72, col::GRANO, "g", 152, 188, 416);

    // ---- Barra dosis (verde, «Guardar») / bebida (ámbar) ----
    // Cada zona recorta en recto un fondo redondeado del ancho de la barra entera: esquinas suaves solo por fuera
    lv_obj_t* barra = contenedor(raiz, 40, 269, 640, 92);
    lv_obj_add_flag(barra, LV_OBJ_FLAG_CLICKABLE);
    zona_amb_ = contenedor(barra, 0, 0, 640, 92);
    pasivo(zona_amb_);
    amb_fondo_ = contenedor(zona_amb_, 0, 0, 640, 92, col::BEBIDA, 16);
    pasivo(amb_fondo_);
    amb_txt_ = etiqueta(zona_amb_, F38, col::TEXTO_OSCURO, "", 0, 0);
    lv_obj_center(amb_txt_);
    guardar_ = contenedor(barra, 0, 0, 320, 92);
    lv_obj_add_flag(guardar_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* verde = contenedor(guardar_, 0, 0, 640, 92, col::GRANO, 16);
    pasivo(verde);
    auto pulsado = [](lv_event_t* e) {
      const bool si = lv_event_get_code(e) == LV_EVENT_PRESSED;
      lv_obj_set_style_bg_opa(static_cast<lv_obj_t*>(lv_event_get_user_data(e)), si ? LV_OPA_70 : LV_OPA_COVER, 0);
    };
    for (lv_event_code_t k : {LV_EVENT_PRESSED, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
      lv_obj_add_event_cb(guardar_, pulsado, k, verde);
    guardar_txt_ = etiqueta(guardar_, F38, col::TEXTO_OSCURO, "", 0, 0);
    lv_obj_center(guardar_txt_);
    al_pulsar(guardar_, []() { flujo().guardar_dosis(); });

    // ---- Ratio: − deslizador + y atajos ----
    boton_signo(raiz, false, 40, 386, 92, 16, []() { flujo().ratio_delta(-1); });
    boton_signo(raiz, true, 588, 386, 92, 16, []() { flujo().ratio_delta(1); });
    deslizador_ = lv_slider_create(raiz);
    lv_obj_remove_style_all(deslizador_);
    lv_obj_set_pos(deslizador_, 144, 424);
    lv_obj_set_size(deslizador_, 432, 16);
    lv_slider_set_range(deslizador_, 10, 30);
    lv_obj_set_style_bg_color(deslizador_, c(col::PISTA), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(deslizador_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(deslizador_, 8, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(deslizador_, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(deslizador_, c(col::BEBIDA), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(deslizador_, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_radius(deslizador_, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(deslizador_, 20, LV_PART_KNOB);  // 16 + 2·20 = 56 px
    lv_obj_set_ext_click_area(deslizador_, 38);
    lv_obj_add_event_cb(deslizador_, &PDosis::cb_deslizador, LV_EVENT_VALUE_CHANGED, nullptr);

    static const float R[4] = {1.5f, 2.f, 2.5f, 3.f};
    static const char* const N[4] = {"1:1,5", "1:2", "1:2,5", "1:3"};
    static const int X[4] = {223, 317, 411, 505};
    for (int i = 0; i < 4; i++) {
      const float r = R[i];
      atajo_[i] = boton(raiz, N[i], Estilo::Secundario, X[i], 488, 86, 92, [r]() { flujo().ratio_set(r); }, F38);
      sel_[i] = false;
    }

    // ---- Pesar el grano ----
    // El propio botón dice si está la báscula: sin ella no se puede empezar
    empezar_ = boton(raiz, "Pesar el grano", Estilo::Primario, 40, 604, 432, 96, []() { flujo().empezar(); }, F44);
    lv_obj_align(boton_etiqueta(empezar_), LV_ALIGN_CENTER, 0, -20);
    bascula_ = etiqueta(empezar_, F36, col::TEXTO_OSCURO, "Báscula conectada", 0, 0);
    lv_obj_align(bascula_, LV_ALIGN_CENTER, 0, 24);
    // Báscula normal, sin café de por medio
    boton(raiz, "Solo pesar", Estilo::Secundario, 488, 604, 192, 96, []() { flujo().abrir(Paso::Bascula); }, F40);

    aplicar_volumen();
  }

  void actualizar(const Flujo::Vista& v) override {
    texto(nombre_, v.cafe_nombre + " \xE2\x80\xBA");  // ›
    texto(dot_, v.dot_txt);
    color_texto(dot_, v.dot_color ? v.dot_color : col::TEXTO3);
    texto(dosis_.num, v.dosis_txt);
    if ((int) v.bascula != hay_) {
      hay_ = v.bascula;
      boton_estilo(empezar_, v.bascula ? Estilo::Primario : Estilo::Secundario);
      texto(boton_etiqueta(empezar_), v.bascula ? "Pesar el grano" : "Enciende la báscula");
      texto(bascula_, v.bascula ? "Báscula conectada" : "Báscula sin conexión");
      color_texto(bascula_, v.bascula ? col::TEXTO_OSCURO : col::ERROR);
    }

    int gw = (int) std::lround(6.4f * v.pct_dosis);
    if (gw < 120) gw = 120;
    if (gw > 520) gw = 520;
    if (gw != gw_) {
      gw_ = gw;
      lv_obj_set_width(guardar_, gw);
      lv_obj_set_x(zona_amb_, gw);
      lv_obj_set_width(zona_amb_, 640 - gw);
      lv_obj_set_x(amb_fondo_, -gw);
    }
    texto(guardar_txt_, v.guardar_txt);
    texto(amb_txt_, v.ratio_txt + " \xC2\xB7 " + v.meta_txt + " g en taza");  // ·

    if (!lv_slider_is_dragged(deslizador_)) {
      const int val = (int) std::lround(v.ratio * 10.f);
      if (lv_slider_get_value(deslizador_) != val) lv_slider_set_value(deslizador_, val, LV_ANIM_OFF);
    }
    static const float R[4] = {1.5f, 2.f, 2.5f, 3.f};
    for (int i = 0; i < 4; i++) {
      const bool s = std::fabs(v.ratio - R[i]) < 0.05f;
      if (s != sel_[i]) {
        sel_[i] = s;
        boton_estilo(atajo_[i], s ? Estilo::Molido : Estilo::Secundario);
      }
    }
  }

 private:
  static void cb_deslizador(lv_event_t* e) {
    lv_obj_t* sl = static_cast<lv_obj_t*>(lv_event_get_target(e));
    flujo().ratio_set((float) lv_slider_get_value(sl) / 10.f);
  }

  // Línea de ancho 4 con puntos de un cuadro de 52x52 colocado en (20, 20) del botón.
  static lv_obj_t* linea(lv_obj_t* padre, const lv_point_precise_t* pts, uint32_t n) {
    lv_obj_t* l = lv_line_create(padre);
    lv_obj_remove_style_all(l);
    pasivo(l);
    lv_obj_set_pos(l, 20, 20);
    lv_line_set_points(l, pts, n);
    lv_obj_set_style_line_width(l, 4, 0);
    lv_obj_set_style_line_color(l, c(col::BLANCO), 0);
    lv_obj_set_style_line_rounded(l, true, 0);
    return l;
  }

  void aplicar_volumen() {
    const uint8_t n = ctx().volumen;
    mostrar(onda1_, n >= 1);
    mostrar(onda2_, n >= 6);
    mostrar(mudo_, n == 0);
    mostrar(mudo2_, n == 0);
  }

  // Dibujo del altavoz (viewBox 52x52 del diseño)
  static constexpr lv_point_precise_t ALT_PTS[7] = {{6, 20}, {15, 20}, {26, 10}, {26, 42}, {15, 32}, {6, 32}, {6, 20}};
  static constexpr lv_point_precise_t ONDA1_PTS[5] = {{33, 20}, {37, 23}, {38, 26}, {37, 29}, {33, 32}};
  static constexpr lv_point_precise_t ONDA2_PTS[5] = {{39, 13}, {46, 18}, {48, 26}, {46, 34}, {39, 39}};
  static constexpr lv_point_precise_t MUDO_PTS[2] = {{34, 20}, {46, 32}};
  static constexpr lv_point_precise_t MUDO2_PTS[2] = {{46, 20}, {34, 32}};

  lv_obj_t *nombre_ = nullptr, *dot_ = nullptr, *altavoz_ = nullptr, *onda1_ = nullptr, *onda2_ = nullptr,
           *mudo_ = nullptr, *mudo2_ = nullptr;
  NumeroGrande dosis_;
  int gw_ = -1, hay_ = -1;
  lv_obj_t *empezar_ = nullptr, *bascula_ = nullptr;
  lv_obj_t *zona_amb_ = nullptr, *amb_fondo_ = nullptr, *amb_txt_ = nullptr, *guardar_ = nullptr, *guardar_txt_ = nullptr,
           *deslizador_ = nullptr;
  lv_obj_t* atajo_[4] = {};
  bool sel_[4] = {};
  bool vol_larga_ = false;  // la pulsación en curso en el botón de volumen ya fue larga: se ignora su CLICKED
};

}  // namespace

Pantalla* nueva_dosis() { return new PDosis(); }

}  // namespace espresso::ui
