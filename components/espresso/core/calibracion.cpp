#include "calibracion.h"

#include <cmath>

namespace espresso {

float giro(float t, int d_min, int d_max) {
  const float d = (d_min + d_max) / 2.f - t;
  if (d == 0.f) return 0.f;
  const float mag = std::fabs(d) > 8.f ? 1.f : (std::fabs(d) > 3.f ? 0.5f : 0.25f);
  return d > 0.f ? mag : -mag;
}

void Calibracion::tiro(float t, float molido) {
  ultimo_molido_ = molido;
  if (hay_ref_ && std::fabs(molido - ref_) > 0.25f) {
    nulo_ = true;
    terminada_ = false;
    return;
  }
  nulo_ = false;
  if (!hay_ref_) {
    hay_ref_ = true;
    ref_ = molido;
  }
  if (n_ == MAX) {  // lleno: descarta el más antiguo
    for (int i = 0; i < MAX - 1; i++) t_[i] = t_[i + 1];
    n_--;
  }
  t_[n_++] = t;
  terminada_ = t >= (float) d_min_ && t <= (float) d_max_;
}

float Calibracion::segundos_por_medio() const {
  if (n_ < 2) return 0.f;
  float g = 0.f;
  for (int i = 0; i < n_ - 1; i++) g += giro(t_[i], d_min_, d_max_);
  if (g == 0.f) return 0.f;
  return std::fabs((t_[n_ - 1] - t_[0]) / g / 2.f);
}

}  // namespace espresso
