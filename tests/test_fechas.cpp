#include <cassert>
#include <cstdio>
#include "espresso/fechas.h"
using namespace esphome::espresso_app;

int main() {
  assert(dia_de_fecha(1970, 1, 1) == 0);
  assert(dia_de_fecha(2000, 2, 29) == 11016);
  assert(dia_de_fecha(2026, 12, 11) == 20798);
  for (int32_t dia = -800; dia < 40000; dia += 7) {
    int y, m, d;
    fecha_de_dia(dia, y, m, d);
    assert(dia_de_fecha(y, m, d) == dia);
  }
  int y, m, d;
  fecha_de_dia(20798, y, m, d);
  assert(y == 2026 && m == 12 && d == 11);
  std::puts("test_fechas OK");
}
