// Modelo de cafés y recetas. C++17 puro, sin ESPHome ni LVGL.
#pragma once
#include <cstdint>
#include <string>

namespace espresso {

enum class Tueste : uint8_t { Claro, Medio, Oscuro };

struct Cafe {
  char nombre[32];
  Tueste tueste;
  int32_t dia_tueste;  // día absoluto (días desde 1970); -1 = desconocido
  float dosis, ratio;  // g de café molido; ratio 1:R
  uint8_t d_min, temp;  // diana en s (mínimo) y °C de la Sage
  float dial;           // Eureka: vuelta de la ventanita roja x 20 + número del dial (0 a 19,75)
  uint8_t id = 0;       // identificador estable (cuaderno.h); 0 = aún sin asignar
  int d_max() const { return d_min + 5; }
};

// Receta de partida por tueste (ratio, diana, temperatura). Copia dosis y dial de `base`;
// nombre vacío y fecha de tueste desconocida.
Cafe receta_partida(Tueste t, const Cafe& base);

// Días desde el tueste; -1 si no hay hora (hoy < 0) o no hay fecha de tueste.
int dias_desde(int32_t hoy, int32_t dia_tueste);

void poner_nombre(Cafe& c, const char* nombre);

// Rangos que aceptan a la vez el núcleo, la pantalla y la web de ajustes.
constexpr float DOSIS_MIN = 5, DOSIS_MAX = 30, RATIO_MIN = 1, RATIO_MAX = 3, DIAL_MIN = 0, DIAL_MAX = 199.75f;
constexpr float DIAL_VUELTA = 20;  // números por vuelta; cada raya del dial es un cuarto
constexpr int DMIN_MIN = 10, DMIN_MAX = 35, TEMP_MIN = 86, TEMP_MAX = 96;

// Recorta cada campo a su rango por separado (un valor no numérico vuelve a su valor por defecto) y cierra el nombre.
void sanear(Cafe& c);

// Hasta 6 cafés persistentes; siempre queda al menos uno y hay uno en uso.
class Cafes {
 public:
  static constexpr int MAX = 6;
  Cafes() { ejemplos(); }
  int size() const { return n_; }
  int en_uso() const { return uso_; }
  Cafe& at(int i);  // índice fuera de rango se recorta (nunca falla)
  const Cafe& at(int i) const;
  bool anadir(const Cafe& c);  // false si ya hay MAX
  bool eliminar(int i);        // false si solo queda uno o índice inválido; si borra el en uso pasa a usar el 0
  void usar(int i);
  void ejemplos();  // los 3 cafés de ejemplo, el 0 en uso
  bool cargar(const Cafe* v, int n, int uso);  // para restaurar preferencias; false si n no es 1..MAX

 private:
  Cafe c_[MAX];
  int n_ = 0, uso_ = 0;
};

// Formato con coma decimal: fmt1(17.5) = "17,5"; fmt0(36.6) = "37"; ratio_txt(2.2) = "1:2,2", ratio_txt(2) = "1:2".
std::string fmt1(float x);
std::string fmt0(float x);
std::string fmt_dial(float x);  // "14,5" o, con cuartos, "14,25"
std::string fmt_eureka(float dial);  // «1 · 14,5»: vuelta y número, como se lee en el molino
std::string ratio_txt(float r);

}  // namespace espresso
