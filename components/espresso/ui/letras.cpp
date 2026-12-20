// Letras grandes con memoria: ESPHome guarda los glifos a 4 bits y LVGL los descomprime enteros cada vez que los pinta,
// una vez por franja de pantalla. Con cifras de 320 px eso es casi todo el gasto de cambiar el peso. Aquí cada glifo se
// descomprime una vez, a 8 bits, y se guarda en la PSRAM (lv_malloc) hasta apagar.
#include "ui.h"

namespace espresso::ui {

namespace {
struct Glifo {
  uint32_t letra;
  lv_draw_buf_t* buf;
  Glifo* sig;
};
struct Fuente {
  lv_font_t lv;  // copia de la original con otro get_glyph_bitmap; debe ir primero
  const lv_font_t* original;
  Glifo* glifos;
};

const void* mapa(lv_font_glyph_dsc_t* g, lv_draw_buf_t* suyo) {
  auto* f = reinterpret_cast<Fuente*>(const_cast<lv_font_t*>(g->resolved_font));
  if (g->req_raw_bitmap) return f->original->get_glyph_bitmap(g, suyo);
  for (const Glifo* k = f->glifos; k != nullptr; k = k->sig)
    if (k->letra == g->gid.index) return k->buf;
  auto* k = static_cast<Glifo*>(lv_malloc(sizeof(Glifo)));
  lv_draw_buf_t* buf = k != nullptr ? lv_draw_buf_create(g->box_w, g->box_h, LV_COLOR_FORMAT_A8, LV_STRIDE_AUTO) : nullptr;
  if (buf == nullptr || f->original->get_glyph_bitmap(g, buf) != buf) {  // sin memoria: como siempre
    if (buf != nullptr) lv_draw_buf_destroy(buf);
    if (k != nullptr) lv_free(k);
    return f->original->get_glyph_bitmap(g, suyo);
  }
  *k = {(uint32_t) g->gid.index, buf, f->glifos};
  f->glifos = k;
  return buf;
}
}  // namespace

const lv_font_t* con_memoria(const lv_font_t* original) {
  if (original == nullptr) return nullptr;
  auto* f = static_cast<Fuente*>(lv_malloc(sizeof(Fuente)));
  if (f == nullptr) return original;
  f->lv = *original;
  f->lv.get_glyph_bitmap = mapa;
  f->original = original;
  f->glifos = nullptr;
  return &f->lv;
}

}  // namespace espresso::ui
