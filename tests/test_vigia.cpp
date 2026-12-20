// Pruebas de core/vigia_red.h: cuándo preguntar al router y cuándo reconectar el Wi-Fi.
#include <cstdio>
#include "espresso/core/vigia_red.h"
using namespace espresso;
using A = VigiaRed::Accion;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)

struct Banco {
  VigiaRed v;
  uint32_t ms;
  int preguntas = 0, reconexiones = 0;
  explicit Banco(uint32_t ms0 = 5000) : ms(ms0) {}
  // Pasa `s` segundos con el router contestando o no
  void pasa(int s, bool contesta, bool red = true, bool libre = true) {
    for (int i = 0; i < s; i++, ms += 1000) {
      const A a = v.mirar(ms, red, libre);
      if (a == A::Preguntar) {
        preguntas++;
        v.respuesta(contesta);
      }
      if (a == A::Reconectar) reconexiones++;
    }
  }
};

int main() {
  {  // todo bien: una pregunta por minuto y nada más
    Banco b;
    b.pasa(600, true);
    CHECK(b.preguntas >= 9 && b.preguntas <= 10 && b.reconexiones == 0);
  }
  {  // deja de contestar: insiste pronto y reconecta una vez, antes de dos minutos
    Banco b;
    b.pasa(130, true);
    b.pasa(120, false);
    CHECK(b.reconexiones == 1);
    b.pasa(600, true);
    CHECK(b.reconexiones == 1);
  }
  {  // un fallo suelto no basta
    Banco b;
    b.pasa(130, true);
    b.v.respuesta(false);
    b.v.respuesta(false);
    b.pasa(300, true);
    CHECK(b.reconexiones == 0);
  }
  {  // un router que nunca contesta a estas preguntas no es una caída
    Banco b;
    b.pasa(1800, false);
    CHECK(b.reconexiones == 0);
  }
  {  // en mitad de un café no se toca la red; al terminar, sí
    Banco b;
    b.pasa(130, true);
    b.pasa(300, false, true, false);
    CHECK(b.reconexiones == 0);
    b.pasa(2, false);
    CHECK(b.reconexiones == 1);
  }
  {  // si sigue sin ir, como mucho una reconexión cada 5 minutos
    Banco b;
    b.pasa(130, true);
    b.pasa(1800, false);
    CHECK(b.reconexiones >= 4 && b.reconexiones <= 6);
  }
  {  // sin Wi-Fi ya reconecta ESPHome: ni preguntas ni reconexiones
    Banco b;
    b.pasa(130, true);
    const int n = b.preguntas;
    b.pasa(600, false, false);
    CHECK(b.preguntas == n && b.reconexiones == 0);
  }
  {  // una pregunta en marcha no se repite, pero si se pierde su respuesta no se queda esperando siempre
    VigiaRed v;
    int n = 0;
    for (uint32_t ms = 0; ms < 600000; ms += 1000) n += v.mirar(ms, true, true) == A::Preguntar;
    CHECK(n >= 4 && n <= 10);
  }
  {  // el reloj de milisegundos da la vuelta a los 49 días
    Banco b(0xFFFFFFFFu - 60000u);
    b.pasa(130, true);
    b.pasa(120, false);
    CHECK(b.reconexiones == 1);
  }
  std::printf(fallos ? "%d fallos\n" : "test_vigia OK\n", fallos);
  return fallos != 0;
}
