// Huella: la curva peso-tiempo de un tiro en poco espacio, para dibujar detrás del tiro en curso la del mejor tiro de
// cada café. C++17 puro.
#pragma once
#include <cstdint>

#include "cuaderno.h"
#include "modelo.h"

namespace espresso {

struct Muestra {
  float t;     // s desde la primera gota
  float peso;  // g en la taza
};

// Un punto cada PASO_S segundos, en décimas de gramo: 120 puntos = 60 s en 240 bytes.
// Se guarda tal cual en NVS: si cambia, subir VERSION_HUELLA (las antiguas se ignoran).
constexpr uint32_t VERSION_HUELLA = 1;
struct Huella {
  static constexpr int N = 120;
  static constexpr float PASO_S = 0.5f;
  uint32_t num;      // número del tiro en el cuaderno; 0 = vacía
  uint8_t cafe_id;
  uint8_t n;         // puntos válidos
  uint16_t g[N];     // décimas de g en t = i * PASO_S
  float t_fin() const { return n ? (n - 1) * PASO_S : 0.f; }
  float peso(int i) const { return g[i] / 10.f; }
};

// Resume una curva (de la más antigua a la más nueva) hasta `t_fin` s, interpolando cada PASO_S.
// Con `cap` > 0 la curva es circular: la muestra k está en m[(inicio + k) % cap] (sin copiarla en la pila).
Huella hacer_huella(const Muestra* m, int n, float t_fin, uint32_t num, uint8_t cafe_id, int inicio = 0, int cap = 0);

// Una huella por café como mucho: la de su mejor tiro (Cuaderno::mejor).
class Huellas {
 public:
  static constexpr int MAX = Cafes::MAX;
  Huellas();
  const Huella* de(uint8_t cafe_id) const;  // nullptr si ese café no tiene
  // Al cargar: no marca nada como pendiente de escribir
  void cargar(int hueco, const Huella& h);
  // Tras cada cambio del cuaderno o un tiro nuevo: si `ultima` (la del último tiro, num ya puesto) es ahora el mejor
  // tiro de su café, pasa a ser su huella. Quita la de los tiros que ya no existen y la de los cafés que ya no están.
  // true si cambió algo.
  bool revisar(const Cuaderno& q, const Cafes& cafes, const Huella* ultima);
  uint32_t version() const { return version_; }  // sube en cada cambio
  // Pendiente de escribir: hueco o -1
  int sacar_sucia();
  void marcar_sucia(int hueco) { sucia_[hueco] = true; }
  const Huella& hueco(int i) const { return h_[i]; }

 private:
  Huella h_[MAX];
  bool sucia_[MAX];
  uint32_t version_ = 0;
};

}  // namespace espresso
