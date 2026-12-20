// Prueba del Oído: senoidales conocidas -> tono, banda y nivel esperados.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

#include "duplex_i2s/oido.h"

static oido::Oido::Resumen escuchar(std::vector<float> frecs, float amp, float ruido = 0) {
  oido::Oido o;
  std::vector<int16_t> m(oido::Oido::N * oido::Oido::BLOQUES_POR_RESUMEN);
  unsigned semilla = 1;
  for (size_t i = 0; i < m.size(); i++) {
    float v = 0;
    for (float f : frecs)
      v += amp * std::sin(2 * M_PI * f * i / 16000.0);
    semilla = semilla * 1103515245u + 12345u;
    v += ruido * (((semilla >> 16) & 0x7fff) / 16384.0f - 1.0f);
    m[i] = int16_t(std::lround(std::fmax(-32768.f, std::fmin(32767.f, v))));
  }
  bool nuevo = false;
  for (size_t i = 0; i < m.size(); i += 256)  // como el micro: trozos de 256
    nuevo |= o.alimentar(&m[i], 256);
  assert(nuevo);
  return o.resumen();
}

int main() {
  // Senoidal de 1 kHz a la mitad de escala: -9 dBFS (-6 de amplitud, -3 por ser senoidal)
  auto r = escuchar({1000.f}, 16384.f);
  std::printf("1k: nivel %.2f tono %.1f banda1k %.2f banda500 %.2f\n", r.nivel, r.tono, r.bandas[4], r.bandas[3]);
  assert(std::fabs(r.nivel - (-9.03f)) < 0.3f);
  assert(std::fabs(r.tono - 1000.f) < 8.f);
  assert(std::fabs(r.bandas[4] - r.nivel) < 0.3f);
  assert(r.bandas[3] < r.nivel - 30);
  assert(r.recorte == 0);

  // Zumbido de bomba: 100 Hz fuerte y algo de 50 Hz -> tono 100, banda de 125 Hz
  r = escuchar({100.f}, 8000.f);
  std::printf("100: nivel %.2f tono %.1f b63 %.2f b125 %.2f\n", r.nivel, r.tono, r.bandas[0], r.bandas[1]);
  assert(std::fabs(r.tono - 100.f) < 8.f);
  assert(r.bandas[1] > r.bandas[0]);

  // Siseo de vapor (ruido blanco): más potencia en las bandas altas (más anchas)
  r = escuchar({}, 0, 6000.f);
  std::printf("ruido: nivel %.2f b250 %.2f b4k %.2f b8k %.2f\n", r.nivel, r.bandas[2], r.bandas[6], r.bandas[7]);
  assert(r.bandas[6] > r.bandas[2] + 10);

  // Recorte
  r = escuchar({440.f}, 40000.f);
  assert(r.recorte > 0);

  // Silencio
  r = escuchar({}, 0);
  assert(r.nivel <= -119.f);
  std::puts("test_oido OK");
}
