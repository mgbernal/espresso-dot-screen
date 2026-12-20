#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "evento.h"

namespace espresso {
// Sintetiza el sonido del evento en PCM mono de 16 bits. volumen 0 -> vacio.
void sintetizar(Evento e, float volumen, uint32_t frecuencia_muestreo, std::vector<int16_t>& pcm);

// Lo mismo por trozos, para no bloquear el loop: iniciar(), avanzar(n) hasta que devuelva true y volcar().
// El resultado es idéntico al de sintetizar(). Un solo hilo; la mezcla (float) se reutiliza entre eventos.
class Sintetizador {
 public:
  void iniciar(Evento e, uint32_t frecuencia_muestreo);
  // Calcula como mucho `max_muestras` muestras más; true cuando ya está todo calculado.
  bool avanzar(size_t max_muestras);
  bool terminado() const { return activo_ && hecho_ >= len_; }
  size_t total() const { return len_; }  // muestras del sonido iniciado
  // PCM con la ganancia pedida (0..1; con 1 el pico es 0,45 de fondo de escala; el volumen real lo pone el códec). Vacío si no ha terminado o volumen 0.
  void volcar(float volumen, std::vector<int16_t>& pcm) const;

 private:
  struct Nota {
    float f0, f1;
    float inicio, dur;
    bool campana;
    size_t i0, cnt;
    float tau, fase, fase2, fase3;
  };
  std::vector<Nota> notas_;
  std::vector<float> mez_;
  uint32_t fs_ = 0;
  size_t len_ = 0, hecho_ = 0;
  float y_ = 0, y2_ = 0, pico_ = 0;
  size_t pad_ = 0;
  bool activo_ = false;
};
}  // namespace espresso
