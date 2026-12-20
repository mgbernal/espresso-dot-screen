// Cuaderno: los tiros guardados, la cata de cada café y los identificadores estables de los cafés.
// C++17 puro, un solo hilo: quien lo comparta con otra tarea pone el mutex (pagina.cpp).
#pragma once
#include <cstddef>
#include <cstdint>

#include "modelo.h"

namespace espresso {

enum class SaborTiro : uint8_t { SinMarcar, Acido, Rico, Amargo };
enum Marca : uint8_t { FAVORITO = 1, PRUEBA = 2, RARO = 4, SIN_VUELTA = 8 };
// PRUEBA: tiro de calibración; RARO: no cuenta para el STOP; SIN_VUELTA: de cuando el dial era solo el número

// Un tiro terminado. Se guarda tal cual en NVS: si cambia, subir VERSION_TIRO y convertir los antiguos en actualizar_tiro.
constexpr uint32_t VERSION_TIRO = 2;
struct Tiro {
  uint32_t num;         // siempre creciente; 0 = hueco libre
  uint32_t cuando;      // epoch UTC en s; 0 = sin fecha
  int16_t dias_tueste;  // -1 = desconocido
  uint16_t dosis, molido, taza, seg;  // décimas (g, g, g, s)
  uint16_t dial;                      // centésimas de Cafe::dial
  uint8_t ratio;                            // décimas; el de la receta, no el real
  uint8_t d_min, temp, cafe_id, marcas;
  SaborTiro sabor;
  char nombre[32];  // del café en ese momento
  char nota[81];

  float ratio_real() const { return molido ? (float) taza / (float) molido : 0.f; }
  bool en_diana() const { return seg >= d_min * 10 && seg <= (d_min + 5) * 10; }
};

// Pasa a la versión actual un tiro guardado con otra; false si no se reconoce
bool actualizar_tiro(Tiro& t, uint32_t version);

constexpr int N_SABORES = 10;
extern const char* const SABORES[N_SABORES];

struct Cata {
  uint16_t sabores;                // bit i = SABORES[i]; hasta MAX_SABORES
  uint8_t acidez, dulzor, cuerpo;  // 1..5; 0 = sin puntuar
  char nota[81];
  // Su mejor momento, en días desde el tueste (aprende.h: punto); hasta = 0: el de su tueste. Ocupan el relleno que ya
  // había al final, que se guardaba a cero: las catas guardadas antes valen tal cual y el tamaño no cambia.
  uint8_t desde, hasta;
};
constexpr int PUNTO_MAX = 120;  // días

// Copia UTF-8 en un búfer de `cap` bytes sin partir letras; los controles y lo que no es UTF-8 válido pasan a espacio.
void copia_utf8(char* dst, size_t cap, const char* src);

class Cuaderno {
 public:
  static constexpr int MAX = 500, MAX_FAV = 100, MAX_CATAS = Cafes::MAX, MAX_SABORES = 4;
  explicit Cuaderno(Tiro* mem);  // MAX huecos (en PSRAM); los pone a cero

  // Carga al arrancar: no marca nada como pendiente de escribir
  void cargar_tiro(int hueco, const Tiro& t);
  void cargar_cata(uint8_t cafe_id, const Cata& c);
  void cargar_siguiente(uint32_t num);  // se queda con el mayor
  void cargar_ult_id(uint8_t id) { ult_id_ = id; }

  // Tiros
  uint32_t anadir(Tiro t);               // devuelve su número; si está lleno borra el más antiguo no favorito
  const Tiro* tiro(uint32_t num) const;  // nullptr si no existe
  const Tiro* ultimo(uint8_t cafe_id) const;  // 0 = de cualquier café
  const Tiro* mejor(uint8_t cafe_id) const;  // favorito más reciente o, si no hay, último Rico en la diana
  int cuenta(uint8_t cafe_id) const;
  // Segundos que suma cada número más fino del molino, según los tiros de ese café comparables con el último válido;
  // 0 = aún no se sabe (hacen falta dos molidos que se lleven medio número o más)
  float s_por_numero(uint8_t cafe_id) const;
  // Hasta n tiros de un café, del más nuevo al más viejo, con número menor que `antes` (0 = desde el último)
  int pagina(uint8_t cafe_id, uint32_t antes, Tiro* out, int n) const;
  const Tiro* siguiente_a(uint32_t num) const;  // el de número mayor más cercano; nullptr si no hay más
  // Solo cambia sabor, favorito, dial, temperatura y nota. false si no existe o ya hay MAX_FAV favoritos.
  bool cambiar(uint32_t num, const Tiro& t);
  bool puede_favorito() const;
  bool borrar(uint32_t num);

  // Cata
  Cata cata(uint8_t cafe_id) const;  // vacía si no hay
  bool hay_cata(uint8_t cafe_id) const;
  bool poner_cata(uint8_t cafe_id, Cata c);  // false si lleva más de MAX_SABORES

  // Da identificador a los cafés que no tienen (o lo repiten) y quita las catas huérfanas. true si cambió algún café.
  // Siempre hacia delante, con vuelta en 255: el de un café eliminado tarda en volver, para que un móvil con la página
  // vieja reciba «ya no está» en vez de cambiar otro café.
  bool asignar_ids(Cafes& cafes);

  // Pendiente de escribir (almacen.cpp)
  int sacar_tiro_sucio();  // hueco, o -1
  int sacar_cata_sucia();  // id de café, o -1
  void marcar_tiro_sucio(int hueco) { tiro_sucio_[hueco] = true; }
  void marcar_cata_sucia(uint8_t cafe_id) { cata_sucia_[cafe_id] = true; }
  const Tiro& hueco(int i) const { return t_[i]; }  // num == 0: está borrado
  uint32_t siguiente() const { return sig_; }
  uint8_t ult_id() const { return ult_id_; }
  bool sucio() const;  // queda algún tiro o cata por escribir

 private:
  Tiro* busca(uint32_t num) const;
  bool id_en_tiros(uint8_t id) const;

  Tiro* t_;
  uint32_t sig_ = 1;
  uint8_t ult_id_ = 0;  // el último identificador de café dado
  bool tiro_sucio_[MAX] = {};
  bool cata_sucia_[256] = {};
  struct {
    uint8_t id;  // 0 = libre
    Cata c;
  } catas_[MAX_CATAS] = {};
};

}  // namespace espresso
