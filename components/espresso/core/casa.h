// Resumen de solo lectura para Home Assistant: café en uso y último tiro que cuenta. C++17 puro.
#pragma once
#include <cmath>
#include <string>

#include "aprende.h"
#include "cuaderno.h"
#include "modelo.h"

namespace espresso {

struct Casa {
  std::string cafe;
  float dias = NAN;  // desde el tueste
  std::string momento;  // «Reposando», «En su punto», «Pasándose»; vacío sin fecha de tueste (aprende.h)
  int hasta_lavado = 0;
  // Último tiro sin contar los de calibración ni los raros; NAN o vacío = no hay
  float num = NAN, taza = NAN, seg = NAN, ratio = NAN;
  std::string tiro_cafe, molino, sabor;
  uint32_t cambios = 0;  // sube con cada cambio del cuaderno: avisa de que hay algo que copiar
};

Casa casa(const Cuaderno* q, const Cafe& en_uso, int32_t hoy, uint16_t tiros, uint16_t lavar_cada, uint32_t cambios);
bool iguales(const Casa& a, const Casa& b);  // dos NAN cuentan como iguales

}  // namespace espresso
