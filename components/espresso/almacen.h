// Guarda el cuaderno (tiros y cata) en NVS, un registro por tiro: apuntar uno no reescribe los demás.
// Espacio de nombres "cuaderno": t0..t499 (tiro de cada hueco), c1..c255 (cata por id de café), sig (número siguiente)
// e id (último identificador de café dado); h0..h5, la curva del mejor tiro de cada café (huella.h).
#pragma once
#include <nvs.h>

#include "zz_core_cuaderno.h"
#include "zz_core_huella.h"

namespace esphome::espresso_app {

class Almacen {
 public:
  enum class Paso { Nada, Escrito, Fallo };

  bool abrir();
  void cargar(::espresso::Cuaderno &q, ::espresso::Huellas *hs);
  // Escribe un cambio pendiente. Si falla, lo deja otra vez como pendiente.
  Paso escribir_uno(::espresso::Cuaderno &q, ::espresso::Huellas *hs);

 protected:
  nvs_handle_t h_{0};
  uint32_t sig_{0};  // lo último escrito en `sig`
  uint8_t id_{0};    // y en `id`
};

}  // namespace esphome::espresso_app
