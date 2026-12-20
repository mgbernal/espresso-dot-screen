#include "modelo.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace espresso {

void poner_nombre(Cafe& c, const char* nombre) {
  std::strncpy(c.nombre, nombre ? nombre : "", sizeof(c.nombre) - 1);
  c.nombre[sizeof(c.nombre) - 1] = 0;
}

void sanear(Cafe& c) {
  c.nombre[sizeof(c.nombre) - 1] = 0;
  if (static_cast<uint8_t>(c.tueste) > static_cast<uint8_t>(Tueste::Oscuro)) c.tueste = Tueste::Medio;
  auto lim = [](float x, float a, float b, float defecto) {
    if (!std::isfinite(x)) return defecto;
    return x < a ? a : (x > b ? b : x);
  };
  c.dosis = lim(c.dosis, DOSIS_MIN, DOSIS_MAX, 18.f);
  c.ratio = lim(c.ratio, RATIO_MIN, RATIO_MAX, 2.f);
  c.dial = lim(c.dial, DIAL_MIN, DIAL_MAX, 0.f);
  c.d_min = static_cast<uint8_t>(c.d_min < DMIN_MIN ? DMIN_MIN : (c.d_min > DMIN_MAX ? DMIN_MAX : c.d_min));
  c.temp = static_cast<uint8_t>(c.temp < TEMP_MIN ? TEMP_MIN : (c.temp > TEMP_MAX ? TEMP_MAX : c.temp));
}

Cafe receta_partida(Tueste t, const Cafe& base) {
  Cafe c{};
  c.tueste = t;
  c.dia_tueste = -1;
  c.dosis = base.dosis;
  c.dial = base.dial;
  switch (t) {
    case Tueste::Claro: c.ratio = 2.2f; c.d_min = 20; c.temp = 94; break;
    case Tueste::Medio: c.ratio = 2.0f; c.d_min = 18; c.temp = 93; break;
    case Tueste::Oscuro: c.ratio = 1.8f; c.d_min = 16; c.temp = 91; break;
  }
  return c;
}

int dias_desde(int32_t hoy, int32_t dia_tueste) {
  if (hoy < 0 || dia_tueste < 0) return -1;
  return (int) (hoy - dia_tueste);
}

Cafe& Cafes::at(int i) {
  if (i < 0) i = 0;
  if (i >= n_) i = n_ - 1;
  return c_[i];
}
const Cafe& Cafes::at(int i) const {
  if (i < 0) i = 0;
  if (i >= n_) i = n_ - 1;
  return c_[i];
}

bool Cafes::anadir(const Cafe& c) {
  if (n_ >= MAX) return false;
  c_[n_++] = c;
  return true;
}

bool Cafes::eliminar(int i) {
  if (n_ <= 1 || i < 0 || i >= n_) return false;
  for (int k = i; k < n_ - 1; k++) c_[k] = c_[k + 1];
  n_--;
  if (i == uso_) uso_ = 0;
  else if (i < uso_) uso_--;
  return true;
}

void Cafes::usar(int i) {
  if (i >= 0 && i < n_) uso_ = i;
}

void Cafes::ejemplos() {
  auto mk = [](const char* nombre, Tueste t, float dosis, float ratio, uint8_t dmin, uint8_t temp, float dial) {
    Cafe c{};
    poner_nombre(c, nombre);
    c.tueste = t; c.dia_tueste = -1; c.dosis = dosis; c.ratio = ratio; c.d_min = dmin; c.temp = temp; c.dial = dial;
    return c;
  };
  c_[0] = mk("Etiopía Guji", Tueste::Claro, 17, 2.2f, 20, 94, 14.5f);
  c_[1] = mk("Brasil Cerrado", Tueste::Medio, 18, 2.0f, 18, 93, 16);
  c_[2] = mk("Sumatra", Tueste::Oscuro, 18, 1.8f, 16, 91, 17.5f);
  n_ = 3;
  uso_ = 0;
}

bool Cafes::cargar(const Cafe* v, int n, int uso) {
  if (!v || n < 1 || n > MAX) return false;
  for (int i = 0; i < n; i++) {
    c_[i] = v[i];
    c_[i].nombre[sizeof(c_[i].nombre) - 1] = 0;
  }
  n_ = n;
  uso_ = (uso >= 0 && uso < n) ? uso : 0;
  return true;
}

std::string fmt1(float x) {
  if (std::fabs(x) < 0.05f) x = 0;
  char b[24];
  std::snprintf(b, sizeof b, "%.1f", (double) x);
  for (char* p = b; *p; p++)
    if (*p == '.') *p = ',';
  return b;
}

std::string fmt_dial(float x) {
  const long v = std::lround(x * 100.f);
  if (v % 10 == 0) return fmt1(x);
  char b[24];
  std::snprintf(b, sizeof b, "%ld,%02ld", v / 100, v % 100);
  return b;
}

std::string fmt_eureka(float dial) {
  const int v = (int) (dial / DIAL_VUELTA);
  return std::to_string(v) + " · " + fmt_dial(dial - (float) v * DIAL_VUELTA);
}

std::string fmt0(float x) {
  char b[24];
  std::snprintf(b, sizeof b, "%d", (int) std::lround(x));
  return b;
}

std::string ratio_txt(float r) {
  float x = std::round(r * 10.f) / 10.f;
  if (std::fabs(x - std::round(x)) < 0.01f) return "1:" + fmt0(x);
  return "1:" + fmt1(x);
}

}  // namespace espresso
