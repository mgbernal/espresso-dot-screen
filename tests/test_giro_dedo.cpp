// Pruebas de giro_dedo.*: girar el dial del molino con el dedo.
#include <cmath>
#include <cstdio>

#include "espresso/core/giro_dedo.h"
using namespace espresso;

static int fallos = 0;
#define CHECK_EQ(a, b)                                                                     \
  do {                                                                                     \
    const int _a = (a), _b = (b);                                                          \
    if (_a != _b) {                                                                        \
      std::printf("FALLO %s:%d  %s = %d, esperaba %d\n", __FILE__, __LINE__, #a, _a, _b);  \
      fallos++;                                                                            \
    }                                                                                      \
  } while (0)

// El dedo va de `a` a `b` grados (0 = derecha, sentido del reloj) a `r` px del centro; devuelve los cuartos girados.
static int arco(GiroDedo& g, float a, float b, float r = 200, int n = 60) {
  const float k = 3.14159265f / 180;
  int q = 0;
  g.empieza(r * std::cos(a * k), r * std::sin(a * k));
  for (int i = 1; i <= n; i++) {
    const float x = (a + (b - a) * i / n) * k;
    q += g.mueve(r * std::cos(x), r * std::sin(x));
  }
  return q;
}

int main() {
  GiroDedo g;
  CHECK_EQ(arco(g, 0, 18), -4);       // un número (18°) a la derecha: más fino
  CHECK_EQ(arco(g, 18, 0), 4);        // y a la izquierda, más grueso
  CHECK_EQ(arco(g, 0, 360), -80);     // una vuelta entera
  CHECK_EQ(arco(g, 170, 190), -4);    // por la izquierda, donde el ángulo salta de 180 a -180
  CHECK_EQ(arco(g, 190, 170), 4);
  CHECK_EQ(arco(g, 90, 91.5f), 0);    // un temblor no mueve nada
  CHECK_EQ(arco(g, 0, 18, 90), -4);   // igual de cerca del centro
  CHECK_EQ(arco(g, 0, 90, 200, 2), -20);  // dos lecturas muy separadas
  {                                   // parado en el borde entre dos cuartos, no baila
    const float k = 3.14159265f / 180;
    g.empieza(200, 0);
    int saltos = 0;
    for (int i = 0; i < 40; i++) {
      const float a = (i % 2 ? 3.1f : 2.4f) * k;
      saltos += std::abs(g.mueve(200 * std::cos(a), 200 * std::sin(a)));
    }
    CHECK_EQ(saltos, 1);
  }
  {                                   // cruzar por el centro no es girar media vuelta
    g.empieza(200, 1);
    int q = 0;
    for (int x = 190; x >= -200; x -= 10) q += g.mueve(x, 1);
    CHECK_EQ(q, 0);
  }
  CHECK_EQ(GiroDedo().mueve(200, 0), 0);  // sin empezar
  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_giro_dedo OK\n");
  return 0;
}
