// La tarea web de la placa tiene 4512 bytes de pila en total: lo que escribe los textos tiene que gastar poca.
// (El primer tiro «Rico» reiniciaba la placa al abrir /cafe: json_cafe + json_tiro + snprintf pedían casi 4 KB.)
#include <ucontext.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "espresso/core/cuaderno_txt.h"
using namespace espresso;

static std::vector<Tiro> mem((size_t) Cuaderno::MAX);
static Cuaderno q{mem.data()};
static Foto foto;
static std::string salida;

static void cabecera() { salida = json_cabecera(foto); }
static void cafe() { salida = json_cafe(foto.cafes[0], q, foto); }
static void tiro() { salida = json_tiro(*q.ultimo(1)); }
static void csv() { salida = csv_tiro(*q.ultimo(1), "2026-12-14 09:27", q.cata(1)); }

static ucontext_t fuera, dentro;

// Bytes de pila que usa f, corriendo sobre una pila propia pintada
static size_t gasto(void (*f)()) {
  static char pila[256 * 1024];
  // Las primeras llamadas enlazan las funciones de la biblioteca, que aquí gasta pila y en la placa no existe. Dos veces:
  // la segunda es la que libera el texto de la primera
  f();
  f();
  std::memset(pila, 0x5A, sizeof pila);
  getcontext(&dentro);
  dentro.uc_stack.ss_sp = pila;
  dentro.uc_stack.ss_size = sizeof pila;
  dentro.uc_link = &fuera;
  makecontext(&dentro, f, 0);
  swapcontext(&fuera, &dentro);
  size_t libre = 0;
  while (libre < sizeof pila && pila[libre] == 0x5A) libre++;
  return sizeof pila - libre;
}

int main() {
#ifdef __SANITIZE_ADDRESS__
  std::printf("test_pila: con ASan la pila no se parece a la de la placa; lo mide compilar.sh\n");
#else
  constexpr size_t MAXIMO = 1200;
  Tiro t{};
  t.cafe_id = 1; t.dosis = 170; t.molido = 170; t.taza = 477; t.seg = 274; t.dial = 2375; t.ratio = 29; t.d_min = 25;
  t.temp = 93; t.sabor = SaborTiro::Rico; t.cuando = 1797240420; t.dias_tueste = 13;
  std::strcpy(t.nombre, "Etiopía - Lalesa GR1");
  std::strcpy(t.nota, "una \"nota\"");
  q.anadir(t);
  Cata c{};
  c.sabores = 15; c.acidez = 1; c.dulzor = 2; c.cuerpo = 3;
  std::strcpy(c.nota, "otra nota");
  q.poner_cata(1, c);
  foto.n = 1;
  foto.cafes[0].id = 1;
  foto.aprendido[0].id = 1;
  foto.aprendido[0].consejo = {"Repite tal cual", "Rico y en su tiempo: ya es tu receta"};
  foto.aprendido[0].hoy = foto.aprendido[0].consejo;

  int fallos = 0;
  const struct { const char* n; void (*f)(); } CASOS[] = {{"json_cabecera", cabecera}, {"json_cafe", cafe}, {"json_tiro", tiro}, {"csv_tiro", csv}};
  for (const auto& k : CASOS) {
    const size_t g = gasto(k.f);
    std::printf("  pila de %s: %zu bytes\n", k.n, g);
    if (g > MAXIMO) { std::printf("FALLO %s gasta más de %zu bytes de pila\n", k.n, MAXIMO); fallos++; }
  }
  cafe();
  if (salida.find("\"mejor\":{\"num\":1,") == std::string::npos) { std::printf("FALLO: sin mejor tiro no se prueba nada\n"); fallos++; }
  if (fallos) return 1;
#endif
  std::printf("test_pila OK\n");
  return 0;
}
