# Espresso Dot Screen

**Espresso con báscula Timemore Dot: una pantalla táctil que guía cada café, al gramo.**

[Web del proyecto](https://mgbernal.github.io/espresso-dot-screen/) ·
[Simulador para probarlo en el navegador](https://mgbernal.github.io/espresso-dot-screen/simulador/) ·
[Instalar el firmware](https://mgbernal.github.io/espresso-dot-screen/#instalar)

[![Simulador: la pantalla, una cafetera dibujada con la báscula en la bandeja y la web del móvil](docs/img/simulador.jpg)](https://mgbernal.github.io/espresso-dot-screen/simulador/)

Firmware de ESPHome para una pantalla táctil Waveshare ESP32-P4 que se pone al lado de la cafetera y lee la
báscula **Timemore Black Mirror Dot** por Bluetooth. Va indicando cada paso del espresso (grano, molido, taza,
extracción), avisa de cuándo cortar y, según cómo haya salido el café, propone qué cambiar en el siguiente. También
guarda la receta de cada café.

La web del proyecto, con una demo, un simulador para hacer un café de prueba (pantalla, móvil y cafetera) y el
instalador para el navegador, está en [`docs/`](docs/) y se publica con GitHub Pages.

> No controla ni la cafetera ni el molino: se usan igual que siempre y la pantalla solo avisa. Vale con cualquier
> cafetera de espresso. Los textos de la pantalla están en español.

---

## Qué hace

- Paso a paso: dosis y proporción, pesar el grano, pesar lo molido (y ver cuánto se ha quedado en el molino), poner
  la taza (se tara sola) y la extracción con gramos, segundos, caudal y la curva en directo.
- Avisa con **STOP** un poco antes de llegar al peso. Ese margen lo ajusta con cada tiro.
- Al acabar dice si el tiro ha salido en tiempo, rápido o lento. Se marca si estaba ácido, rico o amargo y propone
  qué tocar.
- Guarda cada café con su receta y su fecha de tueste, cuenta los días que lleva tostado y avisa cuando está en su
  mejor momento. Con los tiros va afinando la molienda que sugiere.
- Ayuda a calibrar el molino y luego indica cuántas marcas mover el dial.
- Avisos: báscula desconectada, taza no detectada, toca limpiar el grupo, temperatura distinta a la del último
  tiro, quitar el portafiltro y café pasado de fecha.
- Arranca sola al poner el vasito del molino sobre la báscula (aprende lo que pesa).
- Pitidos por el altavoz de la placa. El micrófono de momento solo mide el sonido; la idea es usarlo más adelante
  para reconocer la bomba, el vaporizador o el molino.
- Desde el móvil (`http://<ip-de-la-placa>/cafe`) se ven y se editan los cafés y los tiros. En la pantalla hay un QR
  para abrirlo.
- Home Assistant (opcional): datos del último tiro, panel, historial completo en CSV y avisos al móvil. Ver
  [`casa/LEEME.md`](casa/LEEME.md).
- Sin Wi-Fi funciona igual: la báscula va directa a la placa por Bluetooth.

## Cómo se conecta

```mermaid
flowchart LR
  subgraph barra["En la barra"]
    Molino["Molinillo"]
    Cafetera["Cafetera de espresso"]
    Dot["Báscula Timemore Dot"]
  end
  Molino -. "se usa como siempre" .-> Dot
  Cafetera -. "se usa como siempre" .-> Dot
  Dot -- "Bluetooth" --> P4["Pantalla Waveshare ESP32-P4<br/>firmware ESPHome"]
  P4 -- "Wi-Fi" --> Router(("Wi-Fi de casa"))
  Router --> Movil["Móvil<br/>http://ip-de-la-placa/cafe"]
  Router -. "opcional" .-> HA["Home Assistant"]
  HA -. "opcional" .-> Hoja["Hoja de Google con los tiros"]
```

La pantalla no toca ni la cafetera ni el molino: solo lee la báscula y avisa. El Bluetooth y el Wi-Fi los pone el
ESP32-C6 que va dentro de la placa (ESP-Hosted). El móvil y Home Assistant son opcionales.

## Qué necesitas

| Pieza | Modelo | Notas |
|---|---|---|
| Placa con pantalla | **Waveshare ESP32-P4-WIFI6-Touch-LCD-4B** (caja 86, 720×720) | Pantalla ST7703 por MIPI-DSI, táctil GT911, Wi-Fi y Bluetooth en un ESP32-C6 (ESP-Hosted), audio ES8311 con amplificador y micrófonos ES7210. [Wiki](https://www.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-4B) |
| Báscula | **Timemore Black Mirror Dot** | Por Bluetooth: peso, caudal, tiempo, batería y tara. La placa la encuentra sola. |
| Cafetera | Cualquier cafetera de espresso | Se usa igual que siempre. |
| Molino | Cualquiera, mejor con números en el dial | Para los consejos de molienda. Probado con un Eureka Mignon Zero. |
| Altavoz | Uno pequeño en el conector de la placa | Opcional, para los pitidos. |
| Cable | USB-C de datos | Para grabar la placa la primera vez. |

Pendiente: un enchufe inteligente (ESP-NOW) para que el molino se pare solo al llegar al peso.

### ⚠️ Hay dos firmwares, según la versión del chip

Las placas ESP32-P4 llevan un chip **anterior a v3** (v1.x, las primeras) o uno **v3.x**, y cada uno necesita su
firmware. Para saber cuál tienes, conecta la placa por USB y mira lo que escribe al arrancar: `chip revision: v1.3`
es **pre-v3**; `v3.x` es **v3**. Si no lo sabes, prueba pre-v3: si la placa se reinicia sin parar, graba el v3. No
se estropea nada.

Al compilar se elige con `P4_PRE_V3` (`true` para pre-v3, `false` para v3).

### Pantalla negra

Algunos lotes recientes de Waveshare llevan otro controlador de pantalla (JD9365 en vez de ST7703). Si la placa
arranca pero la pantalla se queda negra, es por eso: cambia `model:` en el bloque `display:` de `timemore-poc.yaml` y
compila.

## Instalar sin compilar

1. Abre la web del proyecto con **Chrome o Edge** en un ordenador.
2. Conecta la placa por USB-C.
3. Pulsa el botón de **tu versión de chip** (pre-v3 o v3), elige el puerto y espera a que termine.
4. Al acabar, el instalador te deja **poner tu Wi-Fi**. También puedes hacerlo más tarde: conéctate a la red
   `timemore-poc` que crea la placa.
5. Enciende la báscula Dot cerca de la placa: se conecta sola y aparece la pantalla «Dosis».

Si prefieres grabarlo a mano, los `.bin` están en [`docs/firmware/`](docs/firmware/) con
[web.esphome.io](https://web.esphome.io) o con `esptool`:

```bash
esptool.py --chip esp32p4 write_flash 0x0 timemore-poc-pre-v3.factory.bin
```

## Compilar tú mismo

### Requisitos

- **Python 3.11 o superior**.
- **ESPHome 2026.10.2, justo esa versión.** ⚠️ Con la 2026.11 o posteriores el Bluetooth de esta placa deja de
  funcionar (cambian a ESP-Hosted 3.x y el C6 de la placa usa la 2.x).
- Unos **10 GB libres** y conexión a Internet. La primera vez tarda unos 15 minutos porque descarga todas las
  herramientas; después, 1-3 minutos.
- Mejor en Linux o macOS. En Windows, con WSL.
- `g++` con C++17 si quieres pasar los tests.

```bash
python3 -m venv venv
source venv/bin/activate
pip install esphome==2026.10.2
```

### Compilar

```bash
# Chip anterior a v3 (v1.x):
esphome -s P4_PRE_V3 true compile timemore-poc.yaml
# Chip v3.x:
esphome -s P4_PRE_V3 false compile timemore-poc.yaml
```

Salen dos ficheros en `.esphome/build/timemore-poc/build/`: `firmware.factory.bin` para la primera grabación por USB
y `firmware.ota.bin` para actualizar después por Wi-Fi.

### Grabar

```bash
# Primera vez, por USB (cambia el puerto: /dev/ttyACM0, COM5...):
esphome -s P4_PRE_V3 true upload timemore-poc.yaml --device /dev/ttyACM0
# Después, por Wi-Fi:
esphome -s P4_PRE_V3 true upload timemore-poc.yaml --device <ip-de-la-placa>
```

`esphome run` hace las dos cosas y además enseña lo que va escribiendo la placa.

`herramientas/remoto.py` también graba un `.ota.bin` y enseña el registro por Wi-Fi.

### Compilar en otro ordenador por SSH (opcional)

`compilar.sh` manda el código a un servidor Linux, pasa los tests, compila y trae los `.bin` a `firmware/`. Necesita
el nombre del servidor en `HOST` y, en el servidor, ESPHome 2026.10.2 en `~/esphome-timemore/venv`:

```bash
HOST=mi-servidor ./compilar.sh pre-v3 v3
```

### Tests

Prueban la lógica (pasos, báscula, recetas, calibración...) en el ordenador, sin la placa:

```bash
for t in tests/test_*.cpp; do g++ -std=c++17 -Wall -Icomponents -o /tmp/t $t components/espresso/core/*.cpp && /tmp/t || break; done
python3 -m unittest discover tests/casa
```

## Configuración y secretos

**El firmware no lleva ninguna contraseña.** El Wi-Fi se pone en la placa (desde el instalador o la red
`timemore-poc`) y se queda guardado en ella. Por eso el mismo `.bin` sirve para todo el mundo.

Si prefieres meter el Wi-Fi en el firmware o proteger la placa con contraseñas:

1. Copia `secrets.example.yaml` a `secrets.yaml` y rellénalo. `secrets.yaml` está en `.gitignore`: **no lo subas**.
2. En `timemore-poc.yaml` usa los valores con `!secret`, por ejemplo:

   ```yaml
   wifi:
     ssid: !secret wifi_ssid
     password: !secret wifi_password
   api:
     encryption:
       key: !secret api_key
   ota:
     - platform: esphome
       password: !secret ota_password
   ```

Ojo: la web de la placa **no tiene contraseña**. Cualquiera conectado a tu Wi-Fi puede ver y cambiar los cafés. Si
no te fías de tu red, añade `auth:` en `paquetes/web.yaml`.

## Uso

```mermaid
flowchart TD
  A["1 · Receta: café, dosis y proporción"] -->|"vasito del molino en la báscula"| B["2 · Grano: pesar hasta «En su punto»"]
  B -->|"quitar el vasito"| C["3 · Al molino: número del dial y cuánto girar"]
  C -->|"moler y volver a poner el vasito"| D["4 · Molido: lo que entró y lo que se quedó en el molino"]
  D -->|"repartir, prensar y poner la taza"| E["5 · Taza: se tara sola"]
  E -->|"arrancar la bomba"| F["6 · Extracción: gramos, segundos y curva"]
  F -->|"STOP: parar la bomba"| G["7 · Resultado: en tiempo, rápido o lento"]
  G -->|"cata: ácido, rico o amargo"| H["Consejo para el siguiente"]
  H -.->|"el dial corregido"| C
```

| | | | |
|:--:|:--:|:--:|:--:|
| ![Receta](docs/img/pantalla-1-receta.png) | ![Grano](docs/img/pantalla-2-grano.png) | ![Al molino](docs/img/pantalla-3-molino.png) | ![Molido](docs/img/pantalla-4-molido.png) |
| **Receta**: café, dosis y proporción | **Grano**: cuánto falta | **Al molino**: dónde dejar el dial | **Molido**: lo que se queda en el molino |
| ![Taza](docs/img/pantalla-5-taza.png) | ![Extracción](docs/img/pantalla-6-extraccion.png) | ![STOP](docs/img/pantalla-7-stop.png) | ![Resultado](docs/img/pantalla-8-resultado.png) |
| **Taza**: lista para arrancar | **Extracción**: curva y aviso de STOP | **STOP**: parar la bomba | **Resultado**: veredicto y cata |

1. **Dosis**: elige el café y ajusta dosis y proporción. Pulsa «Pesar el grano» o pon el vasito del molino en la
   báscula: empieza solo.
2. **Grano**: echa café hasta que ponga «En su punto». Quita el vasito, muele y vuelve a ponerlo.
3. **Molido**: te dice cuánto ha entrado y cuánto se ha quedado en el molino.
4. **Pon la taza**: reparte, prensa y purga. Al poner la taza se tara sola. Arranca la cafetera.
5. **Extracción**: el tiempo cuenta desde la primera gota. Para la cafetera cuando salga **STOP**.
6. **Resultado**: di cómo sabe (Ácido · Rico · Amargo) y te dará un consejo para el siguiente.

Para editar cafés desde el móvil, toca el QR de la pantalla o abre `http://<ip-de-la-placa>/cafe`.

<p align="center"><img src="docs/img/movil.jpg" width="300" alt="Web del móvil: los cafés con su perfil de sabor, receta y días de tueste"></p>

Las capturas salen del [simulador](https://mgbernal.github.io/espresso-dot-screen/simulador/), que copia las
pantallas del firmware. Para rehacerlas basta con abrirlo y hacer un café.

## Estructura

| Carpeta / fichero | Qué es |
|---|---|
| `timemore-poc.yaml` | Configuración principal de ESPHome (placa, pantalla, Bluetooth, Wi-Fi). |
| `paquetes/` | Audio (altavoz + micro), fuentes, sensores para Home Assistant y web. |
| `components/timemore_dot/` | Conexión con la báscula Timemore Dot por Bluetooth. |
| `components/espresso/` | La aplicación: lógica (`core/`), pantallas (`ui/`, LVGL en C++) y web del móvil (`web/`). |
| `components/duplex_i2s/` | Altavoz y micrófono funcionando a la vez, y el análisis del sonido. |
| `casa/` | Paquete de Home Assistant: historial, panel y avisos. |
| `tests/` | Tests de la lógica en C++ y Python. |
| `herramientas/remoto.py` | Registro y grabación por Wi-Fi. |
| `herramientas/web_simulador.py` | Rehace la página del móvil del simulador a partir de la web real. |
| `actualizar-c6.yaml` | Firmware de un solo uso para actualizar el ESP32-C6 a ESP-Hosted 2.12.13. |
| `docs/` | Web del proyecto con la demo, el simulador (`docs/simulador/`) y el instalador (GitHub Pages), y notas técnicas. |

## Problemas frecuentes

**No encuentra la báscula.**
Primero cierra la app de Timemore en el móvil (si está conectada, la báscula no habla con nadie más) y apaga y
enciende la Dot. Si sigue sin ir: comprueba que compilaste con **ESPHome 2026.10.2** y que el ESP32-C6 de la placa
tiene **ESP-Hosted 2.12.13**. Para actualizarlo, descarga [`network_adapter_esp32c6.bin` 2.12.13](https://esphome.github.io/esp-hosted-firmware/v2.12.13/network_adapter_esp32c6.bin),
guárdalo como `c6-2.12.13.bin` junto a `actualizar-c6.yaml`, compila y graba ese YAML una vez (a los 20 s
actualiza el C6 solo) y vuelve a grabar `timemore-poc`.

**Después de grabar no arranca o se reinicia sin parar.**
Casi siempre es el firmware de la otra versión de chip: graba el otro (pre-v3 ↔ v3).

**Pantalla negra.** Mira [Pantalla negra](#pantalla-negra).

**El navegador no ve la placa.**
Usa Chrome o Edge en un ordenador (Firefox y Safari no pueden) y un cable USB **de datos** (algunos solo cargan). Si
aun así no aparece, mantén pulsado BOOT al conectarla. En Windows puede hacer falta el driver USB de Waveshare.

**No suena.** Mira que el altavoz esté conectado y sube el volumen en la pantalla «Dosis».

**El micrófono no oye nada** («Oído nivel» siempre muy bajo): sube `mic_gain` en `paquetes/audio.yaml`.

**La primera compilación falla a medias.** Suele ser la descarga de herramientas: vuelve a lanzarla y mira que haya
espacio libre.

**No sé la IP de la placa.** Sale en la pantalla «Editar en el móvil», en tu router o en Home Assistant.

## Créditos

Proyecto personal hecho con ESPHome, LVGL 9 y la tipografía Barlow Condensed (Google Fonts). Programado con ayuda de Claude.

## Licencia

MIT: se puede usar, copiar y modificar libremente, también en otros proyectos. El texto completo está en [`LICENSE`](LICENSE).
