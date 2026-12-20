"""Componente espresso: lógica del flujo (core/), UI en LVGL (ui/) y persistencia.

ESPHome solo compila los .cpp de la carpeta del componente, sin subcarpetas. Para no aplanar core/ y ui/,
to_code() genera un .cpp de una línea por cada archivo (`zz_core_flujo.cpp` -> `#include "core/flujo.cpp"`) y
añade la carpeta del componente al -I. Así una pantalla nueva (ui/p_algo.cpp) se compila sin tocar nada más.
Las rutas son absolutas (las de la copia de compilación).
"""

import gzip
from pathlib import Path

import esphome.codegen as cg
from esphome.components import display, font, output, speaker, time as time_
from esphome.components.timemore_dot import TimemoreDot
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["lvgl", "timemore_dot", "time"]
AUTO_LOAD = ["font", "speaker", "web_server_base"]

ns = cg.esphome_ns.namespace("espresso_app")
Espresso = ns.class_("Espresso", cg.Component)

# Mismo orden que `enum Fte` en ui/piezas.h
FUENTES = [
    "f36", "f38", "f40", "f44", "f48", "f52", "f56", "f62", "f64", "f72", "f76", "f88",
    "f104", "f116", "f80", "f120", "f184", "f208", "f260", "f300", "f320",
]  # fmt: skip

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(Espresso),
        cv.Required("dot"): cv.use_id(TimemoreDot),
        cv.Required("reloj"): cv.use_id(time_.RealTimeClock),
        cv.Optional("altavoz"): cv.use_id(speaker.Speaker),  # sin él, el firmware no suena
        cv.Optional("panel"): cv.use_id(display.Display),  # 16 bits; sin él, la animación de encendido va por LVGL
        cv.Optional("luz"): cv.use_id(output.FloatOutput),  # sin ella, la pantalla se queda en negro pero iluminada
        cv.Required("fuentes"): cv.Schema({cv.Required(k): cv.use_id(font.Font) for k in FUENTES}),
    }
).extend(cv.COMPONENT_SCHEMA)


def _escribe(destino: Path, texto: str) -> None:
    if not destino.exists() or destino.read_text(encoding="utf-8") != texto:
        destino.write_text(texto, encoding="utf-8")


def _generar_unidades(base: Path) -> None:
    for sub in ("core", "ui"):
        for cpp in sorted((base / sub).glob("*.cpp")):
            ruta = (base / sub / cpp.name).as_posix()
            _escribe(base / f"zz_{sub}_{cpp.stem}.cpp", f'// Generado por __init__.py: no editar.\n#include "{ruta}"\n')
        for h in sorted((base / sub).glob("*.h")):
            ruta = (base / sub / h.name).as_posix()
            _escribe(base / f"zz_{sub}_{h.stem}.h", f'// Generado por __init__.py: no editar.\n#pragma once\n#include "{ruta}"\n')


def _generar_pagina(base: Path) -> None:
    """web/cafe.html comprimida dentro de un .h, para servirla desde la flash."""
    gz = gzip.compress((base / "web" / "cafe.html").read_bytes(), 9, mtime=0)
    _escribe(
        base / "zz_pagina_html.h",
        "// Generado por __init__.py: no editar.\n#pragma once\n#include <cstdint>\n"
        f"static const uint8_t PAGINA_GZ[{len(gz)}] = {{{','.join(map(str, gz))}}};\n",
    )


async def to_code(config):
    base = Path(__file__).parent.resolve()
    _generar_unidades(base)
    _generar_pagina(base)

    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_dot(await cg.get_variable(config["dot"])))
    cg.add(var.set_reloj(await cg.get_variable(config["reloj"])))
    if "altavoz" in config:
        cg.add(var.set_altavoz(await cg.get_variable(config["altavoz"])))
    if "panel" in config:
        cg.add(var.set_panel(await cg.get_variable(config["panel"])))
    if "luz" in config:
        cg.add(var.set_luz(await cg.get_variable(config["luz"])))
    for i, k in enumerate(FUENTES):
        cg.add(var.set_fuente(i, await cg.get_variable(config["fuentes"][k])))
