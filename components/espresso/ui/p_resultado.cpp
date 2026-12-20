// Pantalla Resultado y consejo (tableros 5 y 5b): veredicto, consejo, goteo y margen de STOP, curva del tiro sobre la
// diana (con la del mejor tiro de este café detrás, en gris),
// cuatro cifras, «¿Cómo sabe?» con Ácido · Rico · Amargo · Saltar y, ya elegido, «Terminar» o, si el
// consejo cambia la receta, «Dejar igual» y «Cambiar la receta».
#include <cmath>

#include "tiro_util.h"

namespace espresso::ui {

namespace {
using namespace tiro;

constexpr int PTS = 120, GX = 40, GY = 275, GW = 640, GH = 160;
constexpr int REF_PTS = Huella::N + 1;
constexpr float ANIM_S = 1.2f;

class PResultado : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    veredicto_ = etiqueta(raiz, F116, col::GRANO, "", 40, y_cen(F116, 80), 640);
    consejo_ = etiqueta(raiz, F44, col::BLANCO, "", 40, y_cen(F44, 170), 640);
    margen_ = etiqueta(raiz, F36, col::TEXTO3, "", 40, y_cen(F36, 222), 640);

    // Gráfica del tiro (40, 275, 640x160)
    grafica_ = contenedor(raiz, GX, GY, GW, GH);
    pasivo(grafica_);
    banda_ = rect(grafica_, 0, 0, 100, GH, col::SUPERFICIE, 10);
    diana_txt_ = etiqueta(grafica_, F36, col::TEXTO3, "", 0, GH - 50, 150, LV_TEXT_ALIGN_CENTER);
    rect(grafica_, 0, GH - 3, GW, 3, col::BLANCO);
    pts_[0] = {0, GH - 3};
    pts_[1] = {0, GH - 3};
    ref_pts_[0] = {0, GH - 3};
    ref_pts_[1] = {0, GH - 3};
    ref_ = linea(grafica_, ref_pts_, 2, 4, col::TEXTO3);
    lv_obj_set_style_line_opa(ref_, LV_OPA_70, 0);
    mostrar(ref_, false);
    curva_ = linea(grafica_, pts_, 2, 6, col::BEBIDA);
    mostrar(curva_, false);
    // Recordatorio: arriba a la izquierda de la gráfica, donde la curva aún va por abajo
    porta_ = contenedor(grafica_, 0, 0, 380, 60, col::BEBIDA, 14);
    pasivo(porta_);
    etiqueta(porta_, F40, col::TEXTO_OSCURO, "Quita el portafiltro", 0, y_cen(F40, 30), 380, LV_TEXT_ALIGN_CENTER);
    mostrar(porta_, false);

    // Cifras
    for (int i = 0; i < 4; i++) {
      const int x = 40 + i * 163;
      valor_[i] = etiqueta(raiz, F64, col::BLANCO, "", x, y_css(F64, 468), 151);
      nombre_[i] = etiqueta(raiz, F36, col::TEXTO3, "", x, y_css(F36, 534), 151);
    }

    // Sabor
    static const char* const N[4] = {"Ácido", "Rico", "Amargo", "Saltar"};
    static const Sabor S[4] = {Sabor::Acido, Sabor::Rico, Sabor::Amargo, Sabor::Saltar};
    static const Estilo E[4] = {Estilo::Bebida, Estilo::Grano, Estilo::Bebida, Estilo::Secundario};
    for (int i = 0; i < 4; i++) {
      const Sabor s = S[i];
      sabor_[i] = boton(raiz, N[i], E[i], 40 + i * 163, 604, 151, 96, [s]() { flujo().sabor(s); }, F44);
    }
    terminar_ = boton(raiz, "Terminar", Estilo::Primario, 40, 604, 640, 96, []() { flujo().terminar(); }, F44);
    mostrar(terminar_, false);
    igual_ = boton(raiz, "Dejar igual", Estilo::Secundario, 40, 604, 250, 96, []() { flujo().terminar(); }, F40);
    cambiar_ = boton(raiz, "Cambiar la receta", Estilo::Primario, 306, 604, 374, 96, []() { flujo().aplicar_consejo(); }, F44);
    mostrar(igual_, false);
    mostrar(cambiar_, false);
  }

  bool animando(const Flujo::Vista& v) override { return v.seg_en_paso < ANIM_S + 0.1f; }

  void actualizar(const Flujo::Vista& v) override {
    texto(veredicto_, v.veredicto);
    color_texto(veredicto_, v.veredicto_color ? v.veredicto_color : col::GRANO);
    texto(consejo_, v.consejo_txt);
    texto(margen_, v.pregunta_sabor && !v.goteo_txt.empty() ? v.goteo_txt + " · " + v.margen_txt : v.margen_txt);
    for (int i = 0; i < 4; i++) {
      texto(valor_[i], v.cifras[i].valor);
      texto(nombre_[i], v.cifras[i].nombre);
    }
    for (lv_obj_t* b : sabor_) mostrar(b, v.pregunta_sabor);
    const bool cambia = !v.pregunta_sabor && v.consejo_cambia;
    mostrar(terminar_, !v.pregunta_sabor && !cambia);
    mostrar(igual_, cambia);
    mostrar(cambiar_, cambia);
    grafica(v);
    mostrar(porta_, v.portafiltro);
  }

 private:
  void grafica(const Flujo::Vista& v) {
    const float T = std::max(30.f, std::max(v.t_fin, v.ref_n >= 2 ? v.ref[v.ref_n - 1].t : 0.f));
    const float k = (float) GW / T;
    const int bx = (int) std::lround(v.diana_min * k), bw = (int) std::lround((v.diana_max - v.diana_min) * k);
    banda_g_.poner(banda_, bx, 0, bw, GH);
    texto(diana_txt_, v.diana_txt);
    lv_obj_set_x(diana_txt_, bx + bw / 2 - 75);
    const int n = v.curva_n;
    if (n < 2) {
      mostrar(curva_, false);
      mostrar(ref_, false);
      return;
    }
    const float p = suave(lim(v.seg_en_paso / ANIM_S, 0.f, 1.f));
    const int pq = (int) std::lround(p * 100.f);
    if (pq == pq_ && n == n_) return;
    pq_ = pq;
    n_ = n;
    const float tmax = std::max(0.1f, v.t_fin) * p;
    float wmax = std::max(1.f, std::max(v.final_g, v.curva[n - 1].peso));
    if (v.ref_n >= 2) wmax = std::max(wmax, v.ref[v.ref_n - 1].peso);
    auto Y = [wmax](float w) { return (float) (GH - 3) - lim(w / wmax, 0.f, 1.1f) * 136.f; };
    // La del mejor tiro, entera desde el principio (la del tiro se va dibujando encima)
    if (v.ref_n >= 2) {
      int r = 0;
      float xr = -99.f;
      for (int i = 0; i < v.ref_n && r < REF_PTS - 1; i++) {
        const float x = v.ref[i].t * k;
        if (x - xr < 8.f && i < v.ref_n - 1) continue;
        xr = x;
        ref_pts_[r++] = {P(x), P(Y(v.ref[i].peso))};
      }
      lv_line_set_points(ref_, ref_pts_, r);
      mostrar(ref_, r >= 2);
    } else {
      mostrar(ref_, false);
    }
    int m = 0, ult = 0;
    for (int i = 0; i < n && v.curva[i].t <= tmax; i++) ult = i;
    pts_[m++] = {0, GH - 3};
    // Un punto cada 8 px como mínimo: con coordenadas enteras, más juntos dibujan escalones
    float xu = 0.f;
    for (int i = 0; i < ult && m < PTS - 1; i++) {
      const float x = v.curva[i].t * k;
      if (x - xu < 8.f) continue;
      xu = x;
      pts_[m++] = {P(x), P(Y(v.curva[i].peso))};
    }
    pts_[m++] = {P(v.curva[ult].t * k), P(Y(v.curva[ult].peso))};
    lv_line_set_points(curva_, pts_, m);
    mostrar(curva_, m >= 2);
  }

  lv_obj_t *veredicto_ = nullptr, *consejo_ = nullptr, *margen_ = nullptr, *grafica_ = nullptr, *banda_ = nullptr,
           *curva_ = nullptr, *ref_ = nullptr, *diana_txt_ = nullptr, *terminar_ = nullptr,
           *igual_ = nullptr, *cambiar_ = nullptr, *porta_ = nullptr;
  lv_obj_t *valor_[4] = {}, *nombre_[4] = {}, *sabor_[4] = {};
  Geom banda_g_;
  lv_point_precise_t pts_[PTS], ref_pts_[REF_PTS];
  int pq_ = -1, n_ = -1;
};

}  // namespace

Pantalla* nueva_resultado() { return new PResultado(); }

}  // namespace espresso::ui
