// Pruebas del resumen para Home Assistant: último tiro que cuenta, cifras, sabores, tueste y lavado.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "espresso/core/casa.h"
using namespace espresso;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)

struct Q {
  std::vector<Tiro> mem{(size_t) Cuaderno::MAX};
  Cuaderno c{mem.data()};
};

static Cafe cafe(int32_t dia = -1) {
  Cafe c{};
  poner_nombre(c, "Choko Monkey");
  c.dia_tueste = dia;
  return c;
}

static Tiro tiro(uint8_t marcas = 0) {
  Tiro t{};
  std::strcpy(t.nombre, "Etiopía Guji");
  t.molido = 172;
  t.taza = 348;
  t.seg = 270;
  t.dial = 1300;
  t.marcas = marcas;
  return t;
}

static bool cerca(float a, float b) { return std::fabs(a - b) < 0.001f; }
static Casa de(const Cuaderno* q) { return casa(q, cafe(), 20800, 0, 100, 0); }

static void sin_tiros() {
  Q q;
  for (const Cuaderno* p : {(const Cuaderno*) &q.c, (const Cuaderno*) nullptr}) {
    const Casa c = de(p);
    CHECK(c.cafe == "Choko Monkey");
    CHECK(std::isnan(c.num) && std::isnan(c.taza) && std::isnan(c.seg) && std::isnan(c.ratio));
    CHECK(c.tiro_cafe.empty() && c.molino.empty() && c.sabor.empty());
  }
}

static void ultimo_bueno() {
  Q q;
  q.c.anadir(tiro(PRUEBA));
  CHECK(std::isnan(de(&q.c).num));  // solo hay uno de calibración
  q.c.anadir(tiro());
  q.c.anadir(tiro(PRUEBA));
  q.c.anadir(tiro(RARO));
  CHECK(de(&q.c).num == 2);
  q.c.anadir(tiro(FAVORITO));
  CHECK(de(&q.c).num == 5);
}

static void cifras() {
  Q q;
  q.c.anadir(tiro());
  const Casa c = de(&q.c);
  CHECK(c.tiro_cafe == "Etiopía Guji");
  CHECK(cerca(c.taza, 34.8f));
  CHECK(cerca(c.seg, 27.f));
  CHECK(cerca(c.ratio, 2.f));
  CHECK(c.molino == "0 · 13,0");
  Tiro t = tiro(SIN_VUELTA);
  t.dial = 1000;
  t.molido = 0;
  q.c.anadir(t);
  CHECK(de(&q.c).molino == "10,0");  // de cuando no se apuntaba la vuelta
  CHECK(std::isnan(de(&q.c).ratio));
}

static void sabores() {
  const char* const TXT[] = {"Sin marcar", "Ácido", "Rico", "Amargo"};
  for (int i = 0; i < 4; i++) {
    Q q;
    Tiro t = tiro();
    t.sabor = (SaborTiro) i;
    q.c.anadir(t);
    CHECK(de(&q.c).sabor == TXT[i]);
  }
}

static void tueste() {
  CHECK(casa(nullptr, cafe(20790), 20800, 0, 100, 0).dias == 10);
  CHECK(std::isnan(casa(nullptr, cafe(20790), -1, 0, 100, 0).dias));
  CHECK(std::isnan(casa(nullptr, cafe(-1), 20800, 0, 100, 0).dias));
  // Su momento (tueste claro por defecto en cafe(): 10–35 días)
  CHECK(casa(nullptr, cafe(20790), 20800, 0, 100, 0).momento == "En su punto");
  CHECK(casa(nullptr, cafe(20795), 20800, 0, 100, 0).momento == "Reposando");
  CHECK(casa(nullptr, cafe(20700), 20800, 0, 100, 0).momento == "Pasándose");
  CHECK(casa(nullptr, cafe(-1), 20800, 0, 100, 0).momento.empty());
  {
    Q q;
    Cafe c = cafe(20700);
    c.id = 3;
    Cata k{};
    k.desde = 5; k.hasta = 120;
    q.c.poner_cata(3, k);
    CHECK(casa(&q.c, c, 20800, 0, 100, 0).momento == "En su punto");
    CHECK(!iguales(casa(&q.c, c, 20800, 0, 100, 0), casa(nullptr, c, 20800, 0, 100, 0)));
  }
}

static void lavado() {
  CHECK(casa(nullptr, cafe(), 0, 63, 100, 0).hasta_lavado == 37);
  CHECK(casa(nullptr, cafe(), 0, 100, 100, 0).hasta_lavado == 0);
  CHECK(casa(nullptr, cafe(), 0, 130, 100, 0).hasta_lavado == 0);
}

static void iguales_con_nan() {
  Casa a = de(nullptr), b = de(nullptr);
  CHECK(iguales(a, b));
  b.sabor = "Rico";
  CHECK(!iguales(a, b));
  b = a;
  b.cambios = 1;
  CHECK(!iguales(a, b));
  b = a;
  b.taza = 30;
  CHECK(!iguales(a, b));
}

int main() {
  sin_tiros(); ultimo_bueno(); cifras(); sabores(); tueste(); lavado(); iguales_con_nan();
  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_casa OK\n");
  return 0;
}
