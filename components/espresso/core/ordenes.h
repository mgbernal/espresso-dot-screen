// Órdenes de la web (/cafe/orden) sobre los cafés y el cuaderno. C++17 puro; solo desde la tarea del loop.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "cuaderno.h"
#include "flujo.h"
#include "modelo.h"

namespace espresso {

struct Orden {
  std::vector<std::pair<std::string, std::string>> campos;
  const std::string* campo(const char* nombre) const;  // nullptr si no viene
};

struct Respuesta {
  int codigo = 200;             // 200, 400 (dato malo), 404 (ya no existe) o 409 (ahora no se puede)
  const char* error = nullptr;  // texto para la persona; nullptr si ha ido bien
  uint32_t id = 0;              // `que=cafe`: id del café creado o cambiado
};

// Comprueba todo antes de cambiar nada: con error, los datos quedan como estaban. El campo `que` dice cuál es:
// usar, cafe, borrar_cafe, receta, cata, tiro, borrar_tiro. Números con punto decimal.
Respuesta aplicar(const Orden& o, Cafes& cafes, Flujo& flujo, Cuaderno& cuaderno);

}  // namespace espresso
