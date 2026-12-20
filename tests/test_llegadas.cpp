// Pruebas de llegadas.h: cuándo llegó cada trama y con qué ritmo.
#include <cstdio>
#include <memory>

#include "timemore_dot/llegadas.h"
using namespace timemore;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)

int main() {
  const uint8_t a[] = {1, 2, 3}, b[] = {1, 2, 4}, c[] = {9};
  {
    Llegadas l;
    l.llega(a, 3, 1000);
    l.llega(b, 3, 1100);
    CHECK(l.de(a, 3, 1150) == 1000);
    CHECK(l.de(b, 3, 1150) == 1100);
    CHECK(l.de(a, 3, 1200) == 1200);  // nadie la apuntó: la hora de ahora
  }
  {  // ESPHome tiró una: no se arrastra el retraso
    Llegadas l;
    l.llega(a, 3, 1000);
    l.llega(b, 3, 1100);
    l.llega(c, 1, 1200);
    CHECK(l.de(b, 3, 1210) == 1100);
    CHECK(l.de(c, 1, 1210) == 1200);
  }
  {  // el loop se queda parado: se llena sin pisar nada y luego sigue bien
    Llegadas l;
    for (uint8_t i = 0; i < 40; i++) l.llega(&i, 1, 1000 + i);
    for (uint8_t i = 0; i < 32; i++) CHECK(l.de(&i, 1, 1100) == 1000u + i);
    const uint8_t x = 35, y = 77;
    CHECK(l.de(&x, 1, 1100) == 1100);
    l.llega(&y, 1, 1200);
    CHECK(l.de(&y, 1, 1201) == 1200);
  }
  {  // el reloj de 32 bits da la vuelta
    Llegadas l;
    l.llega(a, 3, 0xFFFFFFF0u);
    CHECK(l.de(a, 3, 20) == 0xFFFFFFF0u);
  }
  {
    Ritmo r;
    CHECK(r.media() == 0 && r.espera() == 0);
    r.peso(1000, 1010);
    r.peso(1100, 1130);
    r.peso(1300, 1300);
    CHECK(r.n == 3 && r.media() == 150.f && r.hueco_max == 200 && r.espera_max == 30);
    CHECK(r.espera() > 13.3f && r.espera() < 13.4f);
  }
  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_llegadas OK\n");
  return 0;
}
