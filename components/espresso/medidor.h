// Mide cuánto tarda LVGL en dibujar y enviar cada cuadro, y lo escribe en el registro cada 5 s si hubo dibujo.
#pragma once
#include <cstdint>

#include "zz_core_flujo.h"

namespace esphome::espresso_app {

class Medidor {
 public:
  void iniciar();  // con LVGL ya iniciado
  void informar(uint32_t ms, ::espresso::Paso paso);

 protected:
  static constexpr uint32_t CADA_MS = 5000;
  uint32_t t0_{0}, suma_us_{0}, max_us_{0}, n_{0}, lentos_{0}, ult_ms_{0};
  int paso_{0};
  bool dibujando_{false};
};

}  // namespace esphome::espresso_app
