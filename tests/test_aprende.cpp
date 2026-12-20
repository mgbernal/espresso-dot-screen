// Pruebas de lo que se aprende de los tiros: mejor momento, tiros anteriores con el mismo dial y previsión con los días.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "espresso/core/aprende.h"
#include "espresso/core/cuaderno_txt.h"
using namespace espresso;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)
#define CHECK_STR(a, b)                                                                     \
  do {                                                                                      \
    std::string _a = (a), _b = (b);                                                         \
    if (_a != _b) {                                                                         \
      std::printf("FALLO %s:%d  \"%s\" != \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); \
      fallos++;                                                                             \
    }                                                                                       \
  } while (0)

struct Q {
  std::vector<Tiro> mem{(size_t) Cuaderno::MAX};
  Cuaderno c{mem.data()};
  Cuaderno* operator->() { return &c; }
};

constexpr int32_t HOY = 20000;          // día absoluto
constexpr uint32_t DIA = 86400;

// Un tiro del café 1 con dial `dial`, `seg` segundos, `dia` días antes de HOY (a las 9:00 UTC)
static Tiro mk(float seg, int dia = 1, float dial = 14.5f, SaborTiro s = SaborTiro::SinMarcar) {
  Tiro t{};
  t.cafe_id = 1; t.dosis = 180; t.molido = 180; t.taza = 360; t.seg = (uint16_t) (seg * 10 + 0.5f);
  t.dial = (uint16_t) std::lround(dial * 100.f); t.ratio = 20; t.d_min = 20; t.temp = 93; t.sabor = s;
  t.cuando = (uint32_t) (HOY - dia) * DIA + 9 * 3600; t.dias_tueste = 12;
  std::strcpy(t.nombre, "Guji");
  return t;
}

static Cafe cafe() {
  Cafe c{};
  std::strcpy(c.nombre, "Guji");
  c.tueste = Tueste::Medio; c.dia_tueste = HOY - 12; c.dosis = 18; c.ratio = 2.0f; c.d_min = 20; c.temp = 93;
  c.dial = 14.5f; c.id = 1;
  return c;
}

static void momentos() {
  CHECK(punto_tueste(Tueste::Claro) == (Punto{10, 35}));
  CHECK(punto_tueste(Tueste::Medio) == (Punto{7, 28}));
  CHECK(punto_tueste(Tueste::Oscuro) == (Punto{5, 21}));
  Cafe c = cafe();
  Cata k{};
  CHECK(punto(c, k) == (Punto{7, 28}));
  k.desde = 4; k.hasta = 50;
  CHECK(punto(c, k) == (Punto{4, 50}));
  const Punto p{7, 28};
  CHECK(momento(-1, p) == Momento::SinFecha && momento(6, p) == Momento::Reposando && momento(7, p) == Momento::EnSuPunto);
  CHECK(momento(28, p) == Momento::EnSuPunto && momento(29, p) == Momento::Pasandose);
  CHECK_STR(momento_txt(-1, p), "");
  CHECK_STR(momento_txt(6, p), "Reposando: en su punto en 1 día");
  CHECK_STR(momento_txt(0, p), "Reposando: en su punto en 7 días");
  CHECK_STR(momento_txt(7, p), "En su punto: tostado hace 7 días");
  CHECK_STR(momento_txt(0, {0, 10}), "En su punto: tostado hoy");
  CHECK_STR(momento_txt(40, p), "Pasándose: tostado hace 40 días");

  // La cata guarda su mejor momento solo si tiene sentido
  Q q;
  Cata m{};
  m.desde = 10; m.hasta = 5;
  CHECK(q->poner_cata(1, m) && q->cata(1).hasta == 0 && q->cata(1).desde == 0);
  m.desde = 0; m.hasta = 200;
  CHECK(q->poner_cata(1, m) && q->cata(1).hasta == 0);
  m.desde = 0; m.hasta = 14;
  CHECK(q->poner_cata(1, m) && q->cata(1).desde == 0 && q->cata(1).hasta == 14);
  // Ocupa el relleno que ya había: las catas guardadas no cambian de tamaño (almacen.cpp)
  struct CataG { uint32_t version; Cata c; };
  CHECK(sizeof(CataG) == 92);
}

static void tiros_anteriores() {
  const Cafe c = cafe();  // diana 20–25 s
  {  // un tiro suelto: los anteriores con este dial salieron en su tiempo
    Q q;
    q->anadir(mk(22)); q->anadir(mk(23)); q->anadir(mk(21));
    const uint32_t n = q->anadir(mk(16));
    const Previos p = previos(q.c, *q->tiro(n));
    CHECK(p.n == 3 && p.en_diana == 3 && p.rapidos == 0);
    DatosTiro d = datos(*q->tiro(n));
    con_previos(d, p, *q->tiro(n));
    const Consejo k = consejo(Sabor::Saltar, d, c);
    CHECK_STR(k.txt, "Repite tal cual");
    CHECK_STR(k.porque, "Con este dial, 3 de los 3 tiros anteriores salieron en su tiempo");
    CHECK(k.cambio == Consejo::Cambio::Nada);
  }
  {  // varios rápidos seguidos: cuenta con la media de todos
    Q q;
    q->anadir(mk(15)); q->anadir(mk(17));
    const uint32_t n = q->anadir(mk(16));
    const Previos p = previos(q.c, *q->tiro(n));
    CHECK(p.n == 2 && p.rapidos == 2 && std::fabs(p.t_rapidos - 16) < 0.01f);
    DatosTiro d = datos(*q->tiro(n));
    con_previos(d, p, *q->tiro(n));
    d.s_num = 6;  // 6 s por número: de 16 a 22,5 s hacen falta 1,08 números → 1
    const Consejo k = consejo(Sabor::Saltar, d, c);
    CHECK(k.cambio == Consejo::Cambio::Dial && std::fabs(k.valor - 13.5f) < 0.01f);
    CHECK_STR(k.porque, "1 número a la derecha, según tus 3 últimos tiros");
  }
  {  // otro dial, otro molido, raros y calibración no cuentan
    Q q;
    q->anadir(mk(22, 1, 15.f));
    Tiro t = mk(22); t.molido = 190; q->anadir(t);
    t = mk(22); t.marcas = RARO; q->anadir(t);
    t = mk(22); t.marcas = PRUEBA; q->anadir(t);
    t = mk(22); t.cafe_id = 2; q->anadir(t);
    const uint32_t n = q->anadir(mk(16));
    CHECK(previos(q.c, *q->tiro(n)).n == 0);
    DatosTiro d = datos(*q->tiro(n));
    con_previos(d, previos(q.c, *q->tiro(n)), *q->tiro(n));
    CHECK(consejo(Sabor::Saltar, d, c).cambio == Consejo::Cambio::Dial);  // como antes: muele más fino
  }
  {  // uno solo de antes no basta para llamarlo suelto
    Q q;
    q->anadir(mk(22));
    const uint32_t n = q->anadir(mk(16));
    DatosTiro d = datos(*q->tiro(n));
    con_previos(d, previos(q.c, *q->tiro(n)), *q->tiro(n));
    CHECK(consejo(Sabor::Saltar, d, c).cambio == Consejo::Cambio::Dial);
  }
}

static void con_los_dias() {
  Cafe c = cafe();
  {  // cada día 1 s más rápido: hoy saldría en 19 s, fuera de 20–25
    Q q;
    q->anadir(mk(23, 4)); q->anadir(mk(22, 3)); q->anadir(mk(21, 2)); q->anadir(mk(20, 1));
    const float t = t_hoy(q.c, 1, 14.5f, HOY);
    CHECK(std::fabs(t - 19.f) < 0.1f);
    const Pista p = pista(q.c, c, HOY);
    CHECK(p.cafe_id == 1 && p.hoy.cambio == Consejo::Cambio::Dial && p.hoy.valor < 14.5f);
    CHECK(p.hoy.txt.rfind("Hoy muele más fino, a ", 0) == 0);
    CHECK(p.hoy.porque.rfind("Con los días corre más: hoy saldría en unos 19 s. ", 0) == 0);
    CHECK(t_hoy(q.c, 1, 14.25f, HOY) == 0);  // con otro dial no hay tiros
    CHECK(t_hoy(q.c, 2, 14.5f, HOY) == 0 && t_hoy(q.c, 1, 14.5f, -1) == 0);
    q->anadir(mk(22, 0));  // ya hay un tiro de hoy: manda su consejo
    CHECK(t_hoy(q.c, 1, 14.5f, HOY) == 0);
  }
  {  // estable: nada que decir
    Q q;
    q->anadir(mk(22, 4)); q->anadir(mk(22.5f, 3)); q->anadir(mk(22, 2)); q->anadir(mk(22.3f, 1));
    CHECK(t_hoy(q.c, 1, 14.5f, HOY) == 0);
    CHECK(pista(q.c, c, HOY).hoy.cambio == Consejo::Cambio::Nada);
  }
  {  // todos del mismo día, o solo dos, o de hace más de una semana: no se puede prever
    Q q;
    q->anadir(mk(23, 1)); q->anadir(mk(21, 1)); q->anadir(mk(19, 1));
    CHECK(t_hoy(q.c, 1, 14.5f, HOY) == 0);
    Q r;
    r->anadir(mk(23, 3)); r->anadir(mk(20, 1));
    CHECK(t_hoy(r.c, 1, 14.5f, HOY) == 0);
    Q s;
    s->anadir(mk(23, 12)); s->anadir(mk(22, 10)); s->anadir(mk(21, 9));
    CHECK(t_hoy(s.c, 1, 14.5f, HOY) == 0);
  }
  {  // cada vez más lento: muele más grueso
    Q q;
    q->anadir(mk(23, 3)); q->anadir(mk(25, 2)); q->anadir(mk(27, 1));
    const Pista p = pista(q.c, c, HOY);
    CHECK(p.hoy.cambio == Consejo::Cambio::Dial && p.hoy.valor > 14.5f);
    CHECK(p.hoy.txt.rfind("Hoy muele más grueso, a ", 0) == 0);
  }
  // La previsión nunca mueve más de un número
  const Consejo k = prevision(5, 1, c);
  CHECK(k.cambio == Consejo::Cambio::Dial && std::fabs(k.valor - 13.5f) < 0.01f);
  CHECK(prevision(22, 3, c).cambio == Consejo::Cambio::Nada && prevision(0, 3, c).txt.empty());
}

static void ultimo_tiro() {
  Cafe c = cafe();
  Q q;
  CHECK(consejo_ultimo(q.c, c).txt.empty());  // sin tiros
  q->anadir(mk(16, 1, 14.5f, SaborTiro::Acido));
  Consejo k = consejo_ultimo(q.c, c);
  CHECK(k.cambio == Consejo::Cambio::Dial && k.txt.rfind("Muele más fino", 0) == 0);
  c.dial = k.valor;  // ya se le hizo caso
  CHECK(consejo_ultimo(q.c, c).txt.empty());
  c = cafe();
  Tiro t = mk(16); t.marcas = PRUEBA;
  q->anadir(t);
  CHECK(consejo_ultimo(q.c, c).txt.empty());  // de calibración: lo lleva la calibración
  q->anadir(mk(22, 1, 14.5f, SaborTiro::Rico));
  CHECK_STR(consejo_ultimo(q.c, c).txt, "Repite tal cual");
  // Recién tostado y ácido: con su propio mejor momento
  Q r;
  t = mk(22, 1, 14.5f, SaborTiro::Acido); t.dias_tueste = 5;
  r->anadir(t);
  CHECK_STR(consejo_ultimo(r.c, c).porque, "Tostado hace 5 días: mejor desde los 7");
  Cata m{}; m.desde = 3; m.hasta = 30;
  r->poner_cata(1, m);
  CHECK_STR(consejo_ultimo(r.c, c).porque, "En su tiempo, pero le falta extraer");
}

static void en_la_web() {
  Cafe c = cafe();
  Q q;
  q->anadir(mk(16, 1, 14.5f, SaborTiro::Acido));
  Foto f;
  CHECK(json_cafe(c, q.c, f).find("\"consejo\":null,\"hoy\":null") != std::string::npos);  // aún sin calcular
  f.aprendido[2] = aprendido(q.c, c, HOY);
  const std::string j = json_cafe(c, q.c, f);
  CHECK(j.find("\"punto\":[7,28],\"consejo\":{\"txt\":\"Muele más fino, a ") != std::string::npos);
  CHECK(j.find("\"cambia\":true},\"hoy\":null") != std::string::npos);
}

int main() {
  en_la_web();
  momentos();
  tiros_anteriores();
  con_los_dias();
  ultimo_tiro();
  if (fallos) {
    std::printf("%d fallos\n", fallos);
    return 1;
  }
  std::printf("test_aprende OK\n");
  return 0;
}
