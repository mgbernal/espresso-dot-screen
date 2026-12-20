"""Baja los tiros de la placa y los junta con el historial. Nunca borra filas.

Uso: python3 copia_tiros.py http://<placa>/cafe/tiros.csv <historial.csv>
Sale con 0 si copió, 1 si la placa no responde y 2 si los datos no se entienden o el fichero no se puede leer o escribir.

Además deja al lado resumen.csv, una fila por café, y, si copió, escribe en una segunda línea los tiros nuevos en JSON
(como mucho NUEVOS_MAX; ninguno en la primera copia) para que Home Assistant los añada a una hoja de Google.
"""

import csv
import http.client
import io
import json
import os
import re
import sys
import urllib.error
import urllib.request
from pathlib import Path

CLAVE = ("Tiro", "Fecha")  # con la fecha: si la placa se borra, vuelve a empezar por el 1
SIN_FECHA = ("Café", "Molido (g)", "Taza (g)", "Segundos")  # a falta de fecha, lo que no se puede corregir después
FECHA = re.compile(r"(\d{4}-\d\d-\d\d \d\d:\d\d)?")
EN_PLACA = "En la placa"
ESPERA_S = 20
NUEVOS_MAX = 100
# Lo que va a la hoja de Google, en este orden
HOJA = ("Tiro", "Fecha", "Café", "Días desde el tueste", "Molido (g)", "Taza (g)", "Ratio real", "Segundos", "Objetivo (s)",
        "Temperatura (°C)", "Molino: vuelta", "Molino: número", "Sabor", "Favorito", "Nota")
RESUMEN = ("Café", "Tiros", "Primer tiro", "Último tiro", "Segundos de media", "En su tiempo (%)", "Rico (%)",
           "Mejor tiro: fecha", "Mejor tiro: molido (g)", "Mejor tiro: ratio", "Mejor tiro: segundos", "Mejor tiro: molino",
           "Mejor tiro: temperatura (°C)")


def lee(texto):
    """Columnas y filas de un CSV de tiros. ValueError si no lo es."""
    filas = list(csv.reader(io.StringIO(texto.removeprefix("﻿"), newline=""), delimiter=";", strict=True))
    if not filas or tuple(filas[0][:2]) != CLAVE:
        raise ValueError("no tiene la cabecera de los tiros")
    cab = filas[0]
    for i, f in enumerate(filas[1:], 2):
        if len(f) != len(cab) or not f[0].isdigit() or not FECHA.fullmatch(f[1]):
            raise ValueError(f"la línea {i} no se entiende")
    return cab, [dict(zip(cab, f)) for f in filas[1:]]


def clave(f):
    return tuple(f.get(c, "") for c in (CLAVE if f["Fecha"] else CLAVE + SIN_FECHA))


def junta(viejo, nuevo):
    """Historial con lo de la placa encima. Cada uno es (columnas, filas), como los da lee()."""
    cab = [c for c in viejo[0] if c != EN_PLACA]
    cab += [c for c in nuevo[0] if c not in cab]
    filas = {clave(f): {**f, EN_PLACA: ""} for f in viejo[1]}
    for f in nuevo[1]:
        filas[clave(f)] = {**filas.get(clave(f), {}), **f, EN_PLACA: "sí"}
    return cab + [EN_PLACA], sorted(filas.values(), key=lambda f: (f["Fecha"], int(f["Tiro"])))


def escribe(ruta, cab, filas):
    ruta.parent.mkdir(parents=True, exist_ok=True)
    tmp = ruta.with_name(ruta.name + ".tmp")
    with open(tmp, "w", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, cab, restval="", delimiter=";", lineterminator="\r\n")
        w.writeheader()
        w.writerows(filas)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, ruta)


def num(v):
    """Número con coma decimal, o None."""
    try:
        return float(v.replace(",", "."))
    except (AttributeError, ValueError):
        return None


def en_su_tiempo(f):
    s, o = num(f.get("Segundos", "")), f.get("Objetivo (s)", "").split(" a ")
    return s is not None and len(o) == 2 and num(o[0]) is not None and num(o[0]) <= s <= num(o[1])


def coma(x):
    return f"{x:.1f}".replace(".", ",")


def resumen(filas):
    """Una fila por café con lo que dicen sus tiros, sin contar los de calibración ni los raros."""
    por = {}
    for f in filas:
        if f.get("Prueba") == "sí" or f.get("Raro") == "sí" or not f.get("Café"):
            continue
        por.setdefault(f["Café"], []).append(f)  # vienen por fecha (junta)
    r = []
    for cafe, fs in sorted(por.items(), key=lambda x: x[1][-1].get("Fecha", ""), reverse=True):
        segs = [s for s in (num(f.get("Segundos", "")) for f in fs) if s is not None]
        sabor = [f for f in fs if f.get("Sabor")]
        mejor = next((f for f in reversed(fs) if f.get("Favorito") == "sí"), None) or next(
            (f for f in reversed(fs) if f.get("Sabor") == "Rico" and en_su_tiempo(f)), None)
        fila = {"Café": cafe, "Tiros": str(len(fs)), "Primer tiro": fs[0].get("Fecha", ""), "Último tiro": fs[-1].get("Fecha", ""),
                "Segundos de media": coma(sum(segs) / len(segs)) if segs else "",
                "En su tiempo (%)": str(round(100 * sum(map(en_su_tiempo, fs)) / len(fs))),
                "Rico (%)": str(round(100 * sum(f["Sabor"] == "Rico" for f in sabor) / len(sabor))) if sabor else ""}
        if mejor:
            molino = " · ".join(x for x in (mejor.get("Molino: vuelta", ""), mejor.get("Molino: número", "")) if x)
            fila |= {"Mejor tiro: fecha": mejor.get("Fecha", ""), "Mejor tiro: molido (g)": mejor.get("Molido (g)", ""),
                     "Mejor tiro: ratio": mejor.get("Ratio real", ""), "Mejor tiro: segundos": mejor.get("Segundos", ""),
                     "Mejor tiro: molino": molino, "Mejor tiro: temperatura (°C)": mejor.get("Temperatura (°C)", "")}
        r.append(fila)
    return list(RESUMEN), r


def cuenta(n, uno):
    return f"{n} {uno}" + ("" if n == 1 else "s")


def main(args):
    url, ruta = args[0], Path(args[1])
    try:
        with urllib.request.urlopen(url, timeout=ESPERA_S) as r:
            crudo = r.read()
    except urllib.error.HTTPError as e:
        print(f"La placa contestó con el error {e.code}")
        return 2
    except (OSError, http.client.HTTPException) as e:
        print(f"La placa no responde: {e!r}")
        return 1
    try:
        placa = lee(crudo.decode("utf-8"))
        viejo = lee(ruta.read_bytes().decode("utf-8")) if ruta.exists() else ([], [])
        cab, filas = junta(viejo, placa)
        antes = {clave(f): f for f in viejo[1]}
        nuevos = sum(clave(f) not in antes for f in placa[1])
        cambiados = sum(any(antes[clave(f)].get(c, "") != v for c, v in f.items()) for f in placa[1] if clave(f) in antes)
        escribe(ruta, cab, filas)
    except (ValueError, csv.Error, OSError) as e:
        print(f"No se ha tocado el historial: {e}")
        return 2
    aviso = ""
    try:
        escribe(ruta.with_name("resumen.csv"), *resumen(filas))
    except OSError as e:  # el historial ya está a salvo: no es motivo para fallar
        aviso = f"; el resumen no se pudo escribir: {e}"
    print(f"{cuenta(len(placa[1]), 'tiro')} en la placa, {cuenta(nuevos, 'nuevo')}, {cuenta(cambiados, 'cambiado')}, {len(filas)} en el historial{aviso}")
    # La primera vez no: se importa historial.csv en la hoja a mano (LEEME.md)
    hoja = [{c: f.get(c, "") for c in HOJA} for f in placa[1] if viejo[1] and clave(f) not in antes]
    print(json.dumps(sorted(hoja, key=lambda f: (f["Fecha"], int(f["Tiro"])))[-NUEVOS_MAX:], ensure_ascii=False))
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1:]))
