# UI del espresso: cómo añadir una pantalla

Lee solo esto y `../core/flujo.h`. LVGL 9.5 (ver `docs/notas-plataforma.md`), 720x720, todo en C++.

## Reglas
- Una pantalla = una clase `Pantalla` en su propio archivo `ui/p_algo.cpp` (dentro de `namespace espresso::ui`).
- `crear(raiz)` construye los objetos una vez; `actualizar(const Flujo::Vista& v)` solo pone datos.
  El gestor la llama a ~30 fps como mucho y **solo si cambió algo de la Vista** (hay una firma de todos sus campos,
  salvo `seg_en_paso`). Si tu pantalla se anima con el tiempo (`v.seg_en_paso`), devuelve `true` en `animando(v)`.
  `flujo.vista()` reconstruye todas las cadenas, así que el gestor solo la pide si `Flujo::cambios()` subió, si algo se
  anima o cada 100 ms (el tiempo corre solo): no dependas de que `actualizar` se llame más a menudo que eso.
- Si tu pantalla usa el deslizamiento a la derecha para algo propio (p. ej. cerrar una fila abierta, como `p_cafes.cpp`),
  sobrescribe `permite_volver_deslizando()` y devuelve `false` mientras tanto: el gestor no lo tomará como «volver».
- Usa los helpers que no repintan si no cambia nada: `texto()`, `color_texto()`, `color_fondo()`, `mostrar()`, `fijar_ancho()`.
- Los botones llaman a `flujo().xxx()` (es `Flujo&`, ver las acciones en flujo.h). Nunca guardes un `Vista` ni lo
  copies a la pila: pesa ~5 KB. Solo usa la `const Vista&` que recibes.
- Solo LVGL desde estas funciones (se ejecutan en el loop de ESPHome). Nada de hilos ni callbacks BLE.
- Todo lo que dibujes debe ser de los tipos declarados en la página oculta `piezas` del YAML: obj, label, button,
  line, arc, bar, slider, qrcode. Para otro tipo (canvas, chart...) añádelo allí o no compilará (`LV_USE_X`).
- Un archivo `.cpp` nuevo en `ui/` se compila solo: `__init__.py` genera su unidad `zz_ui_<nombre>.cpp`.
  (ESPHome no recorre subcarpetas.) No incluyas `.cpp` entre sí.

## Registrar la pantalla
En `ui.cpp`, en `crear_pantalla()` hay una línea por `Paso`. En tu bloque comentado de arriba declara la
fábrica (`Pantalla* nueva_grano();`), y cambia **solo tu línea**: `case Paso::Grano: return nueva_grano();`.
Al final de tu archivo: `Pantalla* nueva_grano() { return new PGrano(); }` (dentro de `espresso::ui`).
El gestor borra la pantalla (y sus objetos) al salir; los `std::function` de los botones se liberan solos.
Ejemplo completo: `p_dosis.cpp`. Marcador genérico: `p_generica.cpp`.

## Transición, flecha y gesto (ya hechos en ui.cpp)
La pantalla vieja se borra al momento y la nueva sube 18 px -> 0 en 0,28 s (ease-out por reloj, sin opacidad: la opacidad de un
nodo con hijos obliga a LVGL a dibujar en una capa de 720x720 por cuadro). Flecha ‹ arriba a la izquierda (92 px) y
deslizar a la derecha > 90 px llaman a `flujo().volver()` cuando `v.hay_volver`. La flecha está en `lv_layer_top()`:
deja libres los 92x92 px de arriba a la izquierda (el diseño pone los títulos en x = 112). Si tu pantalla tiene un
deslizador horizontal, ojo: arrastrarlo > 90 px a la derecha también cuenta como «volver» donde `hay_volver`.

## Colores (`col::`)
`FONDO 0x101014`, `SUPERFICIE 0x2A2A31`, `BLANCO`, `TEXTO2 0xD5D5DC`, `TEXTO3 0xA9A9B3`, `GRANO 0xC8E06A` (grano y dosis),
`BEBIDA 0xFFB23E` (bebida y STOP), `MOLIDO 0x7CC7FF` (molido y selección), `ERROR 0xFF7A66`, `PISTA 0x4A4A54`
(pista del deslizador), `TEXTO_OSCURO 0x101014` (texto sobre botones claros). Convierte con `c(rgb)`.

## Fuentes (Barlow Condensed 600) — `enum Fte`, `fnt(F44)`, `px(F44)`
- Texto con glifos españoles completos: `F36 F38 F40 F44 F48 F52 F56 F62 F64 F72 F76 F88`.
- Letras y cifras (títulos grandes): `F104 F116`.
- Solo cifras y unidades (`0-9 , . - – : + g s ° C`, y espacio): `F80 F120 F184 F208 F260 F300 F320`; `F300` añade «STOP».
  No pintes texto normal con ellas: faltarían glifos.
- Si necesitas otro tamaño: añádelo en `paquetes/fuentes.yaml`, al enum `Fte` (antes de `F_N`, y en `PX[]` de
  piezas.cpp) y a `FUENTES` de `__init__.py` y al bloque `espresso:` de `timemore-poc.yaml`.
- Los números del diseño van con `letter-spacing` negativo: `lv_obj_set_style_text_letter_space(l, -4, 0)` si hace falta.

## Piezas (`piezas.h`)
- `contenedor(padre, x, y, w, h, fondo, radio)`: sin estilo del tema, sin scroll, recorta a sus hijos en recto (no por las esquinas).
  `clip_corner` es carísimo (capas aparte): solo lo usan la taza y una fila de Cafés mientras se desliza.
- `etiqueta(padre, F44, color, "texto", x, y, ancho, alineación)`: una línea, no recibe toques.
- `boton(padre, "texto", Estilo::Primario|Secundario|Grano|Molido|Bebida|Error|Transparente, x, y, w, h, accion, fuente)`;
  `boton_etiqueta(b)` es su texto; `boton_estilo(b, e)` cambia colores; `boton_signo(padre, mas, x, y, d, radio, accion)` dibuja − o +.
- `numero_grande(padre, F184, F56, color, "g", x, cy, w)`: fila centrada con número y unidad (misma línea base); `.num` = etiqueta.
- `paso_valor(padre, x, y, w, d, F52, color, menos, mas)`: `[−]  valor  [+]`.
- `al_pulsar(obj, f)`, `al_mantener(obj, f)` (pulsación larga; LVGL manda CLICKED también al soltar tras una larga: si tu botón
  usa las dos, ignora ese CLICKED con una marca, como el volumen de `p_dosis.cpp`); `centrar_y(etiqueta, cy)` centra las cifras en una vertical.
- `ctx().url` (dirección web para el QR), `ctx().volumen` (0 mudo .. 10; si lo cambias, Espresso lo guarda y suena la muestra «En su punto»).

## Notas
- Las posiciones del diseño son de CSS (arriba de la caja de línea 1); en LVGL la altura de línea de la fuente es mayor
  (~1,2x): hay que ajustar `y` en la placa. `centrar_y()` y `numero_grande()` ya compensan para cifras.
- Labels sin `long_mode`: una sola línea (sin ajuste); con `ancho` y texto largo LVGL hace ajuste de línea.
- Las animaciones largas por tu cuenta: usa `animando()` y `v.seg_en_paso` (o `lv_tick_get()` para suavizados: `1-exp(-dt/tau)`),
  nunca factores por cuadro. Evita `lv_obj_set_style_opa` en nodos con hijos (capa de 720x720); usa `bg_opa` en objetos simples.
- Dibujos con muchas piezas que se mueven juntas (el montón de `p_pesaje.cpp`): píntalos una vez en una imagen RGB565 con
  el fondo ya puesto y copia solo la banda que cambia. Las fuentes de 72 px o más guardan sus glifos (`letras.cpp`).
- El tema de LVGL está vaciado en `Ui::iniciar()` (`lv_display_set_theme`): ningún widget trae color, sombra ni borde propios.
- Fuentes con `bpp: 4`; todo carácter que imprima la UI debe estar en los glifos de su fuente (no hay raya larga «—»: usa «–»).
