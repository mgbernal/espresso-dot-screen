// Ayudas de las pantallas del tiro (pesaje, taza, extracción, resultado, calibración y avisos).
// Todo en el espacio de nombres espresso::ui::tiro para no chocar con otras pantallas.
#pragma once
#include "ui.h"

namespace espresso::ui::tiro {

// y de una etiqueta de una línea para que el texto quede donde el diseño pone su caja CSS (alto de línea = tamaño).
int y_css(Fte f, int top);
// y de una etiqueta de una línea para que el centro de su caja de línea quede en cy.
int y_cen(Fte f, int cy);

// Rectángulo decorativo (no recibe toques), con fondo y radio. LV_RADIUS_CIRCLE para discos.
lv_obj_t* rect(lv_obj_t* padre, int x, int y, int w, int h, uint32_t fondo, int radio = 0);
// Disco de diámetro d centrado en (cx, cy).
lv_obj_t* disco(lv_obj_t* padre, int cx, int cy, int d, uint32_t fondo);
// Línea con puntos (el array debe vivir mientras viva el objeto). dash > 0: punteada (trazo, hueco).
lv_obj_t* linea(lv_obj_t* padre, const lv_point_precise_t* pts, uint32_t n, int ancho, uint32_t color,
                bool redonda = true, int trazo = 0, int hueco = 0);
// Número con unidad pegado a la izquierda (no centrado): fila en (x, cy) de ancho w.
NumeroGrande numero_izq(lv_obj_t* padre, Fte fnum, Fte funi, uint32_t color, const char* unidad, int x, int cy, int w);

inline float lim(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline lv_value_precise_t P(float v) { return static_cast<lv_value_precise_t>(v + (v < 0 ? -0.5f : 0.5f)); }

// Posición y tamaño con memoria: solo toca el objeto si algo cambia.
struct Geom {
  int x = -99999, y = -99999, w = -1, h = -1;
  void poner(lv_obj_t* o, int nx, int ny, int nw, int nh);
  void pos(lv_obj_t* o, int nx, int ny);
};

// Avisos A1/A2 (botón manual y pantalla de báscula perdida). Se crea el último, para que quede encima.
class Avisos {
 public:
  void crear(lv_obj_t* raiz);
  void actualizar(const Flujo::Vista& v);

 private:
  lv_obj_t *mano_ = nullptr, *vel_ = nullptr;
  Estilo estilo_ = Estilo::Secundario;
  lv_obj_t *l1_ = nullptr, *l2_ = nullptr, *e_tit_ = nullptr, *e_l1_ = nullptr, *e_l2_ = nullptr;
  NumeroGrande rel_;
  lv_obj_t* grupo_tiro_ = nullptr;
  lv_obj_t* grupo_espera_ = nullptr;
};

}  // namespace espresso::ui::tiro
