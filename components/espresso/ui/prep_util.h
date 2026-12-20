// Utilidades de las pantallas de preparación (Cafés, Editar, Alta, Móvil, Lavado, Sonidos).
// Solo cabecera. No toca piezas.*: lo que falta allí vive aquí.
#pragma once
#include <string>

#include "ui.h"

namespace espresso::ui {

// y de una etiqueta para que el texto caiga donde el CSS del diseño pone la caja de línea 1 (top):
// la altura de línea de LVGL es ~1,2x el tamaño, y el CSS usa line-height 1.
inline int ey(int top, Fte f) { return top - px(f) / 10; }
// y de una etiqueta de una línea para que quede centrada en la vertical cy.
inline int cy_txt(int cy, Fte f) { return cy - px(f) * 6 / 10; }

// La fuente no tiene la raya larga (—): se pinta con la media (–).
inline std::string sin_raya(const std::string& s) {
  std::string r;
  r.reserve(s.size());
  for (size_t i = 0; i < s.size(); i++) {
    if (i + 2 < s.size() && (uint8_t) s[i] == 0xE2 && (uint8_t) s[i + 1] == 0x80 && (uint8_t) s[i + 2] == 0x94) {
      r += "\xE2\x80\x93";
      i += 2;
    } else {
      r += s[i];
    }
  }
  return r;
}

// Sonido de prueba pedido por la pantalla Sonidos: -1 = ninguno, si no el número de `Evento`.
// El componente espresso lo recoge en su loop y lo encola en el altavoz.
inline int& sonido_pendiente() {
  static int s = -1;
  return s;
}

// Botón con dos líneas de texto (nombre y nota) alineadas a la izquierda.
struct Boton2 {
  lv_obj_t *obj = nullptr, *nom = nullptr, *nota = nullptr;
};
inline Boton2 boton_dos(lv_obj_t* padre, const char* nombre, const char* nota, int x, int y, int w, int h,
                        std::function<void()> accion, Fte fnom, Fte fnota, int y_nom, int y_nota, int margen = 24) {
  Boton2 b;
  b.obj = boton(padre, "", Estilo::Secundario, x, y, w, h, std::move(accion), fnom);
  b.nom = etiqueta(b.obj, fnom, col::BLANCO, nombre, margen, y_nom, w - 2 * margen);
  b.nota = etiqueta(b.obj, fnota, col::TEXTO3, nota, margen, y_nota, w - 2 * margen);
  return b;
}
// Estilo "activo" (azul, textos oscuros) o "normal" (superficie, blanco y gris).
inline void boton_dos_estilo(const Boton2& b, bool activo) {
  boton_estilo(b.obj, activo ? Estilo::Molido : Estilo::Secundario);
  color_texto(b.nom, activo ? col::TEXTO_OSCURO : col::BLANCO);
  color_texto(b.nota, activo ? col::TEXTO_OSCURO : col::TEXTO3);
}

}  // namespace espresso::ui
