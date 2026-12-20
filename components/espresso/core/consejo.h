// Ritmo del tiro y consejo para mejorar el siguiente. Puro.
#pragma once
#include <string>

#include "modelo.h"

namespace espresso {

enum class Sabor { Acido, Rico, Amargo, Saltar };
enum class Ritmo { Rapido, Diana, Lento };

// Rápido si t < d_min, lento si t > d_max, si no en la diana.
Ritmo ritmo(float t, int d_min, int d_max);

// «Medio número a la derecha»: positivo = a la derecha = más fino
std::string giro_txt(float g);

// Lo que pasó en el tiro
struct DatosTiro {
  float t = 0;                    // s
  float taza = 0, objetivo = 0;   // g finales y g que se buscaban
  float molido = 0, dosis = 0;    // g que entraron y g de la receta
  bool raro = false;              // el peso final no tiene nada que ver con el objetivo
  int dias = -1;                  // desde el tueste; -1 = desconocido
  float s_num = 0;                // s que suma cada número más fino con este café (Cuaderno::s_por_numero); 0 = no se sabe
  int reposo = 7;                 // días desde el tueste en que empieza su mejor momento (aprende.h: punto)
  // Tiros anteriores con el mismo dial (aprende.h: previos): para no tocar el molino por un tiro suelto
  int prev_n = 0, prev_diana = 0;  // cuántos y cuántos en su tiempo
  int prev_igual = 0;              // cuántos salieron hacia el mismo lado que este (rápidos o lentos)
  float prev_t = 0;                // media de esos, en s
};

struct Consejo {
  enum class Cambio { Nada, Dial, Ratio, Temp, Diana };
  std::string txt, porque;
  Cambio cambio = Cambio::Nada;  // qué tocar de la receta; Nada = no hay nada que guardar
  float valor = 0;               // el valor nuevo
};

// Un solo cambio cada vez. Orden: lo que se hizo distinto (peso, dosis), la molienda si salió fuera de tiempo y, en su
// tiempo, el ratio o la temperatura.
Consejo consejo(Sabor s, const DatosTiro& d, const Cafe& cafe);

// Antes del primer tiro del día: si con los días el café corre más (o menos) y hoy saldría fuera de su tiempo, cuánto
// mover el molino. `t_hoy` = s que saldrían hoy con la receta; `s_num` como en DatosTiro. Cambio::Nada si no hace falta.
Consejo prevision(float t_hoy, float s_num, const Cafe& cafe);

}  // namespace espresso
