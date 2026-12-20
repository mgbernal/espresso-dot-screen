// Pruebas de core/reposo.h: cuándo se apaga la pantalla y qué la enciende.
#include <cstdio>
#include "espresso/core/reposo.h"
using namespace espresso;
using A = Reposo::Accion;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)

struct Banco {
  Reposo r;
  Reposo::Entrada e;
  explicit Banco(uint8_t min, uint32_t ms0 = 5000) { r.minutos(min); e.ms = ms0; r.mirar(e); }
  A pasa(int s) {  // devuelve la primera acción
    for (int i = 0; i < s * 10; i++) {
      e.ms += 100;
      const A a = r.mirar(e);
      if (a != A::Nada) return a;
    }
    return A::Nada;
  }
  A toca() {
    e.ms += 30; e.pulsado = true;
    const A a = r.mirar(e);
    e.ms += 30; e.pulsado = false;
    r.mirar(e);
    return a;
  }
};

int main() {
  {  // se apaga a su hora, y solo un toque la enciende
    Banco b(10);
    CHECK(b.pasa(599) == A::Nada);
    CHECK(b.pasa(2) == A::Apagar && b.r.apagada());
    b.e.peso = 250;  // en el inicio, poner algo en la báscula no la enciende
    CHECK(b.pasa(3600) == A::Nada && b.r.apagada());
    CHECK(b.toca() == A::Encender && !b.r.apagada());
    CHECK(b.pasa(599) == A::Nada);
  }
  {  // tocar, pesar o cambiar de pantalla es usarla
    Banco b(2);
    b.pasa(100); b.toca();
    CHECK(b.pasa(119) == A::Nada);
    b.e.peso = 18;
    CHECK(b.pasa(119) == A::Nada);
    b.e.cambio_n++;
    CHECK(b.pasa(119) == A::Nada);
    b.e.peso = 18.2f;  // el baile de la báscula no cuenta
    CHECK(b.pasa(2) == A::Apagar);
  }
  {  // dedo puesto: ni se apaga, ni el mismo toque que la apagó la vuelve a encender
    Banco b(2);
    b.e.pulsado = true;
    CHECK(b.pasa(300) == A::Nada);
    b.r.apagar();
    CHECK(b.pasa(5) == A::Nada && b.r.apagada());
    b.e.pulsado = false; b.pasa(1);
    CHECK(b.toca() == A::Encender);
  }
  {  // con un café entre manos espera al menos 10 minutos, y si algo se mueve se enciende sola
    Banco b(2);
    b.e.trabajando = true;
    CHECK(b.pasa(599) == A::Nada);
    CHECK(b.pasa(2) == A::Apagar);
    b.e.peso = 1.5f;
    CHECK(b.pasa(1) == A::EncenderYa && !b.r.apagada());
    CHECK(b.pasa(601) == A::Apagar);
    b.e.cambio_n++;
    CHECK(b.pasa(1) == A::EncenderYa);
  }
  {  // 0 = nunca; y el cambio de ajuste vale al momento
    Banco b(0);
    CHECK(b.pasa(20000) == A::Nada);
    b.toca();
    b.r.minutos(5);
    CHECK(b.pasa(298) == A::Nada && b.pasa(3) == A::Apagar);
  }
  {  // el reloj da la vuelta
    Banco b(2, 0xFFFFFFFFu - 60000u);
    CHECK(b.pasa(119) == A::Nada && b.pasa(2) == A::Apagar);
  }
  CHECK(Reposo::otro(10, 1) == 20 && Reposo::otro(60, 1) == 0 && Reposo::otro(0, 1) == 0);
  CHECK(Reposo::otro(0, -1) == 60 && Reposo::otro(2, -1) == 2 && Reposo::otro(7, 1) == 10);
  CHECK(Reposo::valido(10) && Reposo::valido(0) && !Reposo::valido(7));
  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_reposo OK\n");
}
