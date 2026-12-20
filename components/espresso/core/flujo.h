// Flujo del espresso: máquina de pasos, detección con la báscula, STOP, resultado, calibración y alta.
// C++17 puro, sin ESPHome ni LVGL. Un solo hilo: llamar a todo desde el mismo bucle.
//
// Uso desde el componente:
//   - cada trama de la Dot:  flujo.peso(gramos, millis());
//   - cada vuelta del loop:  flujo.tick(millis());
//   - si la Dot se pierde:   flujo.sin_tramas(ms_sin_tramas);
//   - tras cada cambio:      if (flujo.sacar_tara()) dot->tare();
//                            while (flujo.hay_evento()) altavoz.reproducir(flujo.sacar_evento());
//   - la UI pinta flujo.vista() y llama a los métodos de acción de abajo.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>

#include "aprende.h"
#include "calibracion.h"
#include "consejo.h"
#include "cuaderno.h"
#include "evento.h"
#include "huella.h"
#include "modelo.h"
#include "stop.h"

namespace espresso {

enum class Paso : uint8_t {
  Dosis, Grano, Molido, Taza, Extraccion, Resultado, Lavado,
  CalInicio, CalCero, CalGiro, CalPurga, CalFin,
  AltaTueste, AltaSage, Cafes, EditarCafe, Movil, Sonidos, Bascula
};

// Umbrales de detección (ajustar en la placa).
struct Umbrales {
  float puesto_g = 20;     // salto de peso estable que cuenta como recipiente/taza puesto
  float estable_s = 0.5f;  // tiempo que el peso debe estar quieto
  float gota_g = 0.3f;     // subida sobre la tara que cuenta como primera gota
  float retirado_g = 2;    // por debajo de esto durante estable_s = recipiente retirado
  float fin_caudal = 0.1f; // g/s por debajo de los que el chorro ha terminado
  float fin_s = 2;         // durante cuántos segundos
  float manual_s = 8;      // sin detección en este tiempo aparece el botón manual
  float perdida_s = 3;     // sin tramas este tiempo = báscula perdida
  float molido_min_g = 2;  // por debajo de esto "Ya está puesto" en Molido no vale (no hay café molido)
  float objetivo_min_g = 10;  // con un objetivo menor el STOP no aprende margen
  float raro_g = 8;        // un final a más de esto del objetivo no enseña al STOP (prueba, taza movida, despiste)
  float raro_s = 8;        // ni un tiro más corto que esto
  float inerte_s = 3;      // Extracción: chorro parado (< fin_caudal) este tiempo = aparece "Terminar" a mano
  float extra_s = 10;      // Extracción: o dMax + esto sin terminar
  float chorro_caudal = 1; // g/s desde los que el goteo del principio ya es chorro (fin de la preinfusión)
  float objetivo_tol_g = 0.2f;  // a menos de esto del objetivo cuenta como alcanzado
  float vasito_tol_g = 4;  // Dosis: un salto quieto a menos de esto del peso del vasito del molino lo arranca solo
  float vasito_max_g = 400;  // un «recipiente» más pesado que esto no se aprende como vasito
  float porta_s = 4;       // Resultado: a los cuántos segundos pita el recordatorio de quitar el portafiltro
};

// Qué ajusta `ajusta()` en el café que se está editando.
enum class Campo : uint8_t { Dosis, Ratio, Diana, Temp, Dial, Dias };

class Flujo {
 public:
  static constexpr int CURVA_MAX = 600;  // ~60 s a 10 Hz
  static constexpr int CAL_MAX = Calibracion::MAX;

  struct CafeVista {
    std::string nombre;
    std::string detalle;  // "17,0 g · 1:2,2 · 20–25 s · 94 °C · 12 d"
    bool activo = false;  // es el café en uso
    bool puede_borrar = false;
    bool reciente = false;  // aún reposando (nota en ámbar)
    Momento momento = Momento::SinFecha;  // del café según su fecha de tueste
  };
  struct Cifra {
    std::string valor, nombre;
  };

  // Todo lo que la UI necesita para pintar cualquier pantalla. Solo se rellenan los campos de la
  // pantalla actual; el resto queda en su valor por defecto.
  struct Vista {
    // ---- Común a todas las pantallas ----
    Paso paso = Paso::Dosis;       // pantalla actual
    uint32_t cambio_n = 0;         // sube en cada cambio de pantalla (para animar la transición)
    float seg_en_paso = 0;         // segundos desde que se entró en la pantalla
    bool hay_volver = false;       // mostrar flecha ‹ y aceptar deslizar a la derecha (-> volver())
    bool mano_visible = false;     // mostrar el botón manual (tras manual_s sin detección)
    std::string mano_txt;          // texto del botón manual; al pulsarlo llamar a mano()
    bool perdida = false;          // sin tramas de la Dot: pintar la pantalla de aviso
    bool perdida_en_tiro = false;  // la pérdida es en plena extracción (A2); si no, es la espera (A1)
    std::string perdida_titulo, perdida_l1, perdida_l2;  // textos de la pantalla de pérdida
    std::string perdida_boton;     // "Terminar" (llama a terminar()) o vacío si no hay botón
    bool bascula = false;          // la Dot está conectada y mandando peso (sin ella, empezar() no hace nada)
    bool bateria_baja = false;     // batería de la Dot <= 10 %
    int bateria_pct = -1;          // batería de la Dot, -1 = desconocida

    // ---- Dosis ----
    std::string cafe_nombre;       // café en uso
    std::string dot_txt;           // "Dot al 8 %", "Recién tostado: reposa N días" o "Tostado hace N días"
    uint32_t dot_color = 0;        // color RGB (0xRRGGBB) de dot_txt
    int dias_tueste = -1;          // días desde el tueste del café en uso, -1 = sin hora o sin fecha
    float dosis = 0;               // g de café a moler (la que se muestra)
    float ratio = 0;               // ratio 1:R del café en uso
    float meta_g = 0;              // g en taza = dosis x ratio
    float pct_dosis = 0;           // 0..100: parte de la barra que ocupa la dosis (100 / (1 + ratio))
    std::string dosis_txt;         // "17,0"
    std::string meta_txt;          // "37"
    std::string ratio_txt;         // "1:2,2" ("1:2" si es entero)
    std::string guardar_txt;       // "Guardar" si la dosis cambió, si no "17,0 g"
    bool dosis_cambiada = false;   // la dosis mostrada difiere de la guardada

    // ---- Pesaje (Grano, Molido) y comunes con Extraccion ----
    std::string titulo;            // "Café en grano" / "Café molido" / "Extracción" (con "Tiro N · " en calibración)
    float peso = 0;                // g que marca la báscula (0 si < 0,1 o negativo); en Extraccion, g en la taza
    std::string peso_txt;          // peso con coma decimal
    float objetivo = 0;            // g objetivo: dosis (Grano), g que entraron (Molido), g en taza (Extraccion)
    std::string objetivo_txt;      // "Objetivo 17,0 g" / "Entraron 16,8 g" / "17,0 g" (al molino)
    std::string estado;            // "Pon el recipiente", "Faltan 3,2 g", "En su punto", "Sobran 0,6 g", ...
    std::string pista;             // "Retíralo para seguir" cuando está listo, si no vacío
    float nivel = 0;               // 0..1,01: altura del montón (peso / objetivo)
    float aguja = 0;               // -1..1: falta de g hasta el objetivo, recortada (aguja fina)
    bool recipiente_puesto = false;  // el recipiente ya está en la báscula y tarado
    bool en_su_punto = false;      // peso dentro de ±0,25 g del objetivo y quieto
    bool sobra = false;            // se ha pasado más de 0,25 g
    bool ajuste_fino = false;      // a menos de 1 g del objetivo (mostrar la aguja)
    uint32_t color = 0;            // color de acento: grano 0xC8E06A, molido 0x7CC7FF, error 0xFF7A66

    // ---- Al molino (Molido antes de volver a poner el recipiente; también usa titulo y objetivo_txt) ----
    bool al_molino = false;        // mostrar el dial en vez del peso
    float dial = 0, dial_ant = -1; // el de la receta y el del último café (-1 = no se sabe)
    int dial_vuelta = 0;           // vuelta de la ventanita roja
    std::string dial_num_txt;      // "14,5"
    int dial_lado = 0;             // 1 = girar a la derecha, -1 = a la izquierda, 0 = no girar
    std::string dial_giro_txt;     // "1,5 números a la derecha" / "No lo toques"
    std::string dial_nota;         // "Estaba en 1 · 16,0 · más fino, moliendo"

    // ---- Taza ----
    std::string taza_titulo;       // "Pon la taza" / "Lista, pulsa Manual" / "Ya cae"
    std::string taza_pista;        // texto pequeño bajo el título
    bool taza_puesta = false;      // taza detectada y tarada (marca de visto)
    bool taza_cae = false;         // primera gota detectada
    std::string temp_txt;          // "Sage a 94 °C" (temperatura de la receta, para comprobarla antes de extraer)
    bool temp_cambia = false;      // distinta de la del último tiro: pintar en ámbar
    std::string temp_antes_txt;    // "Estaba a 92 °C: cámbiala" (vacío si no cambia)

    // ---- Extracción (también usa titulo, peso, objetivo) ----
    float t_s = 0;                 // s desde la primera gota
    std::string t_txt;             // t_s redondeado, "13"
    float caudal = 0;              // g/s reciente
    std::string caudal_txt;        // "Desde la primera gota" (t < 3 s) o "1,5 g/s"
    float stop_en_s = -1;          // s hasta el aviso de STOP, suavizados; -1 si no se puede prever (goteando)
    std::string faltan_txt;        // "7 s" (para "STOP en 7 s")
    float stop_sube = 0;           // 0..1: cuánto ha subido la pantalla ámbar (últimos 3 s)
    bool stop_activo = false;      // el STOP ya sonó: pantalla completa "STOP"
    int diana_min = 0, diana_max = 0;  // diana del café en uso, s
    std::string diana_txt;         // "20–25 s"
    float prevision_t = -1;        // s totales previstos hasta el STOP (t_s + stop_en_s), -1 desconocido
    float eje_s = 30;              // s que abarca la gráfica: solo crece, y por el tiempo del tiro, nunca por la previsión
    int curva_n = 0;               // número de muestras válidas en curva[]
    Muestra curva[CURVA_MAX];      // (t, peso) a 10 Hz, de la más antigua a la más nueva; persiste en Resultado
    std::string ratio_vivo_txt;    // proporción real en la taza: "1:1,6" (vacío hasta que cae algo)
    std::string meta_ratio_txt;    // "36 g · 1:2" (objetivo en g y proporción de la receta)
    bool objetivo_ok = false;      // ya hay en la taza el peso objetivo (menos objetivo_tol_g)
    std::string fin_txt;           // tras el STOP: "Faltan 1,2 g" o "Objetivo alcanzado"
    bool goteando = false;         // tras la primera gota, aún no hay chorro (preinfusión)
    float goteo_s = -1;            // s que duró el goteo hasta el chorro; -1 = aún no / no hubo chorro
    std::string goteo_txt;         // Resultado: "Goteo 6 s" (vacío si fue menos de 1 s o no se supo)
    int ref_n = 0;                 // puntos de la curva del mejor tiro de este café (0 = no hay)
    Muestra ref[Huella::N];        // (t, peso) del mejor tiro, cada Huella::PASO_S

    // ---- Resultado ----
    std::string veredicto;         // "En la diana" / "Rápido" / "Lento"
    bool veredicto_ok = false;     // en la diana
    uint32_t veredicto_color = 0;  // 0xC8E06A si ok, 0xFF7A66 si no
    Cifra cifras[4];               // café (g), taza (g), ratio, segundos
    bool pregunta_sabor = false;   // aún no eligió sabor: mostrar Ácido · Rico · Amargo · Saltar
    std::string consejo_txt;       // "¿Cómo sabe?" hasta elegir; luego el consejo
    bool consejo_cambia = false;   // el consejo cambia la receta: ofrecer aplicar_consejo() además de terminar()
    std::string margen_txt;        // "STOP avisará 1,0 s antes"; tras elegir sabor, el porqué del consejo
    float margen = 0;              // anticipación del STOP vigente, s
    float final_g = 0;             // g finales en la taza
    float t_fin = 0;               // segundos del tiro
    bool portafiltro = false;      // recordar quitar el portafiltro (hasta elegir sabor o terminar)

    // ---- Lavado ----
    std::string lavado_txt;        // "Llevas 100 tiros desde el último lavado."

    // ---- Calibración (CalCero, CalGiro, CalFin) ----
    int cero = 0;                  // CalCero: paso 0..2 (se muestra "k de 3" en cal_paso)
    std::string cal_paso;          // "1 de 3" (CalCero) o "Tiro 2: 18 s" (CalGiro)
    std::string giro_titulo;       // título grande de la pantalla de giro
    std::string giro_pista;        // texto bajo el título (puede llevar '\n')
    std::string giro_boton;        // texto del botón (llama a siguiente())
    float giro_g = 0;              // +0,5/+0,25 a la derecha (más fino), negativo a la izquierda, 0 = ninguno
    bool giro_nula = false;        // el tiro no cuenta (dosis distinta): oculta el motor/flecha
    bool cal_alta = false;         // la calibración es el alta de un café nuevo
    int cal_n = 0;                 // tiros válidos de la calibración
    float cal_t[CAL_MAX] = {};     // segundos de cada tiro válido
    std::string cal_resumen;       // CalFin: "Diana en 3 tiros\nMedio número cambia unos 3 s"
    std::string cal_fin_titulo;    // "Café guardado" / "Molino calibrado"
    std::string cal_fin_pista;     // "El nombre y la fecha, desde el móvil" / "Repítelo cuando cambies de café"
    std::string cal_fin_boton;     // "Listo" / "Terminar"
    std::string alta_receta;       // CalFin (alta): "17,0 g · 1:2,2 · 20–25 s · 94 °C"
    float edit_dial = 0;           // CalFin (alta): dial apuntado (ajustar con ajusta(Campo::Dial, +-1))
    std::string edit_dial_txt;     // "1 · 14,5"

    // ---- Lista de cafés (Cafes) ----
    int cafes_n = 0;               // número de cafés
    CafeVista cafes[Cafes::MAX];   // uno por café, en orden

    // ---- Editar café (EditarCafe, AltaTueste, AltaSage, CalFin alta): el café `edit_idx` ----
    int edit_idx = 0;              // índice del café que se edita
    std::string edit_nombre;
    Tueste edit_tueste = Tueste::Medio;
    std::string edit_dosis_txt;    // "17,0"
    std::string edit_ratio_txt;    // "1:2,2" ("1:2,0" si es entero)
    std::string edit_diana_txt;    // "20–25"
    std::string edit_temp_txt;     // "94 °C"
    int edit_temp = 0;             // 94
    std::string edit_dias_txt;     // "12 d" o "—"
    std::string alta_recetas[3];   // AltaTueste: "1:2,2 · 20–25 s · 94 °C" para Claro, Medio, Oscuro
    std::string alta_pista;        // AltaSage: pista bajo la temperatura
  };

  explicit Flujo(Cafes& cafes, Umbrales u = Umbrales());

  // ---- Entradas de datos ----
  void peso(float g, uint32_t ms);    // una trama de la Dot (g brutos, ms = cuándo llegó; puede ser algo anterior al último tick)
  void sin_tramas(uint32_t ms);       // la Dot no manda tramas desde hace `ms` milisegundos
  void tick(uint32_t ms);             // paso del tiempo (reloj monótono); llamar en cada vuelta del loop
  void bateria(int pct);              // batería de la Dot en %, -1 si no se sabe
  void hoy(int32_t dia);              // día actual (días desde 1970); -1 si no hay hora de red

  // ---- Salidas hacia el hardware ----
  bool sacar_tara();                  // true una vez cuando hay que mandar tara a la Dot
  bool hay_evento() const;
  Evento sacar_evento();              // siguiente sonido, en orden; llamar solo si hay_evento()

  // ---- Salidas hacia el cuaderno ----
  bool sacar_tiro(Tiro& out);         // true una vez por tiro terminado con peso final; sin num ni cuando
  bool sacar_sabor(SaborTiro& out);   // true una vez cuando se toca Ácido, Rico o Amargo en Resultado

  // ---- Acciones de la UI (todas seguras en cualquier pantalla: las que no aplican no hacen nada) ----
  void empezar();                     // Dosis: "Pesar el grano"; solo con la báscula conectada
  void mano();                        // botón manual (mano_txt): fuerza la detección pendiente
  void volver();                      // flecha ‹ o deslizar a la derecha
  void siguiente();                   // botón principal de CalCero, CalGiro, CalPurga, CalFin, AltaTueste
  void sabor(Sabor s);                // Resultado: ¿Cómo sabe?
  void terminar();                    // Resultado: "Terminar" (-> Dosis o Lavado); Extraccion con pérdida: "Terminar"
  void abrir(Paso p);                 // ir a Cafes, Movil, Sonidos, Bascula o CalInicio desde donde se pueda
  void tara();                        // Bascula («Solo pesar»): a cero lo que haya encima
  void corrige_tiro(const Tiro& t);   // la web corrige el último tiro: si es el de Resultado, el consejo lo tiene en cuenta
  void aplicar_consejo();             // Resultado: guarda el consejo en la receta de ese café y termina
  // Al molino
  void dial_uso(int cuartos);         // +-cuartos de número en el café en uso
  void dial_vuelta();                 // la vuelta siguiente: 0 a 4 y vuelve a empezar
  // Dosis
  void dosis_delta(int pasos);        // dosis +-0,5 g por paso (5..30), sin guardar
  void guardar_dosis();               // botón "Guardar"
  void ratio_delta(int pasos);        // ratio +-0,1 por paso (1..3); se guarda en el café en uso al momento
  void ratio_set(float r);            // idem con un valor (atajos 1:1,5 · 1:2 · 1:2,5 · 1:3)
  // Cafés
  bool puede_gestionar() const;       // Dosis, Tu café, Móvil o Resultado: la web puede tocar los cafés
  bool poner_en_uso(int i);           // la web elige café: no cambia de pantalla; false si no se puede o no existe
  void usar_cafe(int i);              // toque corto en Tu café
  bool eliminar_cafe(int i);          // false si es el último
  void editar(int i);                 // "Modificar": ir a EditarCafe del café i
  void cafe_modificado(int i);        // la web cambió el café i: recorta sus campos y pone al día lo que cuelga de él
  bool anadir_cafe(const Cafe& c);    // la web añade un café al final (recortado a sus rangos); false si ya hay 6
  void ajusta(Campo c, int pasos);    // +-pasos en el café editado (rangos del diseño)
  void fijar_dial(float d);           // apunta el dial del café editado
  void editar_tueste(Tueste t);       // EditarCafe: cambia solo el tueste (sin tocar la receta)
  void editar_listo();                // EditarCafe -> Cafes
  // Alta de café nuevo
  bool cafe_nuevo();                  // "Café nuevo" en Tu café; false si ya hay 6
  void alta_tueste(Tueste t);         // AltaTueste: elige tueste y carga su receta de partida
  void alta_luego();                  // AltaSage: "Ajustar luego" (receta de partida, sin tiros)
  void alta_calibrar();               // AltaSage: "Empezar los tiros"
  // Calibración del molino
  void cal_desde_cero();              // CalInicio: "Desde cero"
  void cal_afinar();                  // CalInicio: "Afinar"
  // Lavado
  void lavado_hecho();                // "Ya está lavado": contador a 0
  void lavado_luego();                // "Luego": vuelve a avisar 10 tiros después

  // ---- Estado ----
  Vista vista() const;                 // devuelve por valor (~5 KB en la pila: solo para tests)
  void vista(Vista& out) const;        // rellena `out` en su sitio: usar esta en el firmware
  Paso paso() const { return paso_; }
  float t() const { return t_fin_; }           // segundos del último tiro (desde la primera gota)
  float margen() const { return margen_; }     // anticipación del STOP vigente, s (persistir)
  uint16_t tiros() const { return tiros_; }    // tiros desde el último lavado (persistir)
  uint16_t lavar_cada() const { return lavar_cada_; }  // límite de tiros (persistir)
  void cargar(float antic_s, uint16_t tiros, uint16_t lavar_cada);  // restaurar lo persistido (anticipación en s)
  // Curva del mejor tiro del café (se dibuja detrás). nullptr = ninguna. Se copia.
  void referencia(const Huella* h);
  uint32_t referencia_num() const { return mejor_.num; }
  // La curva del último tiro terminado, ya resumida, con el número que le dio el cuaderno.
  Huella huella_tiro(uint32_t num) const;
  void set_tiros(uint16_t n) { tiros_ = n; cambios_++; }
  void set_lavar_cada(uint16_t n) { lavar_cada_ = n < 1 ? 1 : n; cambios_++; }
  void cargar_ult_dial(float d) { ult_dial_ = d; cambios_++; }  // dónde quedó el molino; -1 = no se sabe
  float ult_dial() const { return ult_dial_; }
  // Temperatura de la Sage del último tiro (°C, -1 = no se sabe): la de la receta se resalta si es distinta.
  void cargar_ult_temp(int t) { ult_temp_ = t; cambios_++; }
  int ult_temp() const { return ult_temp_; }
  // Peso del vasito del molino (g, 0 = aún no se sabe). Se aprende al pesar el grano y se persiste aparte.
  void cargar_vasito(float g) { vasito_ = std::isfinite(g) && g > 0 && g <= u_.vasito_max_g ? g : 0; }
  float vasito() const { return vasito_; }
  void cargar_s_num(float s) { s_num_ = s; cambios_++; }  // Cuaderno::s_por_numero del café del último tiro
  void cargar_previos(const Previos& p) { prev_ = p; cambios_++; }  // aprende.h: previos del último tiro
  // Lo que el loop aprende del cuaderno para los cafés (aprende.h); solo cuenta como cambio si es distinto
  struct Puntos {
    int n = 0;
    uint8_t id[Cafes::MAX] = {};
    Punto p[Cafes::MAX];
    bool operator==(const Puntos& o) const {
      for (int i = 0; i < n; i++)
        if (id[i] != o.id[i] || !(p[i] == o.p[i])) return false;
      return n == o.n;
    }
  };
  void cargar_puntos(const Puntos& p);
  void cargar_pista(const Pista& p);  // la del café en uso
  int cafe_editado() const { return edit_; }
  // Sube en cada cambio de estado (acciones, tramas de peso, hora, batería, pérdida). No cuenta el simple paso del tiempo
  // (seg_en_paso, botón manual por espera): quien pinte debe refrescar también cada ~100 ms.
  uint32_t cambios() const { return cambios_; }

 private:
  struct Mu {
    uint32_t ms;
    float w;
  };

  // utilidades
  void entrar(Paso p);
  void emite(Evento e);
  void pedir_tara();
  bool tara_hecha();
  bool detecta_recipiente();
  bool vuelta_sin_peso() const;  // Molido: volvió el recipiente y la báscula se puso a cero antes de poder leerlo
  bool estable(float& media) const;
  void actualiza_perdida();
  void marca_espera(bool on);
  void fin_molino();  // ya hay café molido: el molino está en el dial de la receta
  void llena_molino(Vista& v) const;
  void llena_ref(Vista& v, uint8_t cafe_id) const;
  Consejo consejo_tiro() const;
  const Cafe& cafe() const { return cafes_.at(cafes_.en_uso()); }
  float dosis_actual() const;
  Cafe& cafe_m();
  void llena_edit(Vista& v) const;
  void abandona_alta();
  void iniciar_cal(bool alta);
  // pasos
  void p_dosis();
  void p_grano();
  void p_molido();
  void p_taza();
  void p_extraccion();
  void p_bascula();
  void arranca_extraccion(uint32_t t0_ms);
  void fin_tiro(float final_g, float t_fin, bool aprender);
  void apunta_tiro();  // deja el tiro listo para sacar_tiro()
  bool retirado();
  // curva
  void curva_push(float t, float peso);
  bool media_t(float a, float b, float& out) const;
  void cuenta_atras(float t);  // lo que se enseña de la previsión, sin saltos; el STOP sale de resta_, sin suavizar
  void curva_vacia() { cur_n_ = 0; cur_i_ = 0; }

  Cafes& cafes_;
  Umbrales u_;
  Paso paso_ = Paso::Dosis;
  uint32_t cambio_n_ = 0, entrada_ms_ = 0, ahora_ = 0, trama_ms_ = 0, ult_peso_ms_ = 0, sin_tramas_ms_ = 0;
  bool hay_peso_ = false, perdida_ = false, bascula_ = false;
  // ventana de estabilidad
  Mu ven_[16];
  int ven_n_ = 0;
  float w_ = 0, neto_ = 0, off_ = 0, est_m_ = 0;
  bool est_ = false;
  // detección
  int fase_ = 0;
  bool ref_ok_ = false;
  float ref_ = 0, pico_ = 0, w_tara_ = 0;
  bool bajo_ = false;
  uint32_t bajo_ms_ = 0, tara_ms_ = 0;
  bool tara_req_ = false;
  float ult_dial_ = -1;
  int ult_temp_ = -1;
  float vasito_ = 0;     // g del vasito del molino (0 = no se sabe)
  float salto_ = 0;      // g del último salto que detecta_recipiente() dio por recipiente puesto
  bool auto_ = false;    // Grano arrancado solo desde Dosis al poner el vasito
  bool porta_ev_ = false;  // ya pitó el recordatorio del portafiltro en este Resultado
  float s_num_ = 0;
  Previos prev_;
  Puntos puntos_;
  Pista pista_;
  Punto punto_de(const Cafe& c) const;  // el de puntos_ o, si no está, el de su tueste
  bool dial_a_ciegas_ = false;  // calibrando desde cero: el número en que ha quedado el dial no lo sabe nadie
  float recip_ = 0;     // g del recipiente vacío (0 = no se pudo pesar): por si se pierde el cero al moler
  bool fuera_ = false;  // Molido: el recipiente ya se quitó de la báscula
  float grano_ = 0, molido_ = 0, ultimo_pos_ = 0;
  bool punto_ = false, molido_ev_ = false, listo_ = false;
  bool espera_on_ = false;
  uint32_t espera_desde_ = 0;
  // taza / extracción
  float base_ = 0;
  int gota_n_ = 0;
  uint32_t gota_ms_ = 0, t0_ms_ = 0, stop_ms_ = 0, pip_ms_ = 0, curva_ms_ = 0;
  float gota_w_ = 0, objetivo_ = 0, p_ext_ = 0, caudal_ = 0, resta_ = -1, fiable_ = 0, caudal_stop_ = 0;
  float t_chorro_ = -1;    // s en que el caudal pasó de chorro_caudal (fin del goteo); -1 = aún no
  float cuenta_ = -1, cuenta_t_ = 0;  // s que se enseñan hasta el STOP (-1 = no se enseña) y cuándo se calcularon
  int cuenta_n_ = 0;                  // ídem, en segundos enteros
  float ambar_ = 0, caudal_vis_ = 0, eje_ = 30;
  bool obj_ev_ = false;    // ya sonó el aviso de objetivo alcanzado
  Huella mejor_{};           // curva del mejor tiro del café en uso
  bool lento_on_ = false;  // el chorro lleva caudal < fin_caudal desde lento_ms_ (solo Extracción)
  uint32_t lento_ms_ = 0;
  bool stop_ = false, pip_[3] = {false, false, false}, acabado_ = false, perdida_aviso_ = false;
  // resultado
  float final_ = 0, t_fin_ = 0, margen_ = ANTIC_DEF, margen_tiro_ = ANTIC_DEF;  // anticipación del STOP, s
  bool raro_ = false;  // el último tiro se salió tanto que no cuenta para el margen
  Sabor sabor_ = Sabor::Saltar;
  int idx_tiro_ = 0;
  Cafe cafe_tiro_;                     // el café tal como era al terminar: Resultado no cambia si la web lo toca
  Tiro tiro_{};
  SaborTiro sabor_web_ = SaborTiro::SinMarcar;
  bool tiro_pend_ = false;
  bool hay_sabor_ = false;
  uint16_t tiros_ = 0, lavar_cada_ = 100;
  // dosis
  float dosis_ = 0;
  bool dosis_cambiada_ = false;
  // calibración y edición
  Calibracion cal_;
  bool cal_activa_ = false;
  int cero_ = 0, edit_ = 0, alta_n_ = 0;
  bool alta_pend_ = false;  // el café de edit_ se acaba de crear y aún no se ha guardado (alta en curso)
  uint32_t cambios_ = 0;
  int32_t hoy_ = -1;
  int bateria_ = -1;
  bool bat_aviso_ = false;
  // curva
  Muestra curva_[CURVA_MAX];
  int cur_n_ = 0, cur_i_ = 0;  // cur_i_ = índice de la más antigua
  // eventos
  static constexpr int COLA = 16;
  Evento cola_[COLA];
  int cola_i_ = 0, cola_n_ = 0;
};

}  // namespace espresso
