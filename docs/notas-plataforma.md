# Notas de plataforma (Task 1)

Comprobado en `dev` sobre el build actual (ESPHome 2026.10.2, ESP32-P4 pre-v3).

## LVGL
- Versión **9.5.0** (`managed_components/lvgl__lvgl`). Usar la API de LVGL 9: `lv_obj_create`, `lv_label_create`,
  `lv_obj_set_style_*`, `lv_line_set_points` con `lv_point_precise_t`, `lv_anim_*`, `lv_screen_active()`,
  `lv_obj_add_event_cb(obj, cb, LV_EVENT_*, user)`, `lv_event_get_target_obj`, `lv_indev_get_vect`.
- `lv_conf.h` lo genera ESPHome: cada widget va a `0` salvo que se use. Hoy `LV_USE_CANVAS 0`, `LV_USE_CHART 0`,
  `LV_USE_QRCODE 0`. ESPHome activa `LV_USE_<WIDGET>` por cada tipo de widget que aparece en el YAML
  (`lvgl/__init__.py`, `df.add_lv_use`). Para usar un widget desde C++, **declararlo en el YAML** en una página
  oculta (`pages: - id: piezas, skip: true` con un `qrcode`, `line`, `arc`, `slider`, `canvas`…), o comprobar
  que acepta `-DLV_USE_X=1` en build flags (el código lee esos flags: `lvgl/__init__.py` línea ~185).
- Preferir `line`, `arc`, `obj` con radio, `bar`, `slider`. `chart` no existe como widget de ESPHome:
  la curva va con `lv_line`. `canvas` existe pero cuesta RAM (720×720×2 = 1 MB, en PSRAM).
- La UI se crea en C++ tras `lvgl` (`setup_priority` menor que el de lvgl), sobre `lv_screen_active()`.
  Llamar a LVGL solo desde el `loop` de ESPHome (no desde callbacks BLE).

## Fuentes
- `font:` de ESPHome con `file: "gfonts://Barlow Condensed"`, `weight: 600`, `size: N`, `glyphs` con los
  caracteres usados (ñ, á, é, í, ó, ú, ü, ·, –, °, ‹, ×, ¿).
- Desde C++: `id(f)->get_lv_font()` devuelve `const lv_font_t*` (`font/font.h:90`). Pasar los punteros al
  componente `espresso` en el YAML (lambda o `cv.use_id(font.Font)`).

## Audio
- ESPHome trae `audio_dac: platform: es8311` (`components/es8311`). Pines I2S/I2C y habilitación del
  amplificador de esta placa: **sin confirmar**; lo resuelve la Task 9 con el esquema/wiki de Waveshare.
