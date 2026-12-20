// Pantalla Extracción (tablero 4) y capa STOP (4b): peso y tiempo enormes con halo oscuro, caudal, el café que sube,
// la curva peso-tiempo (lv_line sobre un array fijo), la diana del café, la previsión punteada, «STOP en N s»,
// y la capa ámbar que sube en los últimos 3 s hasta cubrirlo todo con «STOP» (y, debajo, lo que falta hasta el objetivo).
// Detrás de la curva, en gris, la del mejor tiro de este café; en la línea del caudal, la proporción en la taza.
#include <cmath>
#include <cstdio>

#include "tiro_util.h"

namespace espresso::ui {

namespace {
using namespace tiro;

constexpr int PTS = 170;  // máximo de puntos de la curva dibujada (la curva real llega a 600)
constexpr int REF_PTS = Huella::N + 1;  // la del mejor tiro

class PExtraccion : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    banda_ = rect(raiz, 0, 150, 100, 450, 0x1E1E24);
    liq_ = rect(raiz, 0, 600, ANCHO, 0, 0x4A2814);
    crema_ = rect(raiz, 0, 600, ANCHO, 12, 0xD09A5B);
    luz_ = rect(raiz, 0, 204, 100, 396, col::BLANCO);
    lv_obj_set_style_bg_opa(luz_, LV_OPA_10, 0);
    caja_ = rect(raiz, 0, 156, 100, 48, SIN_FONDO, 12);
    lv_obj_set_style_border_width(caja_, 4, 0);
    lv_obj_set_style_border_color(caja_, c(col::BLANCO), 0);
    lv_obj_set_style_border_opa(caja_, LV_OPA_COVER, 0);
    objetivo_pts_[0] = {424, 180};
    objetivo_pts_[1] = {720, 180};
    linea(raiz, objetivo_pts_, 2, 3, col::BLANCO, false, 4, 12);
    prev_pts_[0] = {0, 600};
    prev_pts_[1] = {0, 600};
    curva_pts_[0] = {0, 600};
    curva_pts_[1] = {0, 600};
    ref_pts_[0] = {0, 600};
    ref_pts_[1] = {0, 600};
    ref_ = linea(raiz, ref_pts_, 2, 6, col::TEXTO3);
    lv_obj_set_style_line_opa(ref_, LV_OPA_70, 0);
    mostrar(ref_, false);
    curva_ = linea(raiz, curva_pts_, 2, 10, col::BEBIDA);
    prev_ = linea(raiz, prev_pts_, 2, 6, col::BEBIDA, true, 2, 14);
    punto_ = disco(raiz, 0, 600, 30, col::BEBIDA);
    rect(raiz, 0, 600, ANCHO, 3, col::BLANCO);
    mostrar(curva_, false);
    mostrar(prev_, false);

    // Halos oscuros tras los números
    halo(raiz, 16, 90, 410, 200);
    halo(raiz, 24, 294, 250, 118);
    halo(raiz, 24, 408, 380, 56);
    halo_stop_ = halo(raiz, 544, 212, 170, 140);

    titulo_ = etiqueta(raiz, F40, col::BLANCO, "", 112, y_css(F40, 32), 560);
    diana_txt_ = etiqueta(raiz, F36, col::BLANCO, "", 0, y_css(F36, 106), 190, LV_TEXT_ALIGN_CENTER);
    taza_txt_ = etiqueta(raiz, F36, col::BLANCO, "", 456, y_css(F36, 106), 240, LV_TEXT_ALIGN_RIGHT);
    peso_ = numero_izq(raiz, F208, F56, col::BLANCO, "g", 36, 184, 400);
    lv_obj_set_style_text_letter_space(peso_.num, -4, 0);
    tiempo_ = numero_izq(raiz, F120, F48, col::BLANCO, "s", 40, 351, 230);
    caudal_ = etiqueta(raiz, F36, col::TEXTO2, "", 40, y_css(F36, 418), 360);
    stop_en_ = etiqueta(raiz, F36, col::BLANCO, "STOP en", 556, y_css(F36, 226), 144, LV_TEXT_ALIGN_RIGHT);
    faltan_ = etiqueta(raiz, F88, col::BEBIDA, "", 556, y_css(F88, 262), 144, LV_TEXT_ALIGN_RIGHT);
    etiqueta(raiz, F36, col::TEXTO2, "El final se detecta solo", 40, y_css(F36, 636), 640, LV_TEXT_ALIGN_CENTER);

    // Capa STOP: un recorte ámbar que sube; su contenido no se mueve con el recorte
    capa_ = contenedor(raiz, 0, ALTO, ANCHO, 0, col::BEBIDA);
    pasivo(capa_);
    dentro_ = contenedor(capa_, 0, 0, ANCHO, ALTO);
    pasivo(dentro_);
    s_peso_ = etiqueta(dentro_, F72, col::TEXTO_OSCURO, "", 40, y_css(F72, 32), 360);
    s_tiempo_ = etiqueta(dentro_, F72, col::TEXTO_OSCURO, "", 320, y_css(F72, 32), 360, LV_TEXT_ALIGN_RIGHT);
    palabra_ = etiqueta(dentro_, F300, col::TEXTO_OSCURO, "STOP", 0, 0, ANCHO, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_style_text_letter_space(palabra_, -4, 0);
    centrar_y(palabra_, 420);
    fin_ = etiqueta(dentro_, F72, col::TEXTO_OSCURO, "", 0, y_css(F72, 590), ANCHO, LV_TEXT_ALIGN_CENTER);
    mostrar(capa_, false);

    avisos_.crear(raiz);
  }

  // En pleno tiro, un roce o una gota al deslizar tiraba el tiro: para volver, solo la flecha
  bool permite_volver_deslizando() const override { return false; }

  void actualizar(const Flujo::Vista& v) override {
    texto(titulo_, v.titulo);
    texto(peso_.num, v.peso_txt);
    texto(tiempo_.num, v.t_txt);
    texto(caudal_, v.caudal_txt);
    texto(diana_txt_, v.diana_txt);
    if (!v.meta_ratio_txt.empty()) {
      texto(taza_txt_, v.meta_ratio_txt);
    } else {
      char b[16];
      std::snprintf(b, sizeof b, "%d g", (int) std::lround(v.objetivo));
      texto(taza_txt_, b);
    }

    const bool prevision = v.stop_en_s >= 0 && !v.stop_activo;
    mostrar(stop_en_, prevision);
    mostrar(faltan_, prevision);
    mostrar(halo_stop_, prevision);
    if (prevision) texto(faltan_, v.faltan_txt);

    dibujar_curva(v);

    // ---- Capa STOP ----
    const float sube = v.stop_activo ? 1.f : v.stop_sube;
    mostrar(capa_, sube > 0.f);
    if (sube > 0.f) {
      int ytop = ALTO - (int) std::lround(740.f * lim(sube, 0.f, 1.f));
      if (ytop < 0) ytop = 0;
      capa_g_.poner(capa_, 0, ytop, ANCHO, ALTO - ytop);
      lv_obj_set_y(dentro_, -ytop);
      texto(s_peso_, v.peso_txt + " g");
      texto(s_tiempo_, v.t_txt + " s");
      texto(fin_, v.stop_activo ? v.fin_txt : std::string());
    }
    avisos_.actualizar(v);
  }

 private:
  lv_obj_t* halo(lv_obj_t* raiz, int x, int y, int w, int h) {
    lv_obj_t* o = rect(raiz, x, y, w, h, col::FONDO, 28);
    lv_obj_set_style_bg_opa(o, LV_OPA_60, 0);
    return o;
  }

  void dibujar_curva(const Flujo::Vista& v) {
    const int n = v.curva_n;
    const float meta = v.objetivo > 1.f ? v.objetivo : 1.f;
    const float ult_t = n > 0 ? v.curva[n - 1].t : 0.f, ult_w = n > 0 ? v.curva[n - 1].peso : 0.f;
    const float T = std::max(v.eje_s, ult_t);  // fija: si siguiera a la previsión, toda la gráfica bailaría
    const int clave = n * 7 + (int) std::lround(ult_w * 100.f) * 31 + (int) std::lround(T) * 3 +
                      (int) std::lround(v.prevision_t * 10.f) * 5 + (int) std::lround(meta * 10.f) + v.diana_min * 11 +
                      v.diana_max * 13 + v.ref_n * 17;
    if (clave == clave_ && n == n_) return;
    clave_ = clave;
    n_ = n;
    const float k = 720.f / T;
    auto X = [k](float t) { return t * k; };
    auto Y = [meta](float w) { return lim(600.f - w * 420.f / meta, 150.f, 600.f); };

    // Banda de la diana
    const int dx = (int) std::lround(X((float) v.diana_min)), dw = (int) std::lround(X((float) (v.diana_max - v.diana_min)));
    banda_g_.poner(banda_, dx, 150, dw, 450);
    luz_g_.poner(luz_, dx, 204, dw, 396);
    caja_g_.poner(caja_, dx, 156, dw, 48);
    lv_obj_set_x(diana_txt_, dx + dw / 2 - 95);

    // Curva del mejor tiro de este café, hasta donde llega la gráfica
    if (v.ref_n >= 2) {
      int r = 0;
      float xr = -99.f;
      for (int i = 0; i < v.ref_n && r < REF_PTS - 1; i++) {
        const float x = X(v.ref[i].t);
        if (x > 720.f) break;
        if (x - xr < 8.f && i < v.ref_n - 1) continue;
        xr = x;
        ref_pts_[r++] = {P(x), P(Y(v.ref[i].peso))};
      }
      lv_line_set_points(ref_, ref_pts_, r);
      mostrar(ref_, r >= 2);
    } else {
      mostrar(ref_, false);
    }

    if (n < 2) {
      mostrar(curva_, false);
      mostrar(prev_, false);
      mostrar(liq_, false);
      mostrar(crema_, false);
      punto_g_.pos(punto_, -15, 585);
      return;
    }
    // Un punto cada 8 px como mínimo: línea sin escalones, menos tramos que dibujar y nunca más de 720 / 8 + 2
    int m = 0;
    curva_pts_[m++] = {0, 600};
    float xu = 0.f;
    for (int i = 0; i < n - 1 && m < PTS - 1; i++) {
      const float x = X(v.curva[i].t);
      if (x - xu < 8.f) continue;
      xu = x;
      curva_pts_[m++] = {P(x), P(Y(v.curva[i].peso))};
    }
    const float px = X(ult_t), py = Y(ult_w);
    curva_pts_[m++] = {P(px), P(py)};
    lv_line_set_points(curva_, curva_pts_, m);
    mostrar(curva_, true);
    punto_g_.pos(punto_, (int) std::lround(px) - 15, (int) std::lround(py) - 15);

    // Café que sube
    const int ly = (int) std::lround(py);
    mostrar(liq_, ly < 600);
    mostrar(crema_, ly < 600);
    liq_g_.poner(liq_, 0, ly, ANCHO, 600 - ly);
    crema_g_.pos(crema_, 0, ly);

    // Previsión punteada hasta el STOP
    if (v.prevision_t > ult_t + 0.5f) {
      prev_pts_[0] = {P(px), P(py)};
      // Si el STOP cae fuera de la gráfica, la línea se corta en el borde
      const float f = std::min(1.f, (T - ult_t) / (v.prevision_t - ult_t));
      prev_pts_[1] = {P(X(ult_t + f * (v.prevision_t - ult_t))), P(py + f * (Y(meta) - py))};
      lv_line_set_points(prev_, prev_pts_, 2);
      mostrar(prev_, true);
    } else {
      mostrar(prev_, false);
    }
  }

  lv_obj_t *banda_ = nullptr, *liq_ = nullptr, *crema_ = nullptr, *luz_ = nullptr, *caja_ = nullptr,
           *curva_ = nullptr, *prev_ = nullptr, *punto_ = nullptr, *titulo_ = nullptr, *diana_txt_ = nullptr,
           *taza_txt_ = nullptr, *caudal_ = nullptr, *stop_en_ = nullptr, *faltan_ = nullptr, *halo_stop_ = nullptr,
           *capa_ = nullptr, *dentro_ = nullptr, *s_peso_ = nullptr, *s_tiempo_ = nullptr, *palabra_ = nullptr,
           *ref_ = nullptr, *fin_ = nullptr;
  NumeroGrande peso_, tiempo_;
  Avisos avisos_;
  Geom banda_g_, luz_g_, caja_g_, liq_g_, crema_g_, punto_g_, capa_g_;
  lv_point_precise_t objetivo_pts_[2], prev_pts_[2], curva_pts_[PTS], ref_pts_[REF_PTS];
  int clave_ = -1, n_ = -1;
};

}  // namespace

Pantalla* nueva_extraccion() { return new PExtraccion(); }

}  // namespace espresso::ui
