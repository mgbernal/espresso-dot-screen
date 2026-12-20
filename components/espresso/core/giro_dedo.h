// Girar el dial del molino con el dedo: de por dónde pasa el dedo a cuartos de número. Puro.
#pragma once
#include <cstdint>

namespace espresso {

class GiroDedo {
 public:
  // Posición respecto al centro del dial, en px (y hacia abajo)
  void empieza(float x, float y);
  // Cuartos que hay que sumar al número. Hacia la derecha (como el reloj) baja: es moler más fino.
  int mueve(float x, float y);

 private:
  float ang_ = 0, cuartos_ = 0;  // lo girado desde el último salto
  bool ok_ = false;              // hay un ángulo anterior con el que comparar
};

}  // namespace espresso
