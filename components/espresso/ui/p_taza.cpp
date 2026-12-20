// Pantalla «Pon la taza» (tableros 3 y 3b): taza dibujada con objetos que baja al detectarse, marca de visto que se
// dibuja, brillo de la base y gotas cuando cae la primera gota.
#include <cmath>

#include "tiro_util.h"

namespace espresso::ui {

namespace {
using namespace tiro;

constexpr uint32_t APAGADO = 0xA2A2A8;  // la taza sin detectar (blanco ~60 % sobre el fondo; el 45 % del diseño se ve azulado)
constexpr int DY = -40;                  // todo el dibujo sube 40 px respecto al diseño: la base queda a >= 16 px del botón (y 604)
constexpr float DESCENSO_S = 0.5f, MARCA_S = 0.4f;

class PTaza : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    titulo_ = etiqueta(raiz, F76, col::BLANCO, "", 40, y_css(F76, 116), 640, LV_TEXT_ALIGN_CENTER);
    pista_ = etiqueta(raiz, F36, col::TEXTO2, "", 40, y_css(F36, 204), 640, LV_TEXT_ALIGN_CENTER);
    // Arriba, junto a la flecha: la temperatura de la receta, para mirarla en la Sage antes de extraer
    temp_ = etiqueta(raiz, F48, col::BLANCO, "", 112, y_cen(F48, 46), 496, LV_TEXT_ALIGN_CENTER);

    // Base y brillo (el dibujo del diseño está en un cuadro que empieza en x 40, y 224)
    rect(raiz, 40, 564 + DY, 640, 48, col::SUPERFICIE, 16);
    brillo_ = rect(raiz, 43, 567 + DY, 634, 42, SIN_FONDO, 14);
    lv_obj_set_style_border_width(brillo_, 6, 0);
    lv_obj_set_style_border_color(brillo_, c(col::BEBIDA), 0);
    lv_obj_set_style_border_opa(brillo_, LV_OPA_COVER, 0);
    mostrar(brillo_, false);

    // Taza: un grupo que sube y baja entero
    grupo_ = contenedor(raiz, 0, -64 + DY, ANCHO, ALTO);
    pasivo(grupo_);
    // Asa: dos barras y medio anillo
    blancos_[0] = rect(grupo_, 470, 369, 28, 22, col::BLANCO);
    blancos_[1] = rect(grupo_, 464, 461, 34, 22, col::BLANCO);
    asa_ = lv_arc_create(grupo_);
    lv_obj_remove_style_all(asa_);
    pasivo(asa_);
    lv_obj_set_pos(asa_, 441, 369);
    lv_obj_set_size(asa_, 114, 114);
    lv_arc_set_bg_angles(asa_, 270, 90);
    lv_obj_set_style_arc_width(asa_, 22, LV_PART_MAIN);
    lv_obj_set_style_arc_color(asa_, c(APAGADO), LV_PART_MAIN);
    // Cuerpo: parte baja redondeada (con el café dentro) y parte alta recta
    cuerpo_ = contenedor(grupo_, 230, 354, 240, 192, APAGADO, 112);
    lv_obj_set_style_clip_corner(cuerpo_, true, 0);  // el café sigue la curva de la taza
    pasivo(cuerpo_);
    cafe_ = rect(cuerpo_, 0, 192, 240, 200, 0x4A2814);
    crema_ = rect(cafe_, 0, 0, 240, 9, 0xD09A5B);
    blancos_[2] = rect(grupo_, 230, 354, 240, 112, APAGADO);
    blancos_[3] = rect(grupo_, 252, 546, 196, 14, APAGADO, 7);
    marca_ = linea(grupo_, marca_pts_, 2, 20, col::FONDO);
    mostrar(marca_, false);

    // Gotas
    for (int i = 0; i < 2; i++) {
      gota_[i] = disco(raiz, 350, 254, 18, 0x8A5429);
      mostrar(gota_[i], false);
    }
    peso_ = etiqueta(raiz, F64, col::BLANCO, "", 0, y_css(F64, 634), ANCHO, LV_TEXT_ALIGN_CENTER);
    avisos_.crear(raiz);
  }

  bool animando(const Flujo::Vista& v) override {
    if (v.taza_cae) return true;
    return t_puesta_ >= 0 && v.seg_en_paso - t_puesta_ < DESCENSO_S + MARCA_S + 0.1f;
  }

  void actualizar(const Flujo::Vista& v) override {
    texto(titulo_, v.taza_titulo);
    texto(temp_, v.temp_cambia ? "¡" + v.temp_txt + "!" : v.temp_txt);
    color_texto(temp_, v.temp_cambia ? col::BEBIDA : col::BLANCO);
    // Si hay que cambiarla, la pista lo dice (mientras no esté la taza puesta)
    const bool avisa = v.temp_cambia && !v.taza_puesta;
    texto(pista_, avisa ? v.temp_antes_txt : v.taza_pista);
    color_texto(pista_, avisa ? col::BEBIDA : col::TEXTO2);
    texto(peso_, v.peso_txt + " g");
    mostrar(peso_, !v.mano_visible && !v.perdida);

    if (v.taza_puesta && t_puesta_ < 0) t_puesta_ = v.seg_en_paso;
    if (!v.taza_puesta) t_puesta_ = -1;
    if (v.taza_cae && t_cae_ < 0) t_cae_ = v.seg_en_paso;

    // Estado de la taza: apagada hasta detectarse
    const bool puesta = v.taza_puesta;
    if (puesta != puesta_) {
      puesta_ = puesta;
      const uint32_t k = puesta ? col::BLANCO : APAGADO;
      color_fondo(cuerpo_, k);
      for (lv_obj_t* b : blancos_) color_fondo(b, k);
      lv_obj_set_style_arc_color(asa_, c(k), LV_PART_MAIN);
      mostrar(brillo_, puesta);
    }
    if (puesta) {
      const float e = v.seg_en_paso - t_puesta_;
      const float baja = suave(lim(e / DESCENSO_S, 0.f, 1.f));
      lv_obj_set_y(grupo_, DY + (int) std::lround((1.f - baja) * -64.f));
      const float m = lim((e - DESCENSO_S) / MARCA_S, 0.f, 1.f);
      mostrar(marca_, m > 0.f);
      if (m > 0.f && m != marca_p_) {
        marca_p_ = m;
        const float L1 = 50.9f, L = 147.f;  // largo del primer tramo y total
        const float d = m * L;
        marca_pts_[0] = {P(302), P(438)};
        if (d <= L1) {
          const float f = d / L1;
          marca_pts_[1] = {P(302 + 36 * f), P(438 + 36 * f)};
          lv_line_set_points(marca_, marca_pts_, 2);
        } else {
          const float f = (d - L1) / (L - L1);
          marca_pts_[1] = {P(338), P(474)};
          marca_pts_[2] = {P(338 + 64 * f), P(474 - 72 * f)};
          lv_line_set_points(marca_, marca_pts_, 3);
        }
      }
    } else {
      lv_obj_set_y(grupo_, DY - 64);
      mostrar(marca_, false);
      marca_p_ = -1;
    }
    // Brillo más fuerte cuando ya cae
    lv_obj_set_style_border_opa(brillo_, v.taza_cae ? LV_OPA_COVER : LV_OPA_60, 0);

    // Café que sube un poco y gotas
    const bool cae = v.taza_cae;
    if (cae) {
      const float e = v.seg_en_paso - t_cae_;
      lv_obj_set_y(cafe_, 192 - (int) std::lround(26.f * lim(e, 0.f, 1.f)));
      for (int i = 0; i < 2; i++) {
        mostrar(gota_[i], true);
        const float f = std::fmod(e * 1.6f + 0.5f * i, 1.f);
        lv_obj_set_y(gota_[i], 254 + (int) ((100.f + DY) * f * f) - 9);
      }
    } else {
      for (lv_obj_t* g : gota_) mostrar(g, false);
    }
    avisos_.actualizar(v);
  }

 private:
  lv_obj_t *titulo_ = nullptr, *pista_ = nullptr, *brillo_ = nullptr, *grupo_ = nullptr, *asa_ = nullptr,
           *cuerpo_ = nullptr, *cafe_ = nullptr, *crema_ = nullptr, *marca_ = nullptr, *peso_ = nullptr, *temp_ = nullptr;
  lv_obj_t* blancos_[4] = {};
  lv_obj_t* gota_[2] = {};
  Avisos avisos_;
  lv_point_precise_t marca_pts_[3] = {{302, 438}, {338, 474}, {402, 402}};
  bool puesta_ = false;
  float t_puesta_ = -1, t_cae_ = -1, marca_p_ = -1;
};

}  // namespace

Pantalla* nueva_taza() { return new PTaza(); }

}  // namespace espresso::ui
