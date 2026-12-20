#include "giro_dedo.h"

#include <cmath>

namespace espresso {

namespace {
constexpr float PI_F = 3.14159265f;
constexpr float CUARTO = PI_F / 40;  // 20 números por vuelta
constexpr float R_MIN = 70;          // px: más cerca del centro el ángulo salta con nada
constexpr float SALTO = 0.6f;        // de cuarto: más de la mitad, para que no baile en el borde
}  // namespace

void GiroDedo::empieza(float x, float y) {
  cuartos_ = 0;
  ok_ = false;
  mueve(x, y);
}

int GiroDedo::mueve(float x, float y) {
  if (x * x + y * y < R_MIN * R_MIN) {
    ok_ = false;
    return 0;
  }
  const float a = std::atan2(y, x);  // la y baja: crece en el sentido del reloj
  if (ok_) {
    float d = a - ang_;
    if (d > PI_F) d -= 2 * PI_F;
    if (d < -PI_F) d += 2 * PI_F;
    cuartos_ -= d / CUARTO;
  }
  ang_ = a;
  ok_ = true;
  int n = 0;
  for (; cuartos_ >= SALTO; cuartos_ -= 1) n++;
  for (; cuartos_ <= -SALTO; cuartos_ += 1) n--;
  return n;
}

}  // namespace espresso
