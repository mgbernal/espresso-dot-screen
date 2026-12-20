#include "stop.h"

#include <cmath>

namespace espresso {

namespace {
float lim(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
float r1(float x) { return std::round(x * 10.f) / 10.f; }
}  // namespace

float margen_g(float antic_s, float caudal) {
  if (!(caudal > 0.f)) caudal = 0.f;
  return lim(antic_s * caudal + RESTO_G, 0.3f, 6.f);
}

float aprende_antic(float antic_s, float final_g, float objetivo_g, float caudal_stop) {
  const float c = caudal_stop > CAUDAL_MIN_STOP ? caudal_stop : CAUDAL_MIN_STOP;
  return lim(r1(antic_s + (final_g - objetivo_g) / c / 2.f), ANTIC_MIN, ANTIC_MAX);
}

float antic_desde_gramos(float margen) {
  if (!std::isfinite(margen)) return ANTIC_DEF;
  return lim(r1((margen - RESTO_G) / 2.f), ANTIC_MIN, ANTIC_MAX);
}

float aprende_margen(float margen, float final_g, float objetivo_g) {
  float m = margen + (final_g - objetivo_g) / 2.f;
  if (m < 0.5f) m = 0.5f;
  if (m > 4.f) m = 4.f;
  return std::round(m * 10.f) / 10.f;
}

float segundos_hasta_stop(float peso, float caudal, float objetivo, float margen) {
  const float resta = objetivo - margen - peso;
  if (resta <= 0.f) return 0.f;
  if (caudal < 0.05f) return -1.f;
  return resta / caudal;
}

}  // namespace espresso
