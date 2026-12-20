// Piezas compartidas de la UI: colores, fuentes, etiquetas, botones, número grande, paso -/valor/+.
// Todo en LVGL 9.5 y en el hilo del loop de ESPHome. Los helpers evitan repintados inútiles
// (texto() no toca el label si el texto es el mismo).
#pragma once
#include <lvgl.h>

#include <cstdint>
#include <functional>
#include <string>

#include "../core/flujo.h"
#include "../core/reposo.h"

namespace espresso::ui {

constexpr int ANCHO = 720, ALTO = 720;

// Colores de la especificación (0xRRGGBB).
namespace col {
constexpr uint32_t FONDO = 0x101014, SUPERFICIE = 0x2A2A31, BLANCO = 0xFFFFFF, TEXTO2 = 0xD5D5DC, TEXTO3 = 0xA9A9B3,
                   GRANO = 0xC8E06A, BEBIDA = 0xFFB23E, MOLIDO = 0x7CC7FF, ERROR = 0xFF7A66, PISTA = 0x4A4A54,
                   TEXTO_OSCURO = 0x101014;
}

// Fuentes Barlow Condensed 600 (mismo orden que `FUENTES` en __init__.py y los ids f36... del YAML).
// "texto" = glifos españoles completos; "cifras" = solo 0-9 , . - – : + g s ° C y espacio (más "STOP" en F300).
enum Fte : uint8_t {
  F36, F38, F40, F44, F48, F52, F56, F62, F64, F72, F76, F88,  // texto
  F104, F116,                                                   // solo letras y cifras (títulos grandes)
  F80, F120, F184, F208, F260, F300, F320,                      // cifras
  F_N
};
int px(Fte f);                // tamaño en píxeles de la fuente
const lv_font_t* fnt(Fte f);  // puntero LVGL (nullptr si aún no se pasó: LVGL usa la suya por defecto)

// Estado del Wi-Fi: SinRed = nunca se ha configurado; Buscando = hay red guardada pero no conecta (todavía).
enum class Red : uint8_t { SinRed, Buscando, Conectada };

// Estado compartido que Espresso rellena antes de iniciar la UI.
struct Contexto {
  Flujo* flujo = nullptr;
  Cafes* cafes = nullptr;
  uint8_t volumen = 6;  // 0 (mudo) .. 10 (lo cambia el botón de volumen; Espresso lo recoge)
  uint8_t apagar_min = Reposo::DE_FABRICA;  // minutos sin uso hasta apagar la pantalla; 0 = nunca (pantalla Sonidos)
  // Manda filas enteras de 720 píxeles RGB565 al panel sin pasar por LVGL (y1..y2 incluidas); vacía = por LVGL
  std::function<void(int y1, int y2, const uint16_t* fila1)> enviar;
  bool apagar_ya = false;                   // «Apagar ahora»: lo recoge Ui
  std::string url;      // "http://192.168.1.50/" para el QR ("http://timemore-poc.local/" hasta tener dirección)
  Red red = Red::SinRed;   // lo refresca Espresso cada segundo
  bool ap = false;         // la placa está emitiendo su propia Wi-Fi para configurarla
  std::string ap_nombre;   // nombre de esa Wi-Fi: "timemore-poc"
  std::string red_nombre;  // red a la que está conectada
  const lv_font_t* fuentes[F_N] = {};
};
Contexto& ctx();
inline Flujo& flujo() { return *ctx().flujo; }

inline lv_color_t c(uint32_t rgb) { return lv_color_hex(rgb); }

// ---- Objetos básicos ----
constexpr uint32_t SIN_FONDO = 0xFFFFFFFFu;
// Contenedor sin estilo del tema, sin scroll, opcionalmente con fondo y radio. Recorta a sus hijos.
lv_obj_t* contenedor(lv_obj_t* padre, int x, int y, int w, int h, uint32_t fondo = SIN_FONDO, int radio = 0);
// Etiqueta de una línea. ancho 0 = a su contenido. No recibe toques.
lv_obj_t* etiqueta(lv_obj_t* padre, Fte f, uint32_t color, const char* txt, int x, int y, int ancho = 0,
                   lv_text_align_t alin = LV_TEXT_ALIGN_LEFT);
// Quita la interactividad de un objeto decorativo (los toques pasan al padre).
void pasivo(lv_obj_t* o);
void texto(lv_obj_t* l, const std::string& s);  // lv_label_set_text solo si cambió
void texto(lv_obj_t* l, const char* s);
void color_texto(lv_obj_t* l, uint32_t rgb);    // solo si cambió
void color_fondo(lv_obj_t* o, uint32_t rgb);    // solo si cambió
void mostrar(lv_obj_t* o, bool visible);
void fijar_ancho(lv_obj_t* o, int w);           // solo si cambió
// Coloca la etiqueta (una línea) para que sus cifras queden centradas en la vertical cy.
void centrar_y(lv_obj_t* etiqueta, int cy);
// Alto entre el borde inferior de la línea y el pie de las cifras de la fuente (para alinear líneas base).
int bajo_cifras(const lv_font_t* ft);

// ---- Eventos ----
void al_pulsar(lv_obj_t* o, std::function<void()> f);    // LV_EVENT_CLICKED
void al_repetir(lv_obj_t* o, std::function<void()> f);   // toque corto; y, si se deja pulsado, cada 0,1 s
void al_mantener(lv_obj_t* o, std::function<void()> f);  // LV_EVENT_LONG_PRESSED (0,4 s por defecto en LVGL)

// ---- Botones ----
enum class Estilo { Primario, Secundario, Grano, Molido, Bebida, Error, Transparente };
// Botón redondeado (radio 16) con su texto centrado. Alto mínimo recomendado 92.
lv_obj_t* boton(lv_obj_t* padre, const char* txt, Estilo e, int x, int y, int w, int h, std::function<void()> accion,
                Fte f = F44);
lv_obj_t* boton_etiqueta(lv_obj_t* btn);          // la etiqueta del botón (para cambiar el texto con texto())
void boton_estilo(lv_obj_t* btn, Estilo e);        // cambia los colores del botón
// Botón redondo con un signo - o + dibujado con barras (sin depender de la fuente). d = diámetro.
lv_obj_t* boton_signo(lv_obj_t* padre, bool mas, int x, int y, int d, int radio, std::function<void()> accion);

// ---- Número grande con unidad ("17,0" + "g") ----
struct NumeroGrande {
  lv_obj_t* fila = nullptr;    // contenedor flex (centrado en su ancho)
  lv_obj_t* num = nullptr;     // etiqueta del número: texto(num, ...)
  lv_obj_t* unidad = nullptr;  // etiqueta de la unidad (puede ser nullptr)
};
// Fila de ancho `w` en (x, cy_centro): las cifras quedan centradas en la vertical cy. unidad "" = sin unidad.
NumeroGrande numero_grande(lv_obj_t* padre, Fte fnum, Fte funi, uint32_t color, const char* unidad, int x, int cy,
                           int w);

// ---- Paso: [-]  valor  [+] ----
struct PasoValor {
  lv_obj_t *menos = nullptr, *valor = nullptr, *mas = nullptr;
};
// Fila de ancho `w` con botones redondos de diámetro d y el valor en medio; (x, y) es la esquina de la fila.
PasoValor paso_valor(lv_obj_t* padre, int x, int y, int w, int d, Fte fvalor, uint32_t color_valor,
                     std::function<void()> menos, std::function<void()> mas);

// Función de suavizado (0..1 -> 0..1) para animaciones manuales.
float suave(float p);

}  // namespace espresso::ui
