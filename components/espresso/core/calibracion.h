// Calibración del molino y alta de café nuevo: giro recomendado y seguimiento de los tiros. Puro.
#pragma once

namespace espresso {

// Giro del dial tras un tiro de `t` segundos: d = centro de la diana - t; |d| > 8 -> 1, > 3 -> 0,5, si no 0,25.
// Positivo = a la derecha (más fino, tiro rápido); negativo = a la izquierda (más grueso); 0 si d == 0.
float giro(float t, int d_min, int d_max);

class Calibracion {
 public:
  static constexpr int MAX = 16;
  Calibracion(int d_min = 18, int d_max = 23, bool alta = false) : alta(alta), d_min_(d_min), d_max_(d_max) {}

  // Registra un tiro (segundos desde la primera gota, g de molido). El primero válido fija la dosis de
  // referencia; uno que difiera > 0,25 g de ella es nulo y no cuenta.
  void tiro(float t, float molido);
  bool nulo() const { return nulo_; }            // el último tiro registrado fue nulo
  bool terminada() const { return terminada_; }  // el último tiro válido cayó en la diana
  int tiros() const { return n_; }               // tiros válidos
  float t(int i) const { return (i >= 0 && i < n_) ? t_[i] : 0.f; }
  float ultimo_t() const { return n_ ? t_[n_ - 1] : 0.f; }
  bool hay_ref() const { return hay_ref_; }
  float ref() const { return ref_; }                  // dosis molida del primer tiro válido
  float ultimo_molido() const { return ultimo_molido_; }  // molido del último tiro (válido o nulo)
  // Segundos que cambia el tiempo por medio número de dial (0 si aún no hay dos tiros).
  float segundos_por_medio() const;
  int d_min() const { return d_min_; }
  int d_max() const { return d_max_; }

  bool alta = false;  // calibración de un café nuevo (cambia los textos del final)

 private:
  int d_min_, d_max_;
  float t_[MAX] = {};
  int n_ = 0;
  bool hay_ref_ = false, nulo_ = false, terminada_ = false;
  float ref_ = 0, ultimo_molido_ = 0;
};

}  // namespace espresso
