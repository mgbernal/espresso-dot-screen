// Pruebas de las órdenes de la web, el JSON y el CSV.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "espresso/core/cuaderno_txt.h"
#include "espresso/core/ordenes.h"
using namespace espresso;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)
#define CHECK_STR(a, b)                                                                                 \
  do {                                                                                                  \
    std::string _a = (a), _b = (b);                                                                     \
    if (_a != _b) {                                                                                     \
      std::printf("FALLO %s:%d  \"%s\" != \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str());       \
      fallos++;                                                                                         \
    }                                                                                                   \
  } while (0)

using Campos = std::vector<std::pair<std::string, std::string>>;
static const char* const OCUPADA = "Termina el tiro y vuelve a intentarlo";

struct B {
  std::vector<Tiro> mem{(size_t) Cuaderno::MAX};
  Cuaderno q{mem.data()};
  Cafes cafes;
  Flujo f{cafes};
  B() { q.asignar_ids(cafes); }  // Guji, Brasil Cerrado, Sumatra = 1, 2, 3
  Respuesta o(Campos c) { return aplicar(Orden{std::move(c)}, cafes, f, q); }
  uint32_t tiro(uint8_t cafe, int taza = 391, int seg = 230) {
    Tiro t{};
    t.cafe_id = cafe; t.dosis = 170; t.molido = 170; t.taza = (uint16_t) taza; t.seg = (uint16_t) seg;
    t.dial = 1400; t.ratio = 22; t.d_min = 20; t.temp = 94; t.cuando = 1000; t.dias_tueste = 3;
    std::strcpy(t.nombre, "Guji");
    return q.anadir(t);
  }
};
#define MAL(r, c, e)                                  \
  do {                                                \
    const Respuesta _r = (r);                         \
    CHECK(_r.codigo == (c));                          \
    CHECK_STR(_r.error ? _r.error : "(nada)", e);     \
  } while (0)
#define BIEN(r)                                                                          \
  do {                                                                                   \
    const Respuesta _r = (r);                                                            \
    CHECK(_r.codigo == 200);                                                             \
    CHECK_STR(_r.error ? _r.error : "", "");                                             \
  } while (0)

static Campos cafe(const char* id, const char* nombre) {
  return {{"que", "cafe"}, {"cafe", id}, {"nombre", nombre}, {"tueste", "0"}, {"dia", "20000"}, {"dosis", "17.5"},
          {"ratio", "2.3"}, {"dmin", "21"}, {"temp", "95"}, {"dial", "13.5"}};
}

static void cafes() {
  B b;
  BIEN(b.o({{"que", "usar"}, {"cafe", "3"}}));
  CHECK(b.cafes.en_uso() == 2);
  MAL(b.o({{"que", "usar"}, {"cafe", "9"}}), 404, "Ese café ya no está");
  MAL(b.o({{"que", "usar"}, {"cafe", "x"}}), 400, "Dato no válido");
  MAL(b.o({{"que", "usar"}}), 400, "Dato no válido");
  MAL(b.o({{"que", "nada"}}), 400, "Dato no válido");
  MAL(b.o({}), 400, "Dato no válido");

  Respuesta r = b.o(cafe("0", "  Kenia «AA»  "));
  CHECK(r.codigo == 200 && r.id == 4 && b.cafes.size() == 4 && b.cafes.en_uso() == 2);
  const Cafe& k = b.cafes.at(3);
  CHECK_STR(k.nombre, "Kenia «AA»");
  CHECK(k.id == 4 && k.tueste == Tueste::Claro && k.dia_tueste == 20000 && k.dosis == 17.5f && k.d_min == 21 && k.temp == 95);
  CHECK(std::string(json_cafe(k, b.q, Foto{})).find("\"ratio\":2.3,") != std::string::npos);

  r = b.o(cafe("4", "Otro"));
  CHECK(r.codigo == 200 && r.id == 4 && b.cafes.size() == 4);
  CHECK_STR(b.cafes.at(3).nombre, "Otro");
  Campos c = cafe("4", "Otro");
  c[5].second = "99";  // fuera de rango: se recorta
  BIEN(b.o(c));
  CHECK(b.cafes.at(3).dosis == 30.f);
  c[5].second = "nan";
  MAL(b.o(c), 400, "Dato no válido");
  c[5].second = "17,5";
  MAL(b.o(c), 400, "Dato no válido");
  c = cafe("0", "Cambia");
  c.pop_back();  // al crear hacen falta todos
  MAL(b.o(c), 400, "Dato no válido");
  // al cambiar, solo lo que viene: lo demás puede haber cambiado en la placa mientras tanto
  b.cafes.at(3).ratio = 1.5f;
  BIEN(b.o({{"que", "cafe"}, {"cafe", "4"}, {"dosis", "16"}}));
  CHECK(b.cafes.at(3).dosis == 16.f && b.cafes.at(3).ratio == 1.5f && b.cafes.at(3).temp == 95 && b.cafes.at(3).id == 4);
  CHECK_STR(b.cafes.at(3).nombre, "Otro");
  MAL(b.o({{"que", "cafe"}, {"cafe", "4"}, {"dosis", "15"}, {"temp", "x"}}), 400, "Dato no válido");
  CHECK(b.cafes.at(3).dosis == 16.f);
  MAL(b.o(cafe("4", " \n ")), 400, "Ponle un nombre");
  MAL(b.o(cafe("77", "X")), 404, "Ese café ya no está");
  BIEN(b.o(cafe("0", "A")));
  BIEN(b.o(cafe("0", "B")));
  MAL(b.o(cafe("0", "C")), 409, "Ya tienes 6 cafés: elimina uno");
  for (const char* id : {"1", "2", "3", "4", "5"}) BIEN(b.o({{"que", "borrar_cafe"}, {"cafe", id}}));
  MAL(b.o({{"que", "borrar_cafe"}, {"cafe", "6"}}), 409, "Tiene que quedar al menos un café");
  MAL(b.o({{"que", "borrar_cafe"}, {"cafe", "1"}}), 404, "Ese café ya no está");
  CHECK(b.cafes.size() == 1);
}

static void receta() {
  B b;
  const uint32_t a = b.tiro(1);
  BIEN(b.o({{"que", "receta"}, {"tiro", std::to_string(a)}}));
  const Cafe& g = b.cafes.at(0);
  CHECK(g.dosis == 17.f && std::fabs(g.ratio - 2.3f) < 0.001f && g.dial == 14.f && g.temp == 94 && g.d_min == 20);
  const uint32_t l = b.tiro(1, 391, 280);
  BIEN(b.o({{"que", "receta"}, {"tiro", std::to_string(l)}}));
  CHECK(g.d_min == 26);
  MAL(b.o({{"que", "receta"}, {"tiro", "99"}}), 404, "Ese tiro ya no está");
  b.o({{"que", "borrar_cafe"}, {"cafe", "1"}});
  MAL(b.o({{"que", "receta"}, {"tiro", std::to_string(a)}}), 404, "Ese café ya no está");
}

static void cata() {
  B b;
  Campos c = {{"que", "cata"}, {"cafe", "1"}, {"sabores", "19"}, {"acidez", "4"}, {"dulzor", "0"}, {"cuerpo", "2"}, {"nota", "Jazmín"}};
  BIEN(b.o(c));
  CHECK(b.q.cata(1).sabores == 19 && b.q.cata(1).acidez == 4 && !std::strcmp(b.q.cata(1).nota, "Jazmín"));
  BIEN(b.o({{"que", "cata"}, {"cafe", "1"}, {"cuerpo", "5"}}));
  CHECK(b.q.cata(1).cuerpo == 5 && b.q.cata(1).sabores == 19 && !std::strcmp(b.q.cata(1).nota, "Jazmín"));
  c[2].second = "31";
  MAL(b.o(c), 400, "Como mucho, 4 sabores");
  CHECK(b.q.cata(1).sabores == 19);
  c[1].second = "9";
  MAL(b.o(c), 404, "Ese café ya no está");
  // Su mejor momento
  BIEN(b.o({{"que", "cata"}, {"cafe", "1"}, {"desde", "4"}, {"hasta", "40"}}));
  CHECK(b.q.cata(1).desde == 4 && b.q.cata(1).hasta == 40 && b.q.cata(1).cuerpo == 5);
  CHECK(json_cafe(b.cafes.at(0), b.q, Foto{}).find("\"desde\":4,\"hasta\":40},\"punto\":[4,40]") != std::string::npos);
  MAL(b.o({{"que", "cata"}, {"cafe", "1"}, {"desde", "10"}, {"hasta", "5"}}), 400, "Dato no válido");
  MAL(b.o({{"que", "cata"}, {"cafe", "1"}, {"desde", "4"}}), 400, "Dato no válido");
  CHECK(b.q.cata(1).desde == 4 && b.q.cata(1).hasta == 40);
  BIEN(b.o({{"que", "cata"}, {"cafe", "1"}, {"desde", "4"}, {"hasta", "0"}}));  // vuelve al de su tueste
  CHECK(b.q.cata(1).desde == 0 && b.q.cata(1).hasta == 0);
  CHECK(json_cafe(b.cafes.at(0), b.q, Foto{}).find("\"punto\":[") != std::string::npos);
}

static void tiros() {
  B b;
  const std::string v = std::to_string(b.tiro(1)), u = std::to_string(b.tiro(1));
  BIEN(b.o({{"que", "tiro"}, {"tiro", u}, {"sabor", "2"}, {"fav", "1"}, {"nota", std::string(79, 'a') + "é"}}));
  const Tiro& t = *b.q.tiro(2);
  CHECK(t.sabor == SaborTiro::Rico && (t.marcas & FAVORITO) && std::strlen(t.nota) == 79 && t.dial == 1400);
  // el último corrige también la receta; los anteriores, no
  const float ratio = b.cafes.at(0).ratio;
  BIEN(b.o({{"que", "tiro"}, {"tiro", u}, {"dial", "12.5"}}));
  CHECK(t.dial == 1250 && b.cafes.at(0).dial == 12.5f && b.cafes.at(0).ratio == ratio);
  BIEN(b.o({{"que", "tiro"}, {"tiro", u}, {"temp", "91"}}));
  CHECK(t.temp == 91 && b.cafes.at(0).temp == 91 && b.cafes.at(0).dial == 12.5f);
  BIEN(b.o({{"que", "tiro"}, {"tiro", v}, {"dial", "20"}, {"temp", "96"}}));
  CHECK(b.q.tiro(1)->dial == 2000 && b.cafes.at(0).dial == 12.5f && b.cafes.at(0).temp == 91);
  MAL(b.o({{"que", "tiro"}, {"tiro", u}, {"sabor", "4"}}), 400, "Dato no válido");
  MAL(b.o({{"que", "tiro"}, {"tiro", u}, {"nota", "no"}, {"temp", "200"}}), 400, "Dato no válido");
  CHECK(std::strlen(t.nota) == 79);
  MAL(b.o({{"que", "tiro"}, {"tiro", "99"}, {"sabor", "1"}}), 404, "Ese tiro ya no está");
  BIEN(b.o({{"que", "borrar_tiro"}, {"tiro", v}}));
  MAL(b.o({{"que", "borrar_tiro"}, {"tiro", v}}), 404, "Ese tiro ya no está");
  for (int i = 0; i < 99; i++) BIEN(b.o({{"que", "tiro"}, {"tiro", std::to_string(b.tiro(2))}, {"fav", "1"}}));
  MAL(b.o({{"que", "tiro"}, {"tiro", std::to_string(b.tiro(2))}, {"fav", "1"}}), 409, "Ya tienes 100 favoritos");
  // café eliminado: el tiro se puede corregir igual
  b.o({{"que", "borrar_cafe"}, {"cafe", "1"}});
  BIEN(b.o({{"que", "tiro"}, {"tiro", u}, {"dial", "9.25"}}));
  CHECK(t.dial == 925 && json_tiro(t).find("\"dial\":9.25,") != std::string::npos);
  CHECK(csv_tiro(t, "", Cata{}).find(";9,25;") != std::string::npos);
  BIEN(b.o({{"que", "tiro"}, {"tiro", u}, {"dial", "9"}}));
  CHECK(t.dial == 900);
}

static void ocupada() {
  B b;
  const std::string v = std::to_string(b.tiro(1)), u = std::to_string(b.tiro(1));
  const float dial = b.cafes.at(0).dial;
  const int uso = b.cafes.en_uso();
  b.f.peso(0, 1000);  // báscula conectada
  b.f.empezar();
  MAL(b.o({{"que", "usar"}, {"cafe", "3"}}), 409, OCUPADA);
  MAL(b.o(cafe("0", "X")), 409, OCUPADA);
  MAL(b.o(cafe("1", "X")), 409, OCUPADA);
  MAL(b.o({{"que", "borrar_cafe"}, {"cafe", "3"}}), 409, OCUPADA);
  MAL(b.o({{"que", "receta"}, {"tiro", u}}), 409, OCUPADA);
  MAL(b.o({{"que", "tiro"}, {"tiro", u}, {"dial", "12"}, {"sabor", "1"}}), 409, OCUPADA);
  CHECK(b.q.tiro(2)->dial == 1400 && b.q.tiro(2)->sabor == SaborTiro::SinMarcar);
  CHECK(b.cafes.at(0).dial == dial && b.cafes.en_uso() == uso && b.cafes.size() == 3);
  BIEN(b.o({{"que", "tiro"}, {"tiro", u}, {"nota", "bien"}, {"sabor", "2"}}));
  BIEN(b.o({{"que", "tiro"}, {"tiro", u}, {"dial", "14.0"}}));  // el mismo valor: no cambia la receta
  BIEN(b.o({{"que", "tiro"}, {"tiro", v}, {"dial", "12"}}));
  BIEN(b.o({{"que", "cata"}, {"cafe", "1"}, {"sabores", "1"}, {"acidez", "1"}, {"dulzor", "1"}, {"cuerpo", "1"}, {"nota", ""}}));
  BIEN(b.o({{"que", "borrar_tiro"}, {"tiro", v}}));
  CHECK(b.f.paso() == Paso::Grano);
}

// La vuelta del dial: los tiros viejos no la traen, y el molino se queda donde dice el último tiro
static void vuelta() {
  B b;
  const uint32_t n = b.tiro(1);
  Tiro t = *b.q.tiro(n);
  b.cafes.at(0).dial = 34.5f;
  t.num = n; t.marcas |= SIN_VUELTA; t.dial = 1400;
  b.q.cargar_tiro(0, t);
  BIEN(b.o({{"que", "receta"}, {"tiro", std::to_string(n)}}));
  CHECK(b.cafes.at(0).dial == 34.f);  // conserva la vuelta que tenía el café
  BIEN(b.o({{"que", "tiro"}, {"tiro", std::to_string(n)}, {"dial", "33.75"}}));
  CHECK(b.q.tiro(n)->dial == 3375 && !(b.q.tiro(n)->marcas & SIN_VUELTA) && b.cafes.at(0).dial == 33.75f);
  CHECK(b.f.ult_dial() == 33.75f);
  t = *b.q.tiro(n);
  t.marcas |= SIN_VUELTA;
  b.q.cargar_tiro(0, t);
  BIEN(b.o({{"que", "tiro"}, {"tiro", std::to_string(n)}, {"nota", "x"}}));
  CHECK(b.q.tiro(n)->marcas & SIN_VUELTA);
  BIEN(b.o({{"que", "tiro"}, {"tiro", std::to_string(n)}, {"dial", "33.75"}}));
  CHECK(!(b.q.tiro(n)->marcas & SIN_VUELTA));  // el mismo valor, pero confirmado
  const uint32_t otro = b.tiro(2);
  BIEN(b.o({{"que", "tiro"}, {"tiro", std::to_string(n)}, {"dial", "30"}}));
  CHECK(b.f.ult_dial() == 33.75f);  // ya no es el último tiro
  CHECK(b.q.ultimo(0)->num == otro);
  MAL(b.o({{"que", "tiro"}, {"tiro", std::to_string(n)}, {"dial", "200"}}), 400, "Dato no válido");
}

// Con el resultado en pantalla, corregir el tiro desde el móvil corrige también el consejo
static void corrige_en_resultado() {
  B b;
  uint32_t ms = 1000;
  float real = 0, tara = 0;
  const auto va = [&](float hasta, float s) {  // en rampa hasta ese peso
    const int n = (int) (s * 10 + 0.5f);
    const float desde = real;
    for (int i = 1; i <= n; i++) {
      real = desde + (hasta - desde) * i / n;
      b.f.peso(real - tara, ms);
      b.f.tick(ms);
      while (b.f.sacar_tara()) tara = real;
      ms += 100;
    }
  };
  const auto queda = [&](float w, float s) { real = w; va(w, s); };
  Cafe& c = b.cafes.at(0);
  c.dial = 14.5f; c.dosis = 17; c.ratio = 2; c.d_min = 20; c.temp = 93;
  queda(0, 1); b.f.empezar(); queda(0, 1); queda(84, 1.5f); va(101, 5); queda(101, 1.5f); b.f.mano();
  queda(0, 1); queda(101, 2); queda(0, 1); queda(150, 2);
  va(184, 15); queda(184, 5);  // rápido
  CHECK(b.f.paso() == Paso::Resultado);
  Tiro t;
  CHECK(b.f.sacar_tiro(t));
  t.cuando = 1000;
  const std::string n = std::to_string(b.q.anadir(t));
  b.f.sabor(Sabor::Saltar);
  CHECK_STR(b.f.vista().consejo_txt, "Muele más fino, a 0 · 14,0");
  BIEN(b.o({{"que", "tiro"}, {"tiro", n}, {"dial", "15"}}));
  CHECK_STR(b.f.vista().consejo_txt, "Muele más fino, a 0 · 14,5");
  b.f.sabor(Sabor::Acido);
  // un tiro anterior no toca el consejo de este
  const std::string otro = std::to_string(b.tiro(1));
  BIEN(b.o({{"que", "tiro"}, {"tiro", otro}, {"dial", "10"}}));
  CHECK_STR(b.f.vista().consejo_txt, "Muele más fino, a 0 · 14,5");
  c.dial = 15;
  b.f.aplicar_consejo();
  CHECK(c.dial == 14.5f);
  // y la temperatura
  queda(0, 1); b.f.empezar(); queda(0, 1); queda(84, 1.5f); va(101, 5); queda(101, 1.5f); b.f.mano();
  queda(0, 1); queda(101, 2); queda(0, 1); queda(150, 2);
  va(184, 22); queda(184, 5);
  CHECK(b.f.paso() == Paso::Resultado && b.f.sacar_tiro(t));
  const std::string m = std::to_string(b.q.anadir(t));
  c.tueste = Tueste::Claro;
  b.f.sabor(Sabor::Acido);
  BIEN(b.o({{"que", "tiro"}, {"tiro", m}, {"temp", "91"}}));
  CHECK(b.f.vista().consejo_txt.find("92 °C") != std::string::npos);
}

static void textos() {
  Tiro t{};
  t.num = 7; t.cafe_id = 2; t.dosis = 170; t.molido = 171; t.taza = 374; t.seg = 235; t.dial = 1450;
  t.ratio = 22; t.d_min = 20; t.temp = 94; t.dias_tueste = -1; t.marcas = FAVORITO | RARO; t.sabor = SaborTiro::Rico;
  std::strcpy(t.nombre, "Guji");
  std::strcpy(t.nota, "Él dijo \"<b>\"\\");
  CHECK_STR(json_tiro(t),
            "{\"num\":7,\"cuando\":null,\"dias\":null,\"dosis\":17.0,\"molido\":17.1,\"taza\":37.4,\"seg\":23.5,\"dial\":14.5,"
            "\"ratio\":2.2,\"dmin\":20,\"temp\":94,\"cafe\":2,\"sabor\":2,\"fav\":true,\"prueba\":false,\"raro\":true,"
            "\"nombre\":\"Guji\",\"nota\":\"Él dijo \\\"<b>\\\"\\\\\"}");
  t.cuando = 1700000000;
  t.dias_tueste = 0;
  CHECK(json_tiro(t).find("\"cuando\":1700000000,\"dias\":0,") != std::string::npos);

  Foto f;
  f.cafes[0].id = 5;
  f.n = 1;
  CHECK_STR(json_cabecera(f), "{\"hoy\":null,\"puede\":false,\"en_uso\":5,\"max\":6,\"cafes\":[");

  B b;
  CHECK(json_cafe(b.cafes.at(0), b.q, Foto{}).find("\"n\":0,\"ultimo\":null,\"mejor\":null}") != std::string::npos);
  const uint32_t n = b.tiro(1);
  b.o({{"que", "tiro"}, {"tiro", std::to_string(n)}, {"sabor", "2"}});
  CHECK(json_cafe(b.cafes.at(0), b.q, Foto{}).find("\"n\":1,\"ultimo\":1,\"mejor\":{\"num\":1,") != std::string::npos);

  Cata c{};
  c.sabores = 0b1000001;
  c.acidez = 4;
  std::strcpy(c.nota, "+rico; mucho");
  std::strcpy(t.nombre, "=HOY()");
  const std::string cab = csv_cabecera();
  CHECK(cab.compare(0, 3, "\xEF\xBB\xBF") == 0 && cab.substr(cab.size() - 2) == "\r\n");
  CHECK_STR(csv_tiro(t, "2026-12-12 08:30", c),
            "7;2026-12-12 08:30;\"'=HOY()\";0;17,0;17,1;37,4;2,2;2,2;23,5;20 a 25;94;0;14,5;Rico;sí;;sí;"
            "\"Él dijo \"\"<b>\"\"\\\";\"Floral, Chocolate\";4;;;\"'+rico; mucho\"\r\n");
  t.dias_tueste = -1;
  t.sabor = SaborTiro::SinMarcar;
  CHECK(csv_tiro(t, "", c).compare(0, 15, "7;;\"'=HOY()\";;1") == 0);
  auto cuenta = [](const std::string& s) { int k = 0; for (char x : s) k += x == ';'; return k; };
  CHECK(cuenta(cab) == 23 && cuenta(csv_tiro(t, "", c)) == 24);  // uno va dentro de la nota
  t.dial = 3450;
  CHECK(csv_tiro(t, "", c).find(";94;1;14,5;") != std::string::npos && json_tiro(t).find("\"dial\":34.5,") != std::string::npos);
  t.marcas |= SIN_VUELTA;
  t.dial = 1450;
  CHECK(csv_tiro(t, "", c).find(";94;;14,5;") != std::string::npos && json_tiro(t).find("\"sv\":true") != std::string::npos);
}

int main() {
  cafes(); receta(); cata(); tiros(); ocupada(); vuelta(); corrige_en_resultado(); textos();
  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_ordenes OK\n");
  return 0;
}
