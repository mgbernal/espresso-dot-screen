// Pantalla «Al molino»: el dial de la Eureka como hay que dejarlo, cuánto girar desde el último café y, por si se deja
// en otro número, se gira con el dedo. Sale al retirar el grano y se va al volver a poner lo molido.
#include <cmath>
#include <cstdio>

#include "../core/giro_dedo.h"
#include "tiro_util.h"

namespace espresso::ui {

namespace {
using namespace tiro;

constexpr float PI_F = 3.14159265f;
constexpr int D = 480, R = D / 2;

// Esfera de 20 números con tres rayas entre cada dos; el número elegido queda abajo, en la punta azul. Los números van
// derechos (en el molino giran con el dial): así se leen todos. Un solo objeto que se repinta al cambiar el dial.
class Esfera {
 public:
  void crear(lv_obj_t* raiz, int x, int y) {
    obj_ = contenedor(raiz, x, y, D, D);
    lv_obj_remove_flag(obj_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(obj_, LV_OBJ_FLAG_CLICKABLE);  // y el dedo puede salirse sin soltarla (PRESS_LOCK, de serie)
    lv_obj_add_event_cb(
        obj_, [](lv_event_t* e) { static_cast<Esfera*>(lv_event_get_user_data(e))->pintar(e); }, LV_EVENT_DRAW_MAIN,
        this);
    for (lv_event_code_t k : {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
      lv_obj_add_event_cb(
          obj_, [](lv_event_t* e) { static_cast<Esfera*>(lv_event_get_user_data(e))->tocar(lv_event_get_code(e)); }, k,
          this);
  }
  bool tocada() const { return tocada_; }
  void poner(float numero) {
    if (numero == n_) return;
    n_ = numero;
    lv_obj_invalidate(obj_);
  }

 private:
  static void circulo(lv_layer_t* l, int cx, int cy, int r, uint32_t color) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c(color);
    d.radius = LV_RADIUS_CIRCLE;
    const lv_area_t a = {cx - r, cy - r, cx + r - 1, cy + r - 1};
    lv_draw_rect(l, &d, &a);
  }

  void tocar(lv_event_code_t k) {
    lv_indev_t* in = lv_indev_active();
    if (in == nullptr || k == LV_EVENT_RELEASED || k == LV_EVENT_PRESS_LOST) {
      tocada_ = false;
      return;
    }
    lv_point_t p;
    lv_area_t a;
    lv_indev_get_point(in, &p);
    lv_obj_get_coords(obj_, &a);
    const int x = p.x - (a.x1 + R), y = p.y - (a.y1 + R);
    if (k == LV_EVENT_PRESSED) {
      tocada_ = x * x + y * y <= (R + 10) * (R + 10);  // las esquinas del cuadrado no son dial
      if (tocada_) giro_.empieza((float) x, (float) y);
    } else if (tocada_) {
      if (const int n = giro_.mueve((float) x, (float) y)) flujo().dial_uso(n);
    }
  }

  void pintar(lv_event_t* e) {
    lv_layer_t* l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj_, &a);
    const int cx = a.x1 + R, cy = a.y1 + R;
    circulo(l, cx, cy, 234, 0x3A3A43);
    circulo(l, cx, cy, 226, 0x1C1C22);

    lv_draw_line_dsc_t r;
    lv_draw_line_dsc_init(&r);
    r.round_start = r.round_end = 1;
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.font = fnt(F38);
    t.color = c(col::BLANCO);
    t.align = LV_TEXT_ALIGN_CENTER;
    t.text_local = 1;
    const int lh = t.font ? lv_font_get_line_height(t.font) : 0;
    const int centro = t.font ? lh - t.font->base_line - (int) (0.29f * lh) : 0;  // de las cifras
    for (int i = 0; i < 80; i++) {
      const bool larga = i % 4 == 0;
      const float ang = ((float) i / 4.f - n_) * PI_F / 10.f;  // desde abajo, en el sentido del reloj
      const float sx = -std::sin(ang), sy = std::cos(ang);
      r.width = larga ? 5 : 3;
      r.color = c(larga ? col::BLANCO : col::TEXTO2);
      const float r0 = larga ? 146.f : 160.f, r1 = 178.f;
      r.p1 = {P(cx + r0 * sx), P(cy + r0 * sy)};
      r.p2 = {P(cx + r1 * sx), P(cy + r1 * sy)};
      lv_draw_line(l, &r);
      if (!larga || !t.font) continue;
      char b[4];
      std::snprintf(b, sizeof b, "%d", i / 4);
      t.text = b;
      const int x = (int) std::lround(cx + 203.f * sx), y = (int) std::lround(cy + 203.f * sy) - centro;
      const lv_area_t z = {x - 30, y, x + 29, y + lh - 1};
      lv_draw_label(l, &t, &z);
    }

    lv_draw_triangle_dsc_t p;
    lv_draw_triangle_dsc_init(&p);
    p.color = c(col::MOLIDO);
    p.p[0] = {P(cx - 26.f), P(cy + 112.f)};
    p.p[1] = {P(cx + 26.f), P(cy + 112.f)};
    p.p[2] = {P((float) cx), P(cy + 174.f)};
    lv_draw_triangle(l, &p);
    circulo(l, cx, cy, 134, col::SUPERFICIE);
  }

  lv_obj_t* obj_ = nullptr;
  float n_ = 0;
  GiroDedo giro_;
  bool tocada_ = false;
};

class PMolino : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    titulo_ = etiqueta(raiz, F40, col::BLANCO, "", 112, y_css(F40, 32), 400);
    gramos_ = etiqueta(raiz, F36, col::TEXTO3, "", 480, y_css(F36, 34), 200, LV_TEXT_ALIGN_RIGHT);
    esfera_.crear(raiz, 120, 76);

    // La ventanita roja del molino. Al tocarla, la vuelta siguiente
    vuelta_ = boton(raiz, "", Estilo::Secundario, 290, 212, 140, 48, []() { flujo().dial_vuelta(); }, F38);
    lv_obj_set_style_bg_color(vuelta_, c(0xC4122E), 0);
    lv_obj_set_style_radius(vuelta_, 10, 0);
    lv_obj_set_ext_click_area(vuelta_, 24);
    numero_ = etiqueta(raiz, F120, col::MOLIDO, "", 220, 0, 280, LV_TEXT_ALIGN_CENTER);
    centrar_y(numero_, 334);

    // Flecha del giro y texto, centrados juntos
    lv_obj_t* fila = contenedor(raiz, 24, 556, 672, 60);
    pasivo(fila);
    lv_obj_set_flex_flow(fila, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(fila, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(fila, 18, 0);
    flecha_ = contenedor(fila, 0, 0, 60, 60);
    pasivo(flecha_);
    arco_ = lv_arc_create(flecha_);
    lv_obj_remove_style_all(arco_);
    pasivo(arco_);
    lv_obj_set_size(arco_, 53, 53);
    lv_obj_set_style_arc_width(arco_, 7, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arco_, c(col::MOLIDO), LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arco_, true, LV_PART_MAIN);
    punta_ = linea(flecha_, punta_pts_, 3, 7, col::MOLIDO);
    giro_ = etiqueta(fila, F48, col::BLANCO, "", 0, 0);

    nota_ = etiqueta(raiz, F36, col::TEXTO3, "", 24, y_css(F36, 622), 672, LV_TEXT_ALIGN_CENTER);
    etiqueta(raiz, F36, col::BLANCO, "Muele y vuelve a ponerlo en la báscula", 24, y_css(F36, 672), 672,
             LV_TEXT_ALIGN_CENTER);
    avisos_.crear(raiz);
  }

  bool permite_volver_deslizando() const override { return !esfera_.tocada(); }

  void actualizar(const Flujo::Vista& v) override {
    texto(titulo_, v.titulo);
    texto(gramos_, v.objetivo_txt);
    esfera_.poner(v.dial - 20.f * (float) v.dial_vuelta);
    texto(boton_etiqueta(vuelta_), "Vuelta " + std::to_string(v.dial_vuelta));
    texto(numero_, v.dial_num_txt);
    texto(giro_, v.dial_giro_txt);
    texto(nota_, v.dial_nota);
    mostrar(flecha_, v.dial_lado != 0);
    if (v.dial_lado != 0 && v.dial_lado != lado_) {
      lado_ = v.dial_lado;
      const bool der = lado_ > 0;
      auto x = [der](int n) { return P((float) (der ? n : 60 - n)); };
      lv_obj_set_pos(arco_, der ? 3 : 4, 4);
      if (der) lv_arc_set_bg_angles(arco_, 155, 14);
      else lv_arc_set_bg_angles(arco_, 166, 25);
      punta_pts_[0] = {x(40), P(30)};
      punta_pts_[1] = {x(51), P(39)};
      punta_pts_[2] = {x(58), P(26)};
      lv_line_set_points(punta_, punta_pts_, 3);
    }
    avisos_.actualizar(v);
  }

 private:
  lv_obj_t *titulo_ = nullptr, *gramos_ = nullptr, *vuelta_ = nullptr, *numero_ = nullptr, *flecha_ = nullptr,
           *arco_ = nullptr, *punta_ = nullptr, *giro_ = nullptr, *nota_ = nullptr;
  lv_point_precise_t punta_pts_[3] = {};
  int lado_ = 0;
  Esfera esfera_;
  Avisos avisos_;
};

}  // namespace

Pantalla* nueva_al_molino() { return new PMolino(); }

}  // namespace espresso::ui
