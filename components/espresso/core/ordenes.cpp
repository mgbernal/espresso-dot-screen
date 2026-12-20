#include "ordenes.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace espresso {

static const char* const MALO = "Dato no válido";
static const char* const SIN_CAFE = "Ese café ya no está";
static const char* const SIN_TIRO = "Ese tiro ya no está";
static const char* const OCUPADA = "Termina el tiro y vuelve a intentarlo";

static Respuesta mal(int codigo, const char* e) { return {codigo, e, 0}; }

const std::string* Orden::campo(const char* nombre) const {
  for (const auto& c : campos)
    if (c.first == nombre) return &c.second;
  return nullptr;
}

static bool real(const Orden& o, const char* n, float& v) {
  const std::string* s = o.campo(n);
  if (!s || s->empty()) return false;
  char* fin;
  v = std::strtof(s->c_str(), &fin);
  return *fin == 0 && std::isfinite(v);
}

static bool entero(const Orden& o, const char* n, long min, long max, long& v) {
  const std::string* s = o.campo(n);
  if (!s || s->empty()) return false;
  char* fin;
  v = std::strtol(s->c_str(), &fin, 10);
  return *fin == 0 && v >= min && v <= max;
}

static int indice(const Cafes& cafes, long id) {
  for (int i = 0; i < cafes.size(); i++)
    if (id > 0 && cafes.at(i).id == id) return i;
  return -1;
}

static std::string recortado(const std::string& s) {
  const char* const b = " \t\r\n";
  const size_t a = s.find_first_not_of(b);
  return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(b) - a + 1);
}

// id 0: crea, y hacen falta todos los campos. Si no, cambia solo los que vienen: lo demás puede haber cambiado en la
// placa, o en otro móvil, desde que se abrió la página.
static Respuesta cafe(const Orden& o, long id, Cafes& cafes, Flujo& flujo, Cuaderno& q) {
  const int i = indice(cafes, id);
  if (id && i < 0) return mal(404, SIN_CAFE);
  Cafe c = id ? cafes.at(i) : Cafe{};
  bool bien = true;
  const auto num = [&](const char* n, long min, long max, long antes) {
    long v = antes;
    if (!id || o.campo(n)) bien = entero(o, n, min, max, v) && bien;
    return v;
  };
  const auto dec = [&](const char* n, float antes) {
    float v = antes;
    if (!id || o.campo(n)) bien = real(o, n, v) && bien;
    return v;
  };
  c.tueste = (Tueste) num("tueste", 0, 2, (long) c.tueste);
  c.dia_tueste = (int32_t) num("dia", -1, 100000, c.dia_tueste);
  c.d_min = (uint8_t) num("dmin", 0, 255, c.d_min);
  c.temp = (uint8_t) num("temp", 0, 255, c.temp);
  c.dosis = dec("dosis", c.dosis);
  c.ratio = dec("ratio", c.ratio);
  c.dial = dec("dial", c.dial);
  const std::string* nombre = o.campo("nombre");
  if (!bien || (!id && !nombre)) return mal(400, MALO);
  if (nombre) {
    copia_utf8(c.nombre, sizeof c.nombre, recortado(*nombre).c_str());
    if (!c.nombre[0]) return mal(400, "Ponle un nombre");
  }
  if (!flujo.puede_gestionar()) return mal(409, OCUPADA);
  if (id) {
    cafes.at(i) = c;
    flujo.cafe_modificado(i);
    return {200, nullptr, (uint32_t) id};
  }
  if (cafes.size() >= Cafes::MAX) return mal(409, "Ya tienes 6 cafés: elimina uno");
  flujo.anadir_cafe(c);
  q.asignar_ids(cafes);
  return {200, nullptr, cafes.at(cafes.size() - 1).id};
}

static Respuesta receta(const Tiro& t, Cafes& cafes, Flujo& flujo) {
  const int i = indice(cafes, t.cafe_id);
  if (i < 0) return mal(404, SIN_CAFE);
  if (!flujo.puede_gestionar()) return mal(409, OCUPADA);
  Cafe& c = cafes.at(i);
  const float antes = c.dial;
  c.dosis = t.dosis / 10.f;
  if (t.molido) c.ratio = std::round(t.ratio_real() * 10.f) / 10.f;
  c.temp = t.temp;
  c.dial = t.dial / 100.f;
  if (t.marcas & SIN_VUELTA) c.dial += std::floor(antes / DIAL_VUELTA) * DIAL_VUELTA;  // conserva la vuelta del café
  if (t.seg < c.d_min * 10 || t.seg > c.d_max() * 10) {
    const int d = (t.seg + 5) / 10 - 2;  // el tiempo del tiro queda dentro de la nueva diana
    c.d_min = (uint8_t) (d < DMIN_MIN ? DMIN_MIN : (d > DMIN_MAX ? DMIN_MAX : d));
  }
  flujo.cafe_modificado(i);
  return {};
}

// Como `cafe`: solo cambia lo que viene
static Respuesta cata(const Orden& o, long id, Cafes& cafes, Cuaderno& q) {
  if (indice(cafes, id) < 0) return mal(404, SIN_CAFE);
  Cata k = q.cata((uint8_t) id);
  long v;
  if (o.campo("sabores")) {
    if (!entero(o, "sabores", 0, (1 << N_SABORES) - 1, v)) return mal(400, MALO);
    k.sabores = (uint16_t) v;
  }
  const std::pair<const char*, uint8_t*> escalas[] = {{"acidez", &k.acidez}, {"dulzor", &k.dulzor}, {"cuerpo", &k.cuerpo}};
  for (const auto& e : escalas) {
    if (!o.campo(e.first)) continue;
    if (!entero(o, e.first, 0, 5, v)) return mal(400, MALO);
    *e.second = (uint8_t) v;
  }
  if (const std::string* nota = o.campo("nota")) copia_utf8(k.nota, sizeof k.nota, nota->c_str());
  // Su mejor momento: los dos a la vez; hasta = 0 vuelve al de su tueste
  if (o.campo("desde") || o.campo("hasta")) {
    long d, h;
    if (!entero(o, "desde", 0, PUNTO_MAX - 1, d) || !entero(o, "hasta", 0, PUNTO_MAX, h) || (h && d >= h))
      return mal(400, MALO);
    k.desde = (uint8_t) (h ? d : 0);
    k.hasta = (uint8_t) h;
  }
  return q.poner_cata((uint8_t) id, k) ? Respuesta{} : mal(400, "Como mucho, 4 sabores");
}

static Respuesta tiro(const Orden& o, const Tiro& antes, Cafes& cafes, Flujo& flujo, Cuaderno& q) {
  Tiro t = antes;
  long v;
  float dial;
  if (o.campo("sabor")) {
    if (!entero(o, "sabor", 0, 3, v)) return mal(400, MALO);
    t.sabor = (SaborTiro) v;
  }
  if (o.campo("fav")) {
    if (!entero(o, "fav", 0, 1, v)) return mal(400, MALO);
    t.marcas = (uint8_t) (v ? t.marcas | FAVORITO : t.marcas & ~FAVORITO);
  }
  if (o.campo("temp")) {
    if (!entero(o, "temp", TEMP_MIN, TEMP_MAX, v)) return mal(400, MALO);
    t.temp = (uint8_t) v;
  }
  if (o.campo("dial")) {
    if (!real(o, "dial", dial) || dial < DIAL_MIN || dial > DIAL_MAX) return mal(400, MALO);
    t.dial = (uint16_t) std::lround(dial * 100.f);
    t.marcas &= (uint8_t) ~SIN_VUELTA;
  }
  if (const std::string* nota = o.campo("nota")) copia_utf8(t.nota, sizeof t.nota, nota->c_str());

  if ((t.marcas & FAVORITO) && !(antes.marcas & FAVORITO) && !q.puede_favorito()) return mal(409, "Ya tienes 100 favoritos");
  // El dial y la temperatura del último tiro son los de ahora: corrigen también la receta del café
  const bool dial_n = t.dial != antes.dial || t.marcas != (t.marcas | (antes.marcas & SIN_VUELTA)), temp_n = t.temp != antes.temp;
  const int i = indice(cafes, antes.cafe_id);
  if ((dial_n || temp_n) && i >= 0 && q.ultimo(antes.cafe_id)->num == antes.num) {
    if (!flujo.puede_gestionar()) return mal(409, OCUPADA);
    if (dial_n) cafes.at(i).dial = t.dial / 100.f;
    if (temp_n) cafes.at(i).temp = t.temp;
    flujo.cafe_modificado(i);
  }
  if ((dial_n || temp_n) && q.ultimo(0)->num == antes.num) {
    if (dial_n) flujo.cargar_ult_dial(t.dial / 100.f);  // ahí está el molino
    flujo.corrige_tiro(t);
  }
  q.cambiar(antes.num, t);
  return {};
}

Respuesta aplicar(const Orden& o, Cafes& cafes, Flujo& flujo, Cuaderno& q) {
  const std::string* que = o.campo("que");
  if (!que) return mal(400, MALO);
  long n;
  if (*que == "cafe" || *que == "usar" || *que == "borrar_cafe" || *que == "cata") {
    const bool crea = *que == "cafe";
    if (!entero(o, "cafe", crea ? 0 : 1, 255, n)) return mal(400, MALO);
    if (crea) return cafe(o, n, cafes, flujo, q);
    if (*que == "cata") return cata(o, n, cafes, q);
    const int i = indice(cafes, n);
    if (i < 0) return mal(404, SIN_CAFE);
    if (!flujo.puede_gestionar()) return mal(409, OCUPADA);
    if (*que == "usar") flujo.poner_en_uso(i);
    else if (!flujo.eliminar_cafe(i)) return mal(409, "Tiene que quedar al menos un café");
    return {};
  }
  if (*que == "receta" || *que == "tiro" || *que == "borrar_tiro") {
    if (!entero(o, "tiro", 1, 0x7FFFFFFF, n)) return mal(400, MALO);
    const Tiro* t = q.tiro((uint32_t) n);
    if (!t) return mal(404, SIN_TIRO);
    if (*que == "receta") return receta(*t, cafes, flujo);
    if (*que == "tiro") return tiro(o, *t, cafes, flujo, q);
    q.borrar((uint32_t) n);
    return {};
  }
  return mal(400, MALO);
}

}  // namespace espresso
