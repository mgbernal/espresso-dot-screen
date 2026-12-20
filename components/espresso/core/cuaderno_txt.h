// Textos que salen por la web: JSON para la página y CSV para descargar. C++17 puro.
#pragma once
#include <string>

#include "aprende.h"
#include "cuaderno.h"
#include "modelo.h"

namespace espresso {

// Lo que se aprende de los tiros de un café (aprende.h). Lo calcula el loop solo cuando algo cambia: con la tarea web
// sería repetirlo en cada petición, y con la foto, en cada trama de la báscula.
struct Aprendido {
  uint8_t id = 0;
  Consejo consejo, hoy;  // consejo_ultimo y la previsión del molino
};
Aprendido aprendido(const Cuaderno& q, const Cafe& c, int32_t hoy);

// Copia de lo que la web enseña de los cafés (la rellena el loop; la lee la tarea web)
struct Foto {
  Aprendido aprendido[Cafes::MAX];
  Cafe cafes[Cafes::MAX];
  int n = 0, en_uso = 0;
  int32_t hoy = -1;    // -1 = sin hora de red
  bool puede = false;  // ahora se pueden cambiar cafés
};

// {"hoy":…,"puede":…,"en_uso":ID,"max":6,"cafes":[   ← el que llama pone los cafés, separados por comas, y "]}"
std::string json_cabecera(const Foto& f);
// Con "punto" (su mejor momento, en días), "consejo" (el del último tiro, si la receta sigue igual) y "hoy" (la
// previsión del molino para el primer tiro del día), estos dos de `f.aprendido`.
std::string json_cafe(const Cafe& c, const Cuaderno& q, const Foto& f);
std::string json_tiro(const Tiro& t);

std::string csv_cabecera();  // con BOM, para que Excel lea las tildes
std::string csv_tiro(const Tiro& t, const char* fecha, const Cata& cata);

}  // namespace espresso
