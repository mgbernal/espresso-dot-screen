#!/usr/bin/env python3
"""Genera docs/simulador/movil.html a partir de la web real del aparato.

La página del móvil del simulador es la misma cafe.html que sirve la placa,
con una API simulada (api-simulada.js) en lugar de la báscula de verdad.
Hay que volver a lanzarlo cada vez que cambie components/espresso/web/cafe.html.

    python3 herramientas/web_simulador.py
"""
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
ORIGEN = RAIZ / "components/espresso/web/cafe.html"
DESTINO = RAIZ / "docs/simulador/movil.html"

html = ORIGEN.read_text(encoding="utf-8")
assert html.count("</style>") >= 1 and "<script>" in html, "cafe.html ha cambiado de forma"
html = html.replace(
    "</style>",
    "html{scrollbar-width:none}::-webkit-scrollbar{display:none}\n</style>", 1)
html = html.replace("<script>", '<script src="api-simulada.js"></script>\n<script>', 1)
DESTINO.write_text(html, encoding="utf-8")
print("Escrito", DESTINO.relative_to(RAIZ))
