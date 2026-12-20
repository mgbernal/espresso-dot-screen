#include "aprende.h"

#include <cmath>

namespace espresso {

static std::string n_dias(int n) { return std::to_string(n) + (n == 1 ? " día" : " días"); }

Punto punto_tueste(Tueste t) {
  switch (t) {
    case Tueste::Claro: return {10, 35};
    case Tueste::Oscuro: return {5, 21};
    default: return {7, 28};
  }
}

Punto punto(const Cafe& c, const Cata& k) {
  if (k.hasta && k.desde < k.hasta) return {k.desde, k.hasta};
  return punto_tueste(c.tueste);
}

Momento momento(int dias, Punto p) {
  if (dias < 0) return Momento::SinFecha;
  if (dias < p.desde) return Momento::Reposando;
  return dias > p.hasta ? Momento::Pasandose : Momento::EnSuPunto;
}

const char* momento_nombre(Momento m) {
  switch (m) {
    case Momento::Reposando: return "Reposando";
    case Momento::EnSuPunto: return "En su punto";
    case Momento::Pasandose: return "Pasándose";
    default: return "";
  }
}

std::string momento_txt(int dias, Punto p) {
  const Momento m = momento(dias, p);
  if (m == Momento::SinFecha) return "";
  if (m == Momento::Reposando) return "Reposando: en su punto en " + n_dias(p.desde - dias);
  return std::string(momento_nombre(m)) + ": " + (dias == 0 ? std::string("tostado hoy") : "tostado hace " + n_dias(dias));
}

// ---------------------------------------------------------------- tiros comparables

namespace {
// Sirve para aprender del molino: ni raro, ni de calibración, ni del dial antiguo, con todos sus datos
bool util(const Tiro& t) {
  if (!t.num || (t.marcas & (RARO | SIN_VUELTA | PRUEBA)) || !t.seg || !t.taza || !t.molido) return false;
  // El agua pasó por un lado: ese tiempo no lo da la molienda (consejo.cpp: «Reparte mejor el café»)
  return t.en_diana() || t.sabor != (t.seg < t.d_min * 10 ? SaborTiro::Amargo : SaborTiro::Acido);
}

// El tiro del café más reciente con número menor que `antes` (0 = cualquiera)
const Tiro* anterior(const Cuaderno& q, uint8_t cafe_id, uint32_t antes) {
  const Tiro* r = nullptr;
  for (int i = 0; i < Cuaderno::MAX; i++) {
    const Tiro& t = q.hueco(i);
    if (t.num && t.cafe_id == cafe_id && (!antes || t.num < antes) && (!r || t.num > r->num)) r = &t;
  }
  return r;
}

constexpr int MIRAR = 15;       // tiros hacia atrás como mucho
constexpr int MOLIDO = 7;       // décimas de g: más diferencia ya cambia el tiempo por sí sola
}  // namespace

Previos previos(const Cuaderno& q, const Tiro& t) {
  constexpr int USAR = 4;
  Previos p;
  if (!t.cafe_id || !t.molido) return p;
  const float ratio = t.ratio_real();
  uint32_t antes = t.num;
  for (int k = 0; k < MIRAR && p.n < USAR && antes; k++) {
    const Tiro* o = anterior(q, t.cafe_id, antes);
    if (!o) break;
    antes = o->num;
    if (!util(*o) || o->dial != t.dial || o->d_min != t.d_min || std::abs((int) o->molido - (int) t.molido) > MOLIDO) continue;
    const float s = o->seg / 10.f * ratio / o->ratio_real();  // más agua tarda más: todos al ratio de `t`
    p.n++;
    if (s < (float) t.d_min) {
      p.t_rapidos += s;
      p.rapidos++;
    } else if (s > (float) (t.d_min + 5)) {
      p.t_lentos += s;
      p.lentos++;
    } else {
      p.en_diana++;
    }
  }
  if (p.rapidos) p.t_rapidos /= (float) p.rapidos;
  if (p.lentos) p.t_lentos /= (float) p.lentos;
  return p;
}

DatosTiro datos(const Tiro& t) {
  DatosTiro d;
  d.t = t.seg / 10.f;
  d.taza = t.taza / 10.f;
  d.molido = t.molido / 10.f;
  d.dosis = t.dosis / 10.f;
  d.objetivo = d.molido * (t.ratio / 10.f);
  d.raro = t.marcas & RARO;
  d.dias = t.dias_tueste;
  return d;
}

void con_previos(DatosTiro& d, const Previos& p, const Tiro& t) {
  d.prev_n = p.n;
  d.prev_diana = p.en_diana;
  if (t.seg < t.d_min * 10) {
    d.prev_igual = p.rapidos;
    d.prev_t = p.t_rapidos;
  } else if (t.seg > (t.d_min + 5) * 10) {
    d.prev_igual = p.lentos;
    d.prev_t = p.t_lentos;
  } else {
    d.prev_igual = 0;
    d.prev_t = 0;
  }
}

Cafe cafe_del_tiro(const Tiro& t, const Cafe& actual) {
  Cafe c = actual;
  c.ratio = t.ratio / 10.f;
  c.d_min = t.d_min;
  c.temp = t.temp;
  c.dial = t.dial / 100.f;
  c.dosis = t.dosis / 10.f;
  return c;
}

// ---------------------------------------------------------------- con los días

float t_hoy(const Cuaderno& q, uint8_t cafe_id, float dial, int32_t hoy) {
  constexpr int USAR = 10;
  constexpr float SEMANA = 7, DIAS_MIN = 1, B_MIN = 0.2f, B_MAX = 4;
  if (!cafe_id || hoy < 0) return 0;
  const Tiro* u = anterior(q, cafe_id, 0);
  if (u && u->cuando && (float) u->cuando / 86400.f >= (float) hoy) return 0;  // ya hay un tiro de hoy: manda su consejo
  const uint16_t cd = (uint16_t) std::lround(dial * 100.f);
  float x[USAR], y[USAR];
  const Tiro* ref = nullptr;
  int n = 0;
  uint32_t antes = 0;
  for (int k = 0; k < 2 * MIRAR && n < USAR; k++) {
    const Tiro* t = anterior(q, cafe_id, antes);
    if (!t) break;
    antes = t->num;
    if (!util(*t) || !t->cuando || t->dial != cd) continue;
    if (ref && std::abs((int) t->molido - (int) ref->molido) > MOLIDO) continue;
    const float dia = (float) t->cuando / 86400.f;
    if (!ref) {
      if ((float) hoy - dia > SEMANA) return 0;           // demasiado viejo para estirarlo hasta hoy
      ref = t;
    }
    x[n] = dia;
    y[n++] = t->seg / 10.f * ref->ratio_real() / t->ratio_real();
  }
  if (n < 3) return 0;
  float mx = 0, my = 0, lo = x[0], hi = x[0];
  for (int i = 0; i < n; i++) {
    mx += x[i];
    my += y[i];
    lo = std::fmin(lo, x[i]);
    hi = std::fmax(hi, x[i]);
  }
  if (hi - lo < DIAS_MIN) return 0;  // todos del mismo día: no dicen nada de los días
  mx /= (float) n;
  my /= (float) n;
  float sxy = 0, sxx = 0;
  for (int i = 0; i < n; i++) {
    sxy += (x[i] - mx) * (y[i] - my);
    sxx += (x[i] - mx) * (x[i] - mx);
  }
  const float b = sxy / sxx;
  if (std::fabs(b) < B_MIN || std::fabs(b) > B_MAX) return 0;
  const float t = my + b * ((float) hoy + 0.4f - mx);  // hacia las 10 de la mañana (en UTC, de sobra)
  return t > 0 ? t : 0;
}

Pista pista(const Cuaderno& q, const Cafe& c, int32_t hoy) {
  Pista p;
  if (!c.id) return p;
  p.cafe_id = c.id;
  p.punto = punto(c, q.cata(c.id));
  const float t = t_hoy(q, c.id, c.dial, hoy);
  if (t > 0) p.hoy = prevision(t, q.s_por_numero(c.id), c);
  return p;
}

Consejo consejo_ultimo(const Cuaderno& q, const Cafe& c) {
  const Tiro* u = q.ultimo(c.id);
  if (!c.id || !u) return {};
  const uint16_t dial = (uint16_t) std::lround(c.dial * 100.f), ratio = (uint16_t) std::lround(c.ratio * 10.f);
  if (u->dial != dial || u->ratio != ratio || u->temp != c.temp || u->d_min != c.d_min) return {};
  if (u->marcas & PRUEBA) return {};
  DatosTiro d = datos(*u);
  d.s_num = q.s_por_numero(c.id);
  d.reposo = punto(c, q.cata(c.id)).desde;
  con_previos(d, previos(q, *u), *u);
  static const Sabor SAB[] = {Sabor::Saltar, Sabor::Acido, Sabor::Rico, Sabor::Amargo};
  return consejo(SAB[(int) u->sabor & 3], d, cafe_del_tiro(*u, c));
}

}  // namespace espresso
