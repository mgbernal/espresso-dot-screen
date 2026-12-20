#include <cassert>
#include <cmath>
#include <cstdio>
#include "espresso/core/sonido.h"
using namespace espresso;

int main() {
  const uint32_t fs = 16000;
  std::vector<int16_t> p;
  sintetizar(Evento::Stop, 0.0f, fs, p);
  assert(p.empty());
  for (int i = 0; i <= (int) Evento::Aviso; i++) {
    Evento e = (Evento) i;
    sintetizar(e, 1.0f, fs, p);
    assert(!p.empty());
    int maxv = 0;
    for (auto v : p) maxv = std::max(maxv, std::abs((int) v));
    assert(maxv <= 32767 * 0.46);  // pico ~0,45 del fondo de escala: sin recorte
    assert(maxv > 32767 * 0.40);
    assert(p.size() > 640);
    // silencio de ~20 ms al principio y al final (sin clics) y ambos extremos en cero
    assert(p.front() == 0 && p.back() == 0);
    for (int k = 0; k < 300; k++) assert(std::abs(p[k]) < 40 && std::abs(p[p.size() - 1 - k]) < 40);
    // sin saltos bruscos entre muestras (un clic sería un escalón grande)
    for (size_t k = 1; k < p.size(); k++) assert(std::abs((int) p[k] - (int) p[k - 1]) < 32767 * 0.3);
  }
  sintetizar(Evento::Stop, 1.0f, fs, p);
  double s = p.size() / (double) fs;
  assert(s > 1.5 && s < 1.6);  // 1,5 s + 2 x 20 ms de silencio
  std::vector<int16_t> q0;
  sintetizar(Evento::EnSuPunto, 1.0f, fs, q0);
  assert(q0.size() / (double) fs > 0.48 && q0.size() / (double) fs < 0.52);
  std::vector<int16_t> q;
  sintetizar(Evento::Stop, 0.35f, fs, q);
  int m1 = 0, m2 = 0;
  for (auto v : p) m1 = std::max(m1, std::abs((int) v));
  for (auto v : q) m2 = std::max(m2, std::abs((int) v));
  assert(m2 < m1 * 0.5);
  // Síntesis por trozos: mismo resultado que sintetizar() y nunca más de `trozo` muestras por llamada
  for (int i = 0; i <= (int) Evento::Aviso; i++) {
    Evento e = (Evento) i;
    std::vector<int16_t> todo, partes;
    sintetizar(e, 1.0f, fs, todo);
    Sintetizador s;
    s.iniciar(e, fs);
    int llamadas = 0;
    while (!s.avanzar(1000)) {
      llamadas++;
      assert(llamadas < 100);
    }
    s.volcar(1.0f, partes);
    assert(partes == todo);
    assert(s.total() == todo.size());
    assert(llamadas >= (int) (todo.size() / 1000) - 1);
    std::vector<int16_t> bajo;
    s.volcar(0.35f, bajo);
    sintetizar(e, 0.35f, fs, todo);
    assert(bajo == todo);
  }
  {
    Sintetizador s;
    s.iniciar(Evento::Stop, fs);
    assert(!s.avanzar(1));  // 1 muestra por llamada: no termina de golpe
    s.volcar(1.0f, p);      // volcar antes de terminar no revienta y deja vacío
    assert(p.empty());
  }
  std::puts("test_sonido OK");
  return 0;
}
