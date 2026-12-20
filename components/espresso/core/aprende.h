// Lo que se aprende de los tiros guardados: el mejor momento de cada café, los tiros anteriores con el mismo dial
// y cómo cambia el tiempo con los días. C++17 puro; lee el cuaderno sin cambiarlo.
#pragma once
#include <string>

#include "consejo.h"
#include "cuaderno.h"
#include "modelo.h"

namespace espresso {

// Días desde el tueste en que el café está mejor: de `desde` (incluido) a `hasta` (incluido)
struct Punto {
  int desde = 7, hasta = 28;
  bool operator==(const Punto& o) const { return desde == o.desde && hasta == o.hasta; }
};
Punto punto_tueste(Tueste t);                 // claro 10–35, medio 7–28, oscuro 5–21
Punto punto(const Cafe& c, const Cata& k);    // el de la cata si lo tiene; si no, el de su tueste

enum class Momento : uint8_t { SinFecha, Reposando, EnSuPunto, Pasandose };
Momento momento(int dias, Punto p);           // dias < 0 = sin fecha
const char* momento_nombre(Momento m);        // «Reposando», «En su punto», «Pasándose»; "" sin fecha
// «Reposando: en su punto en 3 días», «En su punto: tostado hace 12 días», «Pasándose: tostado hace 40 días»; "" sin fecha
std::string momento_txt(int dias, Punto p);

// Tiros anteriores a `t` del mismo café con el mismo dial, la misma diana y un molido parecido (como mucho 4)
struct Previos {
  int n = 0, en_diana = 0, rapidos = 0, lentos = 0;
  float t_rapidos = 0, t_lentos = 0;  // media de segundos de los rápidos y de los lentos, al ratio de `t`
};
Previos previos(const Cuaderno& q, const Tiro& t);

// Lo que el consejo necesita de un tiro guardado (sin s_num ni previos)
DatosTiro datos(const Tiro& t);
// Pone en `d` los previos de `t`: los del mismo lado que él, si salió fuera de su tiempo
void con_previos(DatosTiro& d, const Previos& p, const Tiro& t);
// El café como estaba en el tiro: receta de `t` y tueste de `actual`
Cafe cafe_del_tiro(const Tiro& t, const Cafe& actual);

// Segundos que saldrían hoy con el dial `dial` según cómo ha cambiado el tiempo con los días en los tiros de ese café
// con ese dial. 0 = no se puede prever: hacen falta 3 tiros en 2 días distintos o más, el último de hace una semana como
// mucho y ninguno de hoy (hoy ya manda el consejo del último tiro), y un cambio creíble (de 0,2 a 4 s por día).
float t_hoy(const Cuaderno& q, uint8_t cafe_id, float dial, int32_t hoy);

// Pistas para el café en uso, que el loop calcula y la pantalla enseña en Dosis
struct Pista {
  uint8_t cafe_id = 0;  // 0 = no hay pista
  Punto punto;
  Consejo hoy;          // previsión del molino (Cambio::Nada si no hay)
  bool operator==(const Pista& o) const {
    return cafe_id == o.cafe_id && punto == o.punto && hoy.txt == o.hoy.txt && hoy.porque == o.hoy.porque;
  }
};
Pista pista(const Cuaderno& q, const Cafe& c, int32_t hoy);

// Consejo del último tiro de `c`, para la ficha del móvil. txt vacío si no hay tiro o si la receta ya cambió desde él
// (ya se ha hecho caso o se ha cambiado a mano).
Consejo consejo_ultimo(const Cuaderno& q, const Cafe& c);

}  // namespace espresso
