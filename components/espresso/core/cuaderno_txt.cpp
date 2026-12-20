#include "cuaderno_txt.h"

#include <cmath>
#include <cstring>
#include <utility>

namespace espresso {

// Todo esto lo llama la tarea web, que tiene 4,5 KB de pila en total (tests/test_pila.cpp): se añade a un solo texto, sin
// snprintf (1,3 KB de pila) y sin encadenar «+», que reserva sitio para cada texto intermedio.
namespace {
class Txt {
 public:
  explicit Txt(size_t sitio) { r_.reserve(sitio); }
  Txt& operator<<(const char* s) { r_ += s; return *this; }
  Txt& operator<<(const std::string& s) { r_ += s; return *this; }
  Txt& operator<<(char c) { r_ += c; return *this; }

  Txt& ent(long v) {
    if (v < 0) r_ += '-';
    return cifras(v < 0 ? 0ul - (unsigned long) v : (unsigned long) v, 1);
  }
  // Décimas como texto
  Txt& dec(unsigned v, char coma = '.') {
    cifras(v / 10u, 1) << coma;
    return cifras(v % 10u, 1);
  }
  // El dial, en centésimas: «14.5» o «14.25»
  Txt& cent(unsigned v, char coma = '.') {
    if (v % 10u == 0) return dec(v / 10u, coma);
    cifras(v / 100u, 1) << coma;
    return cifras(v % 100u, 2);
  }
  Txt& decf(float v) { return dec((unsigned) std::lround(v < 0 ? 0.f : v * 10.f)); }
  Txt& si_no(bool b) { return *this << (b ? "true" : "false"); }
  Txt& nulo_o(bool hay, long v) { return hay ? ent(v) : *this << "null"; }

  // Texto de JSON, con sus comillas
  Txt& json(const char* s) {
    r_ += '"';
    for (; *s; s++) {
      if (*s == '"' || *s == '\\') r_ += '\\';
      r_ += (uint8_t) *s < 0x20 ? ' ' : *s;
    }
    r_ += '"';
    return *this;
  }
  // Campo de texto del CSV: entre comillas y sin que Excel lo tome por una fórmula
  Txt& csv(const char* s) {
    if (!*s) return *this;
    r_ += '"';
    if (std::strchr("=+-@", *s)) r_ += '\'';
    for (; *s; s++) {
      if (*s == '"') r_ += '"';
      r_ += *s;
    }
    r_ += '"';
    return *this;
  }
  std::string fin() { return std::move(r_); }

 private:
  Txt& cifras(unsigned long v, int minimo) {
    char b[20];
    int n = 0;
    do {
      b[n++] = (char) ('0' + v % 10);
      v /= 10;
    } while (v || n < minimo);
    while (n) r_ += b[--n];
    return *this;
  }
  std::string r_;
};

void pon_tiro(Txt& r, const Tiro& t) {
  r << "{\"num\":"; r.ent((long) t.num);
  r << ",\"cuando\":"; r.nulo_o(t.cuando != 0, (long) t.cuando);
  r << ",\"dias\":"; r.nulo_o(t.dias_tueste >= 0, t.dias_tueste);
  r << ",\"dosis\":"; r.dec(t.dosis);
  r << ",\"molido\":"; r.dec(t.molido);
  r << ",\"taza\":"; r.dec(t.taza);
  r << ",\"seg\":"; r.dec(t.seg);
  r << ",\"dial\":"; r.cent(t.dial);
  r << ",\"ratio\":"; r.dec(t.ratio);
  r << ",\"dmin\":"; r.ent(t.d_min);
  r << ",\"temp\":"; r.ent(t.temp);
  r << ",\"cafe\":"; r.ent(t.cafe_id);
  r << ",\"sabor\":"; r.ent((long) t.sabor);
  r << ",\"fav\":"; r.si_no(t.marcas & FAVORITO);
  r << ",\"prueba\":"; r.si_no(t.marcas & PRUEBA);
  r << ",\"raro\":"; r.si_no(t.marcas & RARO);
  if (t.marcas & SIN_VUELTA) r << ",\"sv\":true";
  r << ",\"nombre\":"; r.json(t.nombre);
  r << ",\"nota\":"; r.json(t.nota);
  r << '}';
}

void pon_consejo(Txt& r, const Consejo* k) {
  if (!k || k->txt.empty()) {
    r << "null";
    return;
  }
  r << "{\"txt\":"; r.json(k->txt.c_str());
  r << ",\"porque\":"; r.json(k->porque.c_str());
  r << ",\"cambia\":"; r.si_no(k->cambio != Consejo::Cambio::Nada);
  r << '}';
}
}  // namespace

std::string json_cabecera(const Foto& f) {
  Txt r(96);
  r << "{\"hoy\":"; r.nulo_o(f.hoy >= 0, f.hoy);
  r << ",\"puede\":"; r.si_no(f.puede);
  r << ",\"en_uso\":"; r.ent(f.cafes[f.en_uso].id);
  r << ",\"max\":"; r.ent(Cafes::MAX);
  r << ",\"cafes\":[";
  return r.fin();
}

std::string json_tiro(const Tiro& t) {
  Txt r(320);
  pon_tiro(r, t);
  return r.fin();
}

Aprendido aprendido(const Cuaderno& q, const Cafe& c, int32_t hoy) {
  Aprendido a;
  a.id = c.id;
  a.consejo = consejo_ultimo(q, c);
  a.hoy = pista(q, c, hoy).hoy;
  return a;
}

std::string json_cafe(const Cafe& c, const Cuaderno& q, const Foto& f) {
  Txt r(900);
  r << "{\"id\":"; r.ent(c.id);
  r << ",\"nombre\":"; r.json(c.nombre);
  r << ",\"tueste\":"; r.ent((long) c.tueste);
  r << ",\"dia\":"; r.nulo_o(c.dia_tueste >= 0, c.dia_tueste);
  r << ",\"dosis\":"; r.decf(c.dosis);
  r << ",\"ratio\":"; r.decf(c.ratio);
  r << ",\"dmin\":"; r.ent(c.d_min);
  r << ",\"temp\":"; r.ent(c.temp);
  r << ",\"dial\":"; r.cent((unsigned) std::lround(c.dial * 100.f));
  const Cata k = q.cata(c.id);
  r << ",\"cata\":{\"sabores\":"; r.ent(k.sabores);
  r << ",\"acidez\":"; r.ent(k.acidez);
  r << ",\"dulzor\":"; r.ent(k.dulzor);
  r << ",\"cuerpo\":"; r.ent(k.cuerpo);
  r << ",\"nota\":"; r.json(k.nota);
  r << ",\"desde\":"; r.ent(k.desde);
  r << ",\"hasta\":"; r.ent(k.hasta);
  const Punto p = punto(c, k);
  r << "},\"punto\":["; r.ent(p.desde);
  r << ','; r.ent(p.hasta);
  const Aprendido* a = nullptr;
  for (const Aprendido& x : f.aprendido)
    if (c.id && x.id == c.id) a = &x;
  r << "],\"consejo\":"; pon_consejo(r, a ? &a->consejo : nullptr);
  r << ",\"hoy\":"; pon_consejo(r, a ? &a->hoy : nullptr);
  const Tiro *u = q.ultimo(c.id), *m = q.mejor(c.id);
  r << ",\"n\":"; r.ent(q.cuenta(c.id));
  r << ",\"ultimo\":"; r.nulo_o(u != nullptr, u ? (long) u->num : 0);
  r << ",\"mejor\":";
  if (m) pon_tiro(r, *m);
  else r << "null";
  r << '}';
  return r.fin();
}

std::string csv_cabecera() {
  return "\xEF\xBB\xBF"
         "Tiro;Fecha;Café;Días desde el tueste;Dosis (g);Molido (g);Taza (g);Ratio real;Ratio de la receta;Segundos;"
         "Objetivo (s);Temperatura (°C);Molino: vuelta;Molino: número;Sabor;Favorito;Prueba;Raro;Nota;"
         "Cata: sabores;Cata: acidez;Cata: dulzor;Cata: cuerpo;Cata: nota\r\n";
}

std::string csv_tiro(const Tiro& t, const char* fecha, const Cata& cata) {
  static const char* const SAB[] = {"", "Ácido", "Rico", "Amargo"};
  Txt r(400);
  r.ent((long) t.num) << ';' << fecha << ';';
  r.csv(t.nombre) << ';';
  if (t.dias_tueste >= 0) r.ent(t.dias_tueste);
  r << ';'; r.dec(t.dosis, ',');
  r << ';'; r.dec(t.molido, ',');
  r << ';'; r.dec(t.taza, ',');
  // redondeo entero de taza/molido a una décima
  r << ';'; r.dec(t.molido ? (uint16_t) ((t.taza * 10u + t.molido / 2u) / t.molido) : 0u, ',');
  r << ';'; r.dec(t.ratio, ',');
  r << ';'; r.dec(t.seg, ',');
  r << ';'; r.ent(t.d_min) << " a "; r.ent(t.d_min + 5);
  r << ';'; r.ent(t.temp) << ';';
  if (!(t.marcas & SIN_VUELTA)) r.ent(t.dial / 2000);
  r << ';'; r.cent(t.dial % 2000u, ',');
  r << ';' << SAB[(int) t.sabor & 3] << ';';
  for (uint8_t m : {FAVORITO, PRUEBA, RARO}) r << (t.marcas & m ? "sí;" : ";");
  r.csv(t.nota) << ';';
  if (cata.sabores & ((1u << N_SABORES) - 1)) {
    const char* sep = "\"";
    for (int i = 0; i < N_SABORES; i++)
      if (cata.sabores >> i & 1) {
        r << sep << SABORES[i];
        sep = ", ";
      }
    r << '"';
  }
  r << ';';
  for (uint8_t v : {cata.acidez, cata.dulzor, cata.cuerpo}) {
    if (v) r.ent(v);
    r << ';';
  }
  r.csv(cata.nota) << "\r\n";
  return r.fin();
}

}  // namespace espresso
