// Pantallas de calibración del molino (tableros M1-M4): CalInicio (elegir), CalCero (3 pasos con dial y flecha),
// CalGiro (giro tras cada tiro, con la gráfica de tiros), CalPurga y CalFin (también el alta de café nuevo).
// En la entrega 1 se muele a mano: no hay botón de motor, el botón principal ocupa todo el ancho.
#include <cmath>
#include <cstdio>

#include "tiro_util.h"

namespace espresso::ui {

namespace {
using namespace tiro;

constexpr int NM = 20;  // números del dial
constexpr float PI_F = 3.14159265f;

class PCalibracion : public Pantalla {
 public:
  explicit PCalibracion(Paso p) : p_(p) {}

  void crear(lv_obj_t* raiz) override {
    switch (p_) {
      case Paso::CalInicio: inicio(raiz); break;
      case Paso::CalCero:
      case Paso::CalGiro: giro(raiz); break;
      case Paso::CalPurga: purga(raiz); break;
      default: fin(raiz); break;
    }
  }

  bool animando(const Flujo::Vista& v) override {
    return (p_ == Paso::CalCero || p_ == Paso::CalGiro) && v.giro_g != 0.f && !v.giro_nula;
  }

  void actualizar(const Flujo::Vista& v) override {
    switch (p_) {
      case Paso::CalInicio: break;
      case Paso::CalCero:
      case Paso::CalGiro: act_giro(v); break;
      case Paso::CalPurga: break;
      default: act_fin(v); break;
    }
  }

 private:
  // ---- M1: elegir ----
  static lv_obj_t* tarjeta(lv_obj_t* raiz, int y, uint32_t fondo, uint32_t txt, const char* t1, const char* t2,
                           std::function<void()> f) {
    lv_obj_t* b = contenedor(raiz, 40, y, 640, 216, fondo, 24);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(b, LV_OPA_70, LV_STATE_PRESSED);
    etiqueta(b, F76, txt, t1, 40, y_cen(F76, 62));
    etiqueta(b, F38, txt, t2, 40, y_cen(F38, 140));
    al_pulsar(b, std::move(f));
    return b;
  }
  void inicio(lv_obj_t* raiz) {
    etiqueta(raiz, F40, col::BLANCO, "Calibrar molino", 112, y_css(F40, 32), 560);
    etiqueta(raiz, F72, col::MOLIDO, "Eureka Mignon Zero 65", 40, y_css(F72, 124), 640);
    tarjeta(raiz, 236, col::MOLIDO, col::TEXTO_OSCURO, "Afinar", "Ya hace espresso, quiero clavar el tiempo",
            []() { flujo().cal_afinar(); });
    tarjeta(raiz, 476, col::SUPERFICIE, col::BLANCO, "Desde cero", "Es nuevo o acabo de limpiarlo",
            []() { flujo().cal_desde_cero(); });
  }

  // ---- CalCero y CalGiro: dial, flecha, título y botón ----
  void giro(lv_obj_t* raiz) {
    etiqueta(raiz, F40, col::BLANCO, "Calibrar molino", 112, y_css(F40, 32), 560);
    paso_ = etiqueta(raiz, F36, col::TEXTO3, "", 380, y_css(F36, 34), 300, LV_TEXT_ALIGN_RIGHT);
    titulo_ = etiqueta(raiz, F62, col::BLANCO, "", 24, y_css(F62, 112), 672, LV_TEXT_ALIGN_CENTER);
    pista_ = etiqueta(raiz, F36, col::TEXTO2, "", 40, y_css(F36, 186), 640, LV_TEXT_ALIGN_CENTER);

    dial_ = contenedor(raiz, 240, 312, 240, 240);
    pasivo(dial_);
    rect(dial_, 28, 28, 184, 184, col::SUPERFICIE, LV_RADIUS_CIRCLE);
    for (int i = 0; i < NM; i++) {
      muesca_pts_[i][0] = {0, 0};
      muesca_pts_[i][1] = {1, 1};
      muesca_[i] = linea(dial_, muesca_pts_[i], 2, 5, col::BLANCO);
    }
    rect(dial_, 64, 64, 112, 112, 0x3A3A43, LV_RADIUS_CIRCLE);
    flecha_pts_[0] = {110, 232};
    flecha_pts_[1] = {130, 232};
    flecha_pts_[2] = {120, 218};
    flecha_pts_[3] = {110, 232};
    linea(dial_, flecha_pts_, 4, 6, col::BLANCO);
    muescas(0.f);

    // Flecha del sentido de giro: arco + punta, en coordenadas de pantalla
    arco_ = lv_arc_create(raiz);
    lv_obj_remove_style_all(arco_);
    pasivo(arco_);
    lv_obj_set_size(arco_, 244, 244);
    lv_obj_set_style_arc_width(arco_, 10, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arco_, c(col::MOLIDO), LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arco_, true, LV_PART_MAIN);
    punta_pts_[0] = {0, 0};
    punta_pts_[1] = {1, 1};
    punta_pts_[2] = {2, 0};
    punta_ = linea(raiz, punta_pts_, 3, 10, col::MOLIDO);
    mostrar(arco_, false);
    mostrar(punta_, false);

    boton_ = boton(raiz, "", Estilo::Primario, 40, 604, 640, 92, []() { flujo().siguiente(); }, F44);
    if (p_ == Paso::CalGiro) tiros(raiz, 484);
  }

  void act_giro(const Flujo::Vista& v) {
    texto(paso_, v.cal_paso);
    texto(titulo_, v.giro_titulo);
    texto(pista_, v.giro_pista);
    texto(boton_etiqueta(boton_), v.giro_boton);
    const bool sin_dial = p_ == Paso::CalCero || v.giro_nula;
    const int top = sin_dial ? 312 : 246;
    dial_g_.pos(dial_, 240, top);
    const float g = v.giro_nula ? 0.f : v.giro_g;
    const float vuelta = g == 0.f ? 0.f : 45.f * suave(std::fmod(v.seg_en_paso, 2.6f) / 1.5f) * (g > 0 ? 1.f : -1.f);
    muescas(vuelta);

    // Flecha
    const int lado = g > 0 ? 1 : (g < 0 ? -1 : 0);
    mostrar(arco_, lado != 0);
    mostrar(punta_, lado != 0);
    if (lado != 0 && (lado != lado_ || top != top_)) {
      lado_ = lado;
      top_ = top;
      const int cx = 360, cy = top + 120;
      lv_obj_set_pos(arco_, cx - 122, cy - 122);
      if (lado > 0) lv_arc_set_bg_angles(arco_, 290, 0);
      else lv_arc_set_bg_angles(arco_, 180, 250);
      punta_pts_[0] = {P(cx + lado * 99.f), P(cy - 14.f)};
      punta_pts_[1] = {P(cx + lado * 117.f), P(cy + 10.f)};
      punta_pts_[2] = {P(cx + lado * 135.f), P(cy - 14.f)};
      lv_line_set_points(punta_, punta_pts_, 3);
    }
    if (p_ == Paso::CalGiro) act_tiros(v, 484);
  }

  // Muescas del dial (un trazo por número, que giran)
  void muescas(float grados) {
    const int q = (int) std::lround(grados * 2.f);
    if (q == q_) return;
    q_ = q;
    for (int i = 0; i < NM; i++) {
      const float a = (grados + i * 18.f) * PI_F / 180.f, s = std::sin(a), co = std::cos(a);
      muesca_pts_[i][0] = {P(120.f + 84.f * s), P(120.f - 84.f * co)};
      muesca_pts_[i][1] = {P(120.f + 68.f * s), P(120.f - 68.f * co)};
      lv_line_set_points(muesca_[i], muesca_pts_[i], 2);
    }
  }

  // ---- Gráfica de tiros frente a la diana (CalGiro y CalFin) ----
  void tiros(lv_obj_t* raiz, int top) {
    graf_ = contenedor(raiz, 40, top, 640, 116);
    pasivo(graf_);
    eje_ = rect(graf_, 0, 2, 100, 72, col::SUPERFICIE, 10);
    rect(graf_, 0, 57, 640, 3, col::TEXTO3);
    diana_ = etiqueta(graf_, F36, col::TEXTO3, "", 0, y_css(F36, 79), 200, LV_TEXT_ALIGN_CENTER);
    for (int i = 0; i < Flujo::CAL_MAX; i++) {
      punto_[i] = disco(graf_, 0, 58, 18, col::TEXTO3);
      etq_[i] = etiqueta(graf_, F36, col::TEXTO3, "", 0, y_css(F36, 6), 80, LV_TEXT_ALIGN_CENTER);
      mostrar(punto_[i], false);
      mostrar(etq_[i], false);
    }
    mostrar(graf_, false);
  }

  void act_tiros(const Flujo::Vista& v, int top) {
    (void) top;
    mostrar(graf_, v.cal_n > 0);
    if (v.cal_n <= 0) return;
    auto eje = [](float t) { return lim((t - 5.f) / 30.f, 0.f, 1.f) * 640.f; };
    const int ex = (int) std::lround(eje((float) v.diana_min)), ew = (int) std::lround(eje((float) v.diana_max)) - ex;
    eje_g_.poner(eje_, ex, 2, ew, 72);
    lv_obj_set_x(diana_, ex + ew / 2 - 100);
    texto(diana_, v.diana_txt);
    for (int i = 0; i < Flujo::CAL_MAX; i++) {
      const bool hay = i < v.cal_n;
      mostrar(punto_[i], hay);
      mostrar(etq_[i], hay);
      if (!hay) continue;
      const bool ult = i == v.cal_n - 1;
      const int x = (int) std::lround(eje(v.cal_t[i])), d = ult ? 28 : 18;
      lv_obj_set_size(punto_[i], d, d);
      lv_obj_set_pos(punto_[i], x - d / 2, 58 - d / 2);
      color_fondo(punto_[i], ult ? col::BEBIDA : col::TEXTO3);
      lv_obj_set_x(etq_[i], x - 40);
      color_texto(etq_[i], ult ? col::BEBIDA : col::TEXTO3);
      char b[12];
      std::snprintf(b, sizeof b, "%d", (int) std::lround(v.cal_t[i]));
      texto(etq_[i], b);
    }
  }

  // ---- CalPurga ----
  void purga(lv_obj_t* raiz) {
    etiqueta(raiz, F40, col::BLANCO, "Calibrar molino", 112, y_css(F40, 34), 560);
    etiqueta(raiz, F72, col::BLANCO, "Muele y tira un poco", 40, y_css(F72, 132), 640, LV_TEXT_ALIGN_CENTER);
    NumeroGrande n = numero_grande(raiz, F260, F80, col::MOLIDO, "g", 40, 352, 640);
    texto(n.num, "2\xE2\x80\x93" "3");  // 2–3
    etiqueta(raiz, F38, col::TEXTO2, "Saca el café de la molienda anterior", 40, y_css(F38, 500), 640,
             LV_TEXT_ALIGN_CENTER);
    boton(raiz, "Hecho", Estilo::Primario, 40, 604, 640, 92, []() { flujo().siguiente(); }, F44);
  }

  // ---- CalFin ----
  void fin(lv_obj_t* raiz) {
    titulo_ = etiqueta(raiz, F104, col::GRANO, "", 20, y_css(F104, 96), 680, LV_TEXT_ALIGN_CENTER);
    pista_ = etiqueta(raiz, F44, col::BLANCO, "", 40, y_css(F44, 224), 640, LV_TEXT_ALIGN_CENTER);
    // Solo en el alta de café nuevo: dial al final y receta
    alta_ = contenedor(raiz, 0, 0, ANCHO, ALTO);
    pasivo(alta_);
    etiqueta(alta_, F40, col::BLANCO, "Molino al final", 40, y_cen(F40, 414));
    PasoValor pv = paso_valor(alta_, 314, 368, 366, 92, F44, col::MOLIDO, []() { flujo().ajusta(Campo::Dial, -1); },
                              []() { flujo().ajusta(Campo::Dial, 1); });
    dial_txt_ = pv.valor;
    receta_ = etiqueta(alta_, F40, col::MOLIDO, "", 40, y_css(F40, 486), 640, LV_TEXT_ALIGN_CENTER);
    mostrar(alta_, false);
    nota_ = etiqueta(raiz, F36, col::TEXTO3, "", 40, y_css(F36, 548), 640, LV_TEXT_ALIGN_CENTER);
    boton_ = boton(raiz, "", Estilo::Primario, 40, 604, 640, 92, []() { flujo().siguiente(); }, F44);
    tiros(raiz, 380);
  }

  void act_fin(const Flujo::Vista& v) {
    texto(titulo_, v.cal_fin_titulo);
    texto(pista_, v.cal_resumen);
    texto(nota_, v.cal_fin_pista);
    texto(boton_etiqueta(boton_), v.cal_fin_boton);
    mostrar(alta_, v.cal_alta);
    if (v.cal_alta) {
      texto(dial_txt_, v.edit_dial_txt);
      texto(receta_, v.alta_receta);
    }
    if (v.cal_alta) mostrar(graf_, false);
    else act_tiros(v, 380);
  }

  Paso p_;
  lv_obj_t *paso_ = nullptr, *titulo_ = nullptr, *pista_ = nullptr, *dial_ = nullptr, *arco_ = nullptr,
           *punta_ = nullptr, *boton_ = nullptr, *graf_ = nullptr, *eje_ = nullptr, *diana_ = nullptr,
           *alta_ = nullptr, *dial_txt_ = nullptr, *receta_ = nullptr, *nota_ = nullptr;
  lv_obj_t *muesca_[NM] = {}, *punto_[Flujo::CAL_MAX] = {}, *etq_[Flujo::CAL_MAX] = {};
  lv_point_precise_t muesca_pts_[NM][2], flecha_pts_[4], punta_pts_[3];
  Geom dial_g_, eje_g_;
  int q_ = -99999, lado_ = 99, top_ = -1;
};

}  // namespace

Pantalla* nueva_calibracion(Paso p) { return new PCalibracion(p); }

}  // namespace espresso::ui
