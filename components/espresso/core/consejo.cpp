#include "consejo.h"

#include <cmath>

#include "calibracion.h"

namespace espresso {

Ritmo ritmo(float t, int d_min, int d_max) {
  if (t < (float) d_min) return Ritmo::Rapido;
  if (t > (float) d_max) return Ritmo::Lento;
  return Ritmo::Diana;
}

std::string giro_txt(float g) {
  auto num = [](float x) { return x == std::floor(x) ? fmt0(x) : fmt_dial(x); };
  const float c = std::round(std::fabs(g) * 100.f) / 100.f;
  std::string r;
  if (c == 0.25f) r = "Un cuarto";
  else if (c == 0.5f) r = "Medio número";
  else if (c == 0.75f) r = "Tres cuartos";
  else if (c == 1.f) r = "1 número";
  else if (c < DIAL_VUELTA) r = num(c) + " números";
  else {
    const int v = (int) (c / DIAL_VUELTA);
    const float resto = c - (float) v * DIAL_VUELTA;
    r = std::to_string(v) + (v == 1 ? " vuelta" : " vueltas");
    if (resto > 0) r += " y " + num(resto);
  }
  return r + (g > 0 ? " a la derecha" : " a la izquierda");
}

namespace {
using C = Consejo::Cambio;
constexpr float PESO_G = 3.f;    // g de más o de menos en la taza que ya explican el tiempo o el sabor
constexpr float DOSIS_G = 0.7f;  // ídem en lo molido; por debajo es lo que se queda siempre en el molino

Consejo muele(float g, const Cafe& c) {
  const bool fino = g > 0;
  float n = std::round((c.dial - g) * 4.f) / 4.f;
  n = n < DIAL_MIN ? DIAL_MIN : (n > DIAL_MAX ? DIAL_MAX : n);
  const std::string txt = fino ? "Muele más fino" : "Muele más grueso";
  if (n == c.dial) return {txt, "Revisa la vuelta del dial en la receta"};
  return {txt + ", a " + fmt_eureka(n), giro_txt(c.dial - n), C::Dial, n};
}

// Con lo que cambia cada número en los tiros anteriores, lo que falta hasta el centro de la diana; si no se sabe, a pasos fijos
// Si los anteriores con este dial también salieron hacia ese lado, cuenta con todos: la media se fía más que un tiro.
Consejo muele_al_centro(const DatosTiro& d, const Cafe& c) {
  const int n = 1 + d.prev_igual;
  const float t = (d.t + d.prev_t * (float) d.prev_igual) / (float) n;
  if (d.s_num <= 0) return muele(giro(t, c.d_min, c.d_max()), c);
  const float g = ((c.d_min + c.d_max()) / 2.f - t) / d.s_num;
  const float mag = std::fmin(2.f, std::fmax(0.25f, std::fabs(g)));  // más de 2 números de golpe no se fía de pocos tiros
  Consejo k = muele(g > 0 ? mag : -mag, c);
  if (k.cambio == C::Dial) k.porque += n > 1 ? ", según tus " + std::to_string(n) + " últimos tiros" : ", según tus tiros";
  return k;
}

Consejo receta(bool acido, const DatosTiro& d, const Cafe& c) {
  std::string porque = acido ? "En su tiempo, pero le falta extraer" : "En su tiempo, pero extrae de más";
  if (acido && d.dias >= 0 && d.dias < d.reposo) {
    const std::string desde = ": mejor desde los " + std::to_string(d.reposo);
    porque = d.dias == 0 ? "Tostado hoy" + desde : "Tostado hace " + std::to_string(d.dias) + (d.dias == 1 ? " día" : " días") + desde;
  }
  const bool temp = acido ? c.tueste == Tueste::Claro || c.ratio >= 2.2f - 0.001f
                          : c.tueste == Tueste::Oscuro || c.ratio <= 1.8f + 0.001f;
  if (temp && (acido ? c.temp < TEMP_MAX : c.temp > TEMP_MIN)) {
    const int n = c.temp + (acido ? 1 : -1);
    return {std::string(acido ? "Sube" : "Baja") + " la Sage a " + std::to_string(n) + " °C", porque, C::Temp, (float) n};
  }
  float r = std::round((c.ratio + (acido ? 0.2f : -0.2f)) * 10.f) / 10.f;
  r = r < RATIO_MIN ? RATIO_MIN : (r > RATIO_MAX ? RATIO_MAX : r);
  if (std::fabs(r - c.ratio) > 0.05f)
    return {std::string(acido ? "Alarga" : "Acorta") + " el ratio a " + ratio_txt(r), porque, C::Ratio, r};
  return muele(acido ? 0.25f : -0.25f, c);
}
}  // namespace

Consejo consejo(Sabor s, const DatosTiro& d, const Cafe& cafe) {
  const Ritmo r = ritmo(d.t, cafe.d_min, cafe.d_max());
  const bool rapido = r == Ritmo::Rapido, lento = r == Ritmo::Lento;
  const bool acido = s == Sabor::Acido, amargo = s == Sabor::Amargo;
  if (d.raro)
    return {"Este tiro no cuenta: repítelo", "Salieron " + fmt0(d.taza) + " g en vez de " + fmt0(d.objetivo) + " g"};

  if (s == Sabor::Rico) {
    if (!rapido && !lento) return {"Repite tal cual", "Rico y en su tiempo: ya es tu receta"};
    const int n = (int) std::floor(d.t + 0.5f) - 2;  // como `receta` en ordenes.cpp
    if (n < DMIN_MIN || n > DMIN_MAX) return {"Si te gusta, no cambies nada", "El sabor manda sobre el tiempo"};
    return {"Pon el objetivo en " + std::to_string(n) + "–" + std::to_string(n + 5) + " s",
            std::string(rapido ? "Salió rápido" : "Salió lento") + " pero rico: ese es tu tiempo", C::Diana, (float) n};
  }

  const float exceso = d.taza - d.objetivo;
  if (exceso > PESO_G && (amargo || (lento && !acido)))
    return {"Corta antes, a " + fmt0(d.objetivo) + " g",
            "Salieron " + fmt0(d.taza) + " g: por eso " + (amargo ? "amarga" : "tardó más")};
  if (exceso < -PESO_G && (acido || (rapido && !amargo)))
    return {"Deja que llegue a " + fmt0(d.objetivo) + " g",
            "Se quedó en " + fmt0(d.taza) + " g: por eso " + (acido ? "está ácido" : "tardó menos")};
  if ((rapido && d.molido < d.dosis - DOSIS_G) || (lento && d.molido > d.dosis + DOSIS_G))
    return {"Repite con " + fmt1(d.dosis) + " g molidos",
            "Entraron " + fmt1(d.molido) + " g: por eso " + (rapido ? "corre más" : "tarda más")};

  if (lento && acido) return {"Reparte mejor el café", "Lento y ácido: el agua pasa por un lado"};
  if (rapido && amargo) return {"Reparte mejor el café", "Rápido y amargo: el agua pasa por un lado"};
  if (rapido || lento) {
    if (d.prev_n >= 2 && d.prev_diana * 2 > d.prev_n)  // casi todos en su tiempo: este es un tiro suelto
      return {"Repite tal cual", "Con este dial, " + std::to_string(d.prev_diana) + " de los " + std::to_string(d.prev_n) +
                                     " tiros anteriores salieron en su tiempo"};
    return muele_al_centro(d, cafe);
  }
  if (s == Sabor::Saltar) return {"Repite tal cual", "Salió en su tiempo"};
  return receta(acido, d, cafe);
}

Consejo prevision(float t_hoy, float s_num, const Cafe& c) {
  if (!(t_hoy > 0) || ritmo(t_hoy, c.d_min, c.d_max()) == Ritmo::Diana) return {};
  const bool rapido = t_hoy < (float) c.d_min;
  const std::string porque = std::string("Con los días corre ") + (rapido ? "más" : "menos") + ": hoy saldría en unos " + fmt0(t_hoy) + " s";
  const float g = s_num > 0 ? ((c.d_min + c.d_max()) / 2.f - t_hoy) / s_num : giro(t_hoy, c.d_min, c.d_max());
  const float mag = std::fmin(1.f, std::fmax(0.25f, std::fabs(g)));  // antes de probar, poco: es una previsión
  Consejo k = muele(g > 0 ? mag : -mag, c);
  if (k.cambio != C::Dial) return {};
  k.txt = "Hoy m" + k.txt.substr(1);
  k.porque = porque + ". " + k.porque;
  return k;
}

}  // namespace espresso
