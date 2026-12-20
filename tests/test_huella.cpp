// Pruebas de huella.*: la curva resumida y cuál se queda como la del mejor tiro de cada café.
#include <cstdio>
#include <cstring>
#include <vector>

#include "espresso/core/huella.h"
using namespace espresso;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)

static Tiro mk(uint8_t cafe, SaborTiro s = SaborTiro::SinMarcar, uint8_t marcas = 0) {
  Tiro t{};
  t.cafe_id = cafe; t.dosis = 180; t.molido = 180; t.taza = 360; t.seg = 210;
  t.dial = 1450; t.ratio = 20; t.d_min = 18; t.temp = 94; t.marcas = marcas; t.sabor = s;
  std::strcpy(t.nombre, "Cerrado");
  return t;
}

static Huella curva(uint32_t num, uint8_t cafe) {
  Muestra m[2] = {{0, 0}, {21, 36}};
  return hacer_huella(m, 2, 21.f, num, cafe);
}

int main() {
  // ---- resumen de la curva
  {
    Muestra m[4] = {{0, 0}, {0.9f, 0.9f}, {2.1f, 3.3f}, {3.f, 3.3f}};
    Huella h = hacer_huella(m, 4, 2.2f, 5, 3);
    CHECK(h.num == 5 && h.cafe_id == 3);
    CHECK(h.n == 6);  // 0; 0,5; 1; 1,5; 2 y 2,5 (el primero tras el final)
    CHECK(h.g[0] == 0 && h.g[1] == 5 && h.g[2] == 11 && h.g[3] == 21 && h.g[4] == 31 && h.g[5] == 33);
    CHECK(hacer_huella(m, 1, 2.f, 5, 3).n == 0);
    CHECK(hacer_huella(m, 4, 0.f, 5, 3).n == 0);
    // un tiro larguísimo se corta en Huella::N puntos
    Muestra l[2] = {{0, 0}, {200, 60}};
    CHECK(hacer_huella(l, 2, 200.f, 1, 1).n == Huella::N);
  }

  std::vector<Tiro> mem((size_t) Cuaderno::MAX);
  Cuaderno q(mem.data());
  Cafes cafes;
  cafes.at(0).id = 1;
  cafes.at(1).id = 2;
  cafes.at(2).id = 3;
  Huellas hs;

  // ---- un tiro sin probar no es el mejor: no se guarda
  uint32_t n1 = q.anadir(mk(2));
  Huella u = curva(n1, 2);
  CHECK(!hs.revisar(q, cafes, &u) && hs.de(2) == nullptr);
  // ---- Rico en la diana: pasa a ser su huella
  Tiro t = *q.tiro(n1);
  t.sabor = SaborTiro::Rico;
  q.cambiar(n1, t);
  const uint32_t v0 = hs.version();
  CHECK(hs.revisar(q, cafes, &u) && hs.de(2) != nullptr && hs.de(2)->num == n1);
  CHECK(hs.version() != v0);
  CHECK(!hs.revisar(q, cafes, &u));  // ya estaba
  int sucia = hs.sacar_sucia();
  CHECK(sucia >= 0 && hs.hueco(sucia).num == n1 && hs.sacar_sucia() == -1);
  CHECK(hs.de(1) == nullptr && hs.de(0) == nullptr);

  // ---- un tiro peor después no la cambia; uno favorito, sí
  uint32_t n2 = q.anadir(mk(2, SaborTiro::Amargo));
  Huella u2 = curva(n2, 2);
  CHECK(!hs.revisar(q, cafes, &u2) && hs.de(2)->num == n1);
  t = *q.tiro(n2);
  t.marcas |= FAVORITO;
  q.cambiar(n2, t);
  CHECK(hs.revisar(q, cafes, &u2) && hs.de(2)->num == n2);
  CHECK(hs.sacar_sucia() == sucia);  // mismo hueco: una por café

  // ---- otro café tiene la suya aparte
  uint32_t n3 = q.anadir(mk(3, SaborTiro::Rico));
  Huella u3 = curva(n3, 3);
  CHECK(hs.revisar(q, cafes, &u3) && hs.de(3)->num == n3 && hs.de(2)->num == n2);

  // ---- se borra el tiro: se va su huella
  hs.sacar_sucia();
  CHECK(q.borrar(n3));
  CHECK(hs.revisar(q, cafes, nullptr) && hs.de(3) == nullptr);
  CHECK(hs.sacar_sucia() >= 0);
  // ---- se elimina el café: también
  cafes.at(1).id = 9;
  CHECK(hs.revisar(q, cafes, nullptr) && hs.de(2) == nullptr);

  // ---- cargar no deja nada pendiente
  Huellas otra;
  Huella c = curva(7, 1);
  otra.cargar(2, c);
  CHECK(otra.de(1) != nullptr && otra.de(1)->num == 7 && otra.sacar_sucia() == -1);

  if (fallos) {
    std::printf("%d fallos\n", fallos);
    return 1;
  }
  std::printf("test_huella OK\n");
  return 0;
}
