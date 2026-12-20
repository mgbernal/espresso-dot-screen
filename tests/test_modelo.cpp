// Pruebas de modelo.* y consejo.* (sin ESPHome).
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include "espresso/core/consejo.h"
#include "espresso/core/modelo.h"
using namespace espresso;

static int fallos = 0;
#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c);          \
      fallos++;                                                          \
    }                                                                    \
  } while (0)
#define CHECK_STR(a, b)                                                                     \
  do {                                                                                      \
    std::string _a = (a), _b = (b);                                                         \
    if (_a != _b) {                                                                         \
      std::printf("FALLO %s:%d  \"%s\" != \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); \
      fallos++;                                                                             \
    }                                                                                       \
  } while (0)

static Cafe mk(Tueste t, float ratio, uint8_t temp) {
  Cafe c{};
  std::strcpy(c.nombre, "X");
  c.tueste = t; c.dia_tueste = 0; c.dosis = 18; c.ratio = ratio; c.d_min = 18; c.temp = temp; c.dial = 16;
  return c;
}

int main() {
  // Ejemplos de la spec
  Cafes cs;
  CHECK(cs.size() == 3 && cs.en_uso() == 0);
  CHECK(std::strcmp(cs.at(0).nombre, "Etiopía Guji") == 0 && cs.at(0).tueste == Tueste::Claro);
  CHECK(cs.at(0).dosis == 17.0f && cs.at(0).d_min == 20 && cs.at(0).d_max() == 25 && cs.at(0).temp == 94);
  CHECK(cs.at(2).tueste == Tueste::Oscuro && cs.at(2).dial == 17.5f && cs.at(2).d_min == 16);

  // Recetas de partida
  Cafe base = mk(Tueste::Medio, 2.0f, 93);
  Cafe r = receta_partida(Tueste::Claro, base);
  CHECK(r.tueste == Tueste::Claro && r.ratio == 2.2f && r.d_min == 20 && r.temp == 94);
  CHECK(r.dosis == 18 && r.dial == 16);
  r = receta_partida(Tueste::Oscuro, base);
  CHECK(r.ratio == 1.8f && r.d_min == 16 && r.d_max() == 21 && r.temp == 91);
  r = receta_partida(Tueste::Medio, base);
  CHECK(r.ratio == 2.0f && r.d_min == 18 && r.d_max() == 23 && r.temp == 93);

  // Días desde el tueste
  CHECK(dias_desde(-1, 5) == -1);
  CHECK(dias_desde(100, 88) == 12);
  CHECK(dias_desde(100, -1) == -1);

  // Consejos: TIRO(sabor, segundos, café) con 18 g molidos y la taza en su peso
  const Cafe m = mk(Tueste::Medio, 2.0f, 93);  // 18-23 s, dial 16
  using C = Consejo::Cambio;
  auto ver = [](Sabor s, float t, const Cafe& c, float taza = 0, float molido = 18, bool raro = false, int dias = 20) {
    DatosTiro d;
    d.t = t; d.objetivo = molido * c.ratio; d.taza = taza > 0 ? taza : d.objetivo;
    d.molido = molido; d.dosis = 18; d.raro = raro; d.dias = dias;
    return consejo(s, d, c);
  };
#define VE(x, TXT, PQ, CAMBIO, VALOR)                             \
  do {                                                            \
    const Consejo k = x;                                          \
    CHECK_STR(k.txt, TXT);                                        \
    CHECK_STR(k.porque, PQ);                                      \
    CHECK(k.cambio == CAMBIO && std::fabs(k.valor - (VALOR)) < 0.001f); \
  } while (0)
  // Con lo aprendido de los tiros: el giro que hace falta para el centro de la diana (20,5 s), en cuartos
  auto sabe = [&](float t, float s_num) {
    DatosTiro d;
    d.t = t; d.objetivo = d.taza = 36; d.molido = d.dosis = 18; d.s_num = s_num;
    return consejo(Sabor::Saltar, d, m);
  };
  VE(sabe(12.5f, 8), "Muele más fino, a 0 · 15,0", "1 número a la derecha, según tus tiros", C::Dial, 15.f);
  VE(sabe(26.5f, 8), "Muele más grueso, a 0 · 16,75", "Tres cuartos a la izquierda, según tus tiros", C::Dial, 16.75f);
  VE(sabe(24, 20), "Muele más grueso, a 0 · 16,25", "Un cuarto a la izquierda, según tus tiros", C::Dial, 16.25f);  // nunca menos
  VE(sabe(45, 4), "Muele más grueso, a 0 · 18,0", "2 números a la izquierda, según tus tiros", C::Dial, 18.f);  // ni más de 2
  VE(sabe(20, 8), "Repite tal cual", "Salió en su tiempo", C::Nada, 0.f);

  // Fuera de tiempo: el número exacto del molino
  for (Sabor x : {Sabor::Acido, Sabor::Saltar}) {
    VE(ver(x, 17, m), "Muele más fino, a 0 · 15,5", "Medio número a la derecha", C::Dial, 15.5f);
    VE(ver(x, 12.4f, m), "Muele más fino, a 0 · 15,0", "1 número a la derecha", C::Dial, 15.f);
  }
  for (Sabor x : {Sabor::Amargo, Sabor::Saltar}) {
    VE(ver(x, 23.4f, m), "Muele más grueso, a 0 · 16,25", "Un cuarto a la izquierda", C::Dial, 16.25f);
    VE(ver(x, 30, m), "Muele más grueso, a 0 · 17,0", "1 número a la izquierda", C::Dial, 17.f);
  }
  Cafe vuelta = m;
  vuelta.dial = 20.25f;
  VE(ver(Sabor::Saltar, 17, vuelta), "Muele más fino, a 0 · 19,75", "Medio número a la derecha", C::Dial, 19.75f);
  vuelta.dial = 0;  // no hay más fino: no propone lo imposible
  CHECK(ver(Sabor::Saltar, 17, vuelta).cambio == C::Nada);
  // Sabor y tiempo que no cuadran: el agua pasa por un lado
  VE(ver(Sabor::Acido, 30, m), "Reparte mejor el café", "Lento y ácido: el agua pasa por un lado", C::Nada, 0.f);
  VE(ver(Sabor::Amargo, 12, m), "Reparte mejor el café", "Rápido y amargo: el agua pasa por un lado", C::Nada, 0.f);
  // En su tiempo: receta
  VE(ver(Sabor::Acido, 20, m), "Alarga el ratio a 1:2,2", "En su tiempo, pero le falta extraer", C::Ratio, 2.2f);
  VE(ver(Sabor::Acido, 20, mk(Tueste::Claro, 2.0f, 94)), "Sube la Sage a 95 °C", "En su tiempo, pero le falta extraer", C::Temp, 95.f);
  VE(ver(Sabor::Acido, 20, mk(Tueste::Medio, 2.2f, 93)), "Sube la Sage a 94 °C", "En su tiempo, pero le falta extraer", C::Temp, 94.f);
  VE(ver(Sabor::Amargo, 20, m), "Acorta el ratio a 1:1,8", "En su tiempo, pero extrae de más", C::Ratio, 1.8f);
  VE(ver(Sabor::Amargo, 20, mk(Tueste::Oscuro, 2.0f, 91)), "Baja la Sage a 90 °C", "En su tiempo, pero extrae de más", C::Temp, 90.f);
  VE(ver(Sabor::Amargo, 20, mk(Tueste::Medio, 1.8f, 93)), "Baja la Sage a 92 °C", "En su tiempo, pero extrae de más", C::Temp, 92.f);
  // Con la Sage en su tope se cambia otra cosa
  VE(ver(Sabor::Acido, 20, mk(Tueste::Claro, 2.4f, 96)), "Alarga el ratio a 1:2,6", "En su tiempo, pero le falta extraer", C::Ratio, 2.6f);
  VE(ver(Sabor::Acido, 20, mk(Tueste::Claro, 3.0f, 96)), "Muele más fino, a 0 · 15,75", "Un cuarto a la derecha", C::Dial, 15.75f);
  VE(ver(Sabor::Amargo, 20, mk(Tueste::Oscuro, 1.8f, 86)), "Acorta el ratio a 1:1,6", "En su tiempo, pero extrae de más", C::Ratio, 1.6f);
  VE(ver(Sabor::Amargo, 20, mk(Tueste::Oscuro, 1.0f, 86)), "Muele más grueso, a 0 · 16,25", "Un cuarto a la izquierda", C::Dial, 16.25f);
  // Rico: no se toca, y si salió fuera de tiempo el tiempo bueno pasa a ser ese
  VE(ver(Sabor::Rico, 20, m), "Repite tal cual", "Rico y en su tiempo: ya es tu receta", C::Nada, 0.f);
  VE(ver(Sabor::Rico, 28, m), "Pon el objetivo en 26–31 s", "Salió lento pero rico: ese es tu tiempo", C::Diana, 26.f);
  VE(ver(Sabor::Rico, 14, m), "Pon el objetivo en 12–17 s", "Salió rápido pero rico: ese es tu tiempo", C::Diana, 12.f);
  CHECK(ver(Sabor::Rico, 60, m).cambio == C::Nada);  // fuera de lo que admite la receta
  VE(ver(Sabor::Saltar, 20, m), "Repite tal cual", "Salió en su tiempo", C::Nada, 0.f);
  // Antes que la receta, lo que se hizo distinto
  for (Sabor x : {Sabor::Acido, Sabor::Rico, Sabor::Amargo, Sabor::Saltar})
    VE(ver(x, 1, m, 356, 18, true), "Este tiro no cuenta: repítelo", "Salieron 356 g en vez de 36 g", C::Nada, 0.f);
  VE(ver(Sabor::Amargo, 22, m, 42), "Corta antes, a 36 g", "Salieron 42 g: por eso amarga", C::Nada, 0.f);
  VE(ver(Sabor::Acido, 19, m, 30), "Deja que llegue a 36 g", "Se quedó en 30 g: por eso está ácido", C::Nada, 0.f);
  VE(ver(Sabor::Saltar, 26, m, 42), "Corta antes, a 36 g", "Salieron 42 g: por eso tardó más", C::Nada, 0.f);
  VE(ver(Sabor::Saltar, 16, m, 30), "Deja que llegue a 36 g", "Se quedó en 30 g: por eso tardó menos", C::Nada, 0.f);
  CHECK(ver(Sabor::Acido, 17, m, 42).cambio == C::Dial);  // de más y aun así ácido y rápido: es la molienda
  VE(ver(Sabor::Saltar, 15, m, 0, 17.f), "Repite con 18,0 g molidos", "Entraron 17,0 g: por eso corre más", C::Nada, 0.f);
  VE(ver(Sabor::Amargo, 26, m, 0, 19.f), "Repite con 18,0 g molidos", "Entraron 19,0 g: por eso tarda más", C::Nada, 0.f);
  CHECK(ver(Sabor::Saltar, 15, m, 0, 17.6f).cambio == C::Dial);  // lo que se queda siempre en el molino
  // Café recién tostado
  VE(ver(Sabor::Acido, 20, m, 0, 18, false, 3), "Alarga el ratio a 1:2,2", "Tostado hace 3 días: mejor desde los 7", C::Ratio, 2.2f);
  CHECK_STR(ver(Sabor::Amargo, 20, m, 0, 18, false, 3).porque, "En su tiempo, pero extrae de más");
  // Ningún consejo se sale de la pantalla
  for (Sabor x : {Sabor::Acido, Sabor::Rico, Sabor::Amargo, Sabor::Saltar})
    for (float t = 1; t < 70; t += 0.5f)
      for (float dial : {0.f, 0.25f, 34.5f, 199.75f}) {
        Cafe c = m;
        c.dial = dial;
        const Consejo k = ver(x, t, c);
        auto letras = [](const std::string& z) { int n = 0; for (char q : z) n += (q & 0xC0) != 0x80; return n; };
        CHECK(!k.txt.empty() && letras(k.txt) <= 34 && letras(k.porque) <= 41);
        if (k.cambio == C::Dial) CHECK(k.valor >= DIAL_MIN && k.valor <= DIAL_MAX && k.valor != dial);
      }

  // Ritmo según diana del café
  CHECK(ritmo(17.9f, 18, 23) == Ritmo::Rapido);
  CHECK(ritmo(18.0f, 18, 23) == Ritmo::Diana);
  CHECK(ritmo(23.0f, 18, 23) == Ritmo::Diana);
  CHECK(ritmo(23.1f, 18, 23) == Ritmo::Lento);

  // Gestión de cafés
  Cafes uno;
  while (uno.size() > 1) CHECK(uno.eliminar(uno.size() - 1));
  CHECK(uno.size() == 1);
  CHECK(!uno.eliminar(0));
  CHECK(uno.size() == 1 && uno.en_uso() == 0);

  Cafes dos;
  dos.usar(2);
  CHECK(dos.en_uso() == 2);
  CHECK(dos.eliminar(2));  // borra el que está en uso
  CHECK(dos.en_uso() == 0 && dos.size() == 2);
  dos.usar(1);
  CHECK(dos.eliminar(0));  // borra uno anterior: el en uso sigue siendo el mismo café
  CHECK(dos.en_uso() == 0 && dos.size() == 1);

  Cafes seis;
  while (seis.size() < Cafes::MAX) CHECK(seis.anadir(mk(Tueste::Medio, 2.0f, 93)));
  CHECK(seis.size() == 6);
  CHECK(!seis.anadir(mk(Tueste::Medio, 2.0f, 93)));
  CHECK(seis.size() == 6);

  // sanear: cada campo fuera de rango se recorta por separado, lo demás no se toca
  {
    Cafe x = mk(Tueste::Claro, 5.0f, 120);
    x.dosis = 99; x.d_min = 60; x.dial = -3;
    sanear(x);
    CHECK(x.ratio == 3.0f && x.temp == 96 && x.dosis == 30.0f && x.d_min == 35 && x.dial == 0.0f);
    CHECK(x.tueste == Tueste::Claro && x.nombre[0] == 'X');
    Cafe y = mk(Tueste::Medio, 0.2f, 20);
    y.dosis = 1; y.d_min = 2; y.dial = 400;
    sanear(y);
    CHECK(y.ratio == 1.0f && y.temp == 86 && y.dosis == 5.0f && y.d_min == 10 && y.dial == 199.75f);
    Cafe z = mk(Tueste::Medio, 2.0f, 93);
    sanear(z);
    CHECK(z.ratio == 2.0f && z.temp == 93 && z.dosis == 18.0f && z.d_min == 18 && z.dial == 16.0f);
    Cafe w = mk(Tueste::Medio, 2.0f, 93);
    w.ratio = NAN; w.dosis = INFINITY; w.dial = NAN; w.tueste = (Tueste) 9;
    std::memset(w.nombre, 'a', sizeof w.nombre);
    sanear(w);
    CHECK(w.ratio == 2.0f && w.dosis == 18.0f && w.dial == 0.0f && w.tueste == Tueste::Medio);
    CHECK(w.nombre[sizeof w.nombre - 1] == 0);
  }

  // Formato con coma decimal
  CHECK_STR(fmt1(17.5f), "17,5");
  CHECK_STR(fmt1(-0.01f), "0,0");
  CHECK_STR(fmt0(36.6f), "37");
  CHECK_STR(fmt_dial(14.25f), "14,25");
  CHECK_STR(fmt_eureka(34.5f), "1 · 14,5");  // vuelta de la ventanita roja y número del dial
  CHECK_STR(fmt_eureka(0.f), "0 · 0,0");
  CHECK_STR(fmt_eureka(19.75f), "0 · 19,75");
  CHECK_STR(fmt_eureka(40.f), "2 · 0,0");
  CHECK_STR(ratio_txt(2.0f), "1:2");
  CHECK_STR(ratio_txt(2.2f), "1:2,2");

  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_modelo OK\n");
  return 0;
}
