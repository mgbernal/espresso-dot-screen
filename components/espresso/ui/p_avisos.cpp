// Ayudas compartidas del tiro y avisos A1 (botón manual) / A2 (báscula perdida, en tiro o en espera).
#include "tiro_util.h"

namespace espresso::ui::tiro {

int y_css(Fte f, int top) {
  const lv_font_t* ft = fnt(f);
  if (ft == nullptr) return top;
  return top - (lv_font_get_line_height(ft) - px(f)) / 2;
}

int y_cen(Fte f, int cy) {
  const lv_font_t* ft = fnt(f);
  return ft == nullptr ? cy - px(f) / 2 : cy - lv_font_get_line_height(ft) / 2;
}

lv_obj_t* rect(lv_obj_t* padre, int x, int y, int w, int h, uint32_t fondo, int radio) {
  lv_obj_t* o = contenedor(padre, x, y, w, h, fondo, 0);
  pasivo(o);
  if (radio > 0) lv_obj_set_style_radius(o, radio, 0);
  return o;
}

lv_obj_t* disco(lv_obj_t* padre, int cx, int cy, int d, uint32_t fondo) {
  return rect(padre, cx - d / 2, cy - d / 2, d, d, fondo, LV_RADIUS_CIRCLE);
}

lv_obj_t* linea(lv_obj_t* padre, const lv_point_precise_t* pts, uint32_t n, int ancho, uint32_t color, bool redonda,
                int trazo, int hueco) {
  lv_obj_t* l = lv_line_create(padre);
  lv_obj_remove_style_all(l);
  pasivo(l);
  lv_obj_set_pos(l, 0, 0);
  lv_line_set_points(l, pts, n);
  lv_obj_set_style_line_width(l, ancho, 0);
  lv_obj_set_style_line_color(l, c(color), 0);
  lv_obj_set_style_line_rounded(l, redonda, 0);
  if (trazo > 0) {
    lv_obj_set_style_line_dash_width(l, trazo, 0);
    lv_obj_set_style_line_dash_gap(l, hueco, 0);
  }
  return l;
}

NumeroGrande numero_izq(lv_obj_t* padre, Fte fnum, Fte funi, uint32_t color, const char* unidad, int x, int cy, int w) {
  NumeroGrande n = numero_grande(padre, fnum, funi, color, unidad, x, cy, w);
  lv_obj_set_flex_align(n.fila, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  return n;
}

void Geom::poner(lv_obj_t* o, int nx, int ny, int nw, int nh) {
  if (nx != x || ny != y) {
    lv_obj_set_pos(o, nx, ny);
    x = nx;
    y = ny;
  }
  if (nw != w || nh != h) {
    lv_obj_set_size(o, nw, nh);
    w = nw;
    h = nh;
  }
}
void Geom::pos(lv_obj_t* o, int nx, int ny) {
  if (nx != x || ny != y) {
    lv_obj_set_pos(o, nx, ny);
    x = nx;
    y = ny;
  }
}

// ---- Avisos ----
void Avisos::crear(lv_obj_t* raiz) {
  // A1: botón manual (píldora en la parte baja)
  mano_ = boton(raiz, "", Estilo::Secundario, 160, 608, 400, 92, []() { flujo().mano(); }, F44);
  lv_obj_set_style_radius(mano_, 46, 0);
  mostrar(mano_, false);

  // A2: pantalla completa de báscula perdida
  vel_ = contenedor(raiz, 0, 0, ANCHO, ALTO, col::FONDO);
  lv_obj_add_flag(vel_, LV_OBJ_FLAG_CLICKABLE);  // se come los toques de lo que queda debajo
  etiqueta(vel_, F40, col::ERROR, "Báscula sin conexión", 112, y_css(F40, 34), 560);
  // Variante en tiro: reloj grande, «Corta a ojo», último peso y Terminar
  grupo_tiro_ = contenedor(vel_, 0, 0, ANCHO, ALTO);
  pasivo(grupo_tiro_);
  rel_ = numero_grande(grupo_tiro_, F300, F80, col::BLANCO, "s", 0, 270, ANCHO);
  l1_ = etiqueta(grupo_tiro_, F56, col::BEBIDA, "", 40, y_css(F56, 424), 640, LV_TEXT_ALIGN_CENTER);
  l2_ = etiqueta(grupo_tiro_, F38, col::TEXTO2, "", 40, y_css(F38, 504), 640, LV_TEXT_ALIGN_CENTER);
  boton(grupo_tiro_, "Terminar", Estilo::Primario, 40, 604, 640, 92, []() { flujo().terminar(); }, F44);
  // Variante en espera: «Buscando la Dot»
  grupo_espera_ = contenedor(vel_, 0, 0, ANCHO, ALTO);
  pasivo(grupo_espera_);
  e_tit_ = etiqueta(grupo_espera_, F88, col::BLANCO, "", 40, y_css(F88, 284), 640, LV_TEXT_ALIGN_CENTER);
  e_l1_ = etiqueta(grupo_espera_, F40, col::TEXTO2, "", 40, y_css(F40, 392), 640, LV_TEXT_ALIGN_CENTER);
  e_l2_ = etiqueta(grupo_espera_, F40, col::TEXTO2, "", 40, y_css(F40, 440), 640, LV_TEXT_ALIGN_CENTER);
  mostrar(vel_, false);
}

void Avisos::actualizar(const Flujo::Vista& v) {
  mostrar(mano_, v.mano_visible && !v.perdida);
  if (v.mano_visible) {
    texto(boton_etiqueta(mano_), v.mano_txt);
    const bool confirma = v.paso == Paso::Grano && v.recipiente_puesto;  // «Usar 17,0 g»: es el siguiente paso, no un apaño
    const Estilo e = !confirma ? Estilo::Secundario : v.en_su_punto ? Estilo::Grano : Estilo::Primario;
    if (e != estilo_) boton_estilo(mano_, estilo_ = e);
  }
  mostrar(vel_, v.perdida);
  if (!v.perdida) return;
  mostrar(grupo_tiro_, v.perdida_en_tiro);
  mostrar(grupo_espera_, !v.perdida_en_tiro);
  if (v.perdida_en_tiro) {
    texto(rel_.num, v.t_txt);
    texto(l1_, v.perdida_l1);
    texto(l2_, v.perdida_l2);
  } else {
    texto(e_tit_, v.perdida_titulo);
    texto(e_l1_, v.perdida_l1);
    texto(e_l2_, v.perdida_l2);
  }
}

}  // namespace espresso::ui::tiro
