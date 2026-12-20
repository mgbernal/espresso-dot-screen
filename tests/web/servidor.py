"""Placa de mentira para probar components/espresso/web/cafe.html en el navegador, sin hardware.

  python tests/web/servidor.py [puerto]

Mismas rutas, límites y errores que pagina.cpp + core/ordenes.cpp (esas reglas las prueban los tests de C++).
GET /cafe?modo=ocupada  (hay un tiro en marcha)  |  modo=lenta (cada orden tarda 3 s)  |  modo=caida  |  modo=sinhora  |  modo=normal
"""

from datetime import date
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import sys
import time
from urllib.parse import parse_qs, urlsplit

PAGINA = Path(__file__).resolve().parents[2] / "components" / "espresso" / "web" / "cafe.html"
HOY = date.today().toordinal() - date(1970, 1, 1).toordinal()
AHORA = int(time.time())
OCUPADA = (409, "Termina el tiro y vuelve a intentarlo")


def cafe(i, nombre, tueste, dias, dosis, ratio, dmin, temp, dial, sabores, a, d, c, nota):
    return dict(id=i, nombre=nombre, tueste=tueste, dia=HOY - dias, dosis=dosis, ratio=ratio, dmin=dmin, temp=temp, dial=dial,
                cata=dict(sabores=sabores, acidez=a, dulzor=d, cuerpo=c, nota=nota, desde=0, hasta=0))  # fmt: skip


PUNTO = [[10, 35], [7, 28], [5, 21]]  # core/aprende.cpp: punto_tueste


def tiro(num, cafe, hace_h, molido, taza, seg, sabor=0, fav=False, nota="", dial=14.5, temp=94, dmin=20, **k):
    return dict(num=num, cuando=AHORA - int(hace_h * 3600), dias=3, dosis=17.0, molido=molido, taza=taza, seg=seg, dial=dial, ratio=2.2,
                dmin=dmin, temp=temp, cafe=cafe, sabor=sabor, fav=fav, prueba=False, raro=False, nombre="", nota=nota) | k  # fmt: skip


class Placa:
    modo = "normal"
    uso = 1
    ult_id = 3
    cafes = [
        cafe(1, "Etiopía Guji", 0, 13, 17.0, 2.2, 20, 94, 14.5, 0b10011, 4, 4, 2, "Jazmín y limón, muy limpio"),
        cafe(2, "Brasil Cerrado", 1, 27, 18.0, 2.0, 18, 93, 16.0, 0b11100000, 2, 4, 4, "Va muy bien con leche"),
        cafe(3, "Sumatra", 2, 5, 18.0, 1.8, 16, 91, 17.5, 0, 0, 0, 0, ""),
    ]
    tiros = [tiro(i, 1, 24 * (60 - i), 17.0, 37.0, 21 + i % 4, i % 4) for i in range(1, 41)] + [
        tiro(41, 1, 60, 17.0, 37.2, 16, dial=15.5, prueba=True),
        tiro(42, 1, 50, 17.1, 12.0, 6, raro=True),
        tiro(43, 1, 48, 17.1, 38.0, 28, 3, dial=13.5),
        tiro(44, 1, 25, 17.0, 39.1, 23, 2, True, "Más dulce con el dial a 14", dial=14.0),
        tiro(45, 2, 20, 18.0, 36.4, 20, 2, dial=16.0, temp=93, dmin=18, dosis=18.0),
        tiro(46, 1, 1, 17.0, 36.1, 17, 1, dial=15.0),
        tiro(47, 1, 0.1, 16.8, 37.0, 21, cuando=None),
    ]

    def de(self, i):
        return sorted((t for t in self.tiros if t["cafe"] == i), key=lambda t: -t["num"])

    def datos(self):
        r = []
        for c in self.cafes:
            ts = self.de(c["id"])
            ok = [t for t in ts if not t["prueba"] and not t["raro"]]
            mejor = next((t for t in ok if t["fav"]), None) or next(
                (t for t in ok if t["sabor"] == 2 and t["dmin"] <= t["seg"] <= t["dmin"] + 5), None)
            k = c["cata"]
            punto = [k["desde"], k["hasta"]] if k["hasta"] else PUNTO[c["tueste"]]
            # Lo que en la placa sale de core/aprende.cpp; aquí, de ejemplo
            consejo = dict(txt="Muele más fino, a 0 · 14,75", porque="Un cuarto a la derecha, según tus 3 últimos tiros", cambia=True)
            hoy = dict(txt="Hoy muele más grueso, a 0 · 16,25", porque="Con los días corre menos: hoy saldría en unos 25 s. Un cuarto a la izquierda", cambia=True)
            r.append(c | dict(n=len(ts), ultimo=ts[0]["num"] if ts else None, mejor=mejor, punto=punto,
                              consejo=consejo if c["id"] == 1 else None, hoy=hoy if c["id"] == 2 else None))
        return dict(hoy=None if self.modo == "sinhora" else HOY, puede=self.modo != "ocupada", en_uso=self.uso, max=6, cafes=r)

    def orden(self, o):
        que, ocupada = o["que"], self.modo == "ocupada"
        if que in ("usar", "cafe", "borrar_cafe", "cata"):
            i = int(o["cafe"])
            c = next((c for c in self.cafes if c["id"] == i), None)
            if c is None and not (que == "cafe" and i == 0):
                return 404, "Ese café ya no está"
            if que == "cata":
                if bin(int(o.get("sabores", 0))).count("1") > 4:
                    return 400, "Como mucho, 4 sabores"
                if ("desde" in o or "hasta" in o) and not (
                        "desde" in o and "hasta" in o and 0 <= int(o["desde"]) < 120 and 0 <= int(o["hasta"]) <= 120
                        and (int(o["hasta"]) == 0 or int(o["desde"]) < int(o["hasta"]))):
                    return 400, "Dato no válido"
                c["cata"] |= {k: v if k == "nota" else int(v) for k, v in o.items() if k in c["cata"]}
                if not c["cata"]["hasta"]:
                    c["cata"]["desde"] = 0
                return 200, 0
            if ocupada:
                return OCUPADA
            if que == "usar":
                self.uso = i
            elif que == "borrar_cafe":
                if len(self.cafes) == 1:
                    return 409, "Tiene que quedar al menos un café"
                self.cafes.remove(c)
                if self.uso == i:
                    self.uso = self.cafes[0]["id"]
            else:
                if not o.get("nombre", "x").strip():
                    return 400, "Ponle un nombre"
                if c is None:
                    if len(self.cafes) == 6:
                        return 409, "Ya tienes 6 cafés: elimina uno"
                    i = self.ult_id = self.ult_id + 1
                    c = dict(id=i, cata=dict(sabores=0, acidez=0, dulzor=0, cuerpo=0, nota="", desde=0, hasta=0))
                    self.cafes.append(c)
                tipos = dict(nombre=str.strip, tueste=int, dia=lambda v: None if int(v) < 0 else int(v), dmin=int, temp=int,
                             dosis=float, ratio=float, dial=float)  # fmt: skip
                c.update({k: f(o[k]) for k, f in tipos.items() if k in o})
            return 200, i
        t = next((t for t in self.tiros if t["num"] == int(o["tiro"])), None)
        if t is None:
            return 404, "Ese tiro ya no está"
        if que == "borrar_tiro":
            self.tiros.remove(t)
            return 200, 0
        c = next((c for c in self.cafes if c["id"] == t["cafe"]), None)
        if que == "receta":
            if ocupada:
                return OCUPADA
            c.update(dosis=t["dosis"], ratio=round(t["taza"] / t["molido"], 1), temp=t["temp"], dial=t["dial"])
            if not c["dmin"] <= t["seg"] <= c["dmin"] + 5:
                c["dmin"] = max(10, min(35, int(t["seg"] + 0.5) - 2))
            return 200, 0
        n = {k: f(o[k]) for k, f in dict(sabor=int, fav=lambda v: v == "1", dial=float, temp=int, nota=str).items() if k in o}
        receta = {k: n[k] for k in ("dial", "temp") if k in n and n[k] != t[k]}
        if receta and self.de(t["cafe"])[0] is t:
            if ocupada:
                return OCUPADA
            c.update(receta)
        t.update(n)
        return 200, 0


P = Placa()


class H(BaseHTTPRequestHandler):
    def responde(self, codigo, cuerpo, tipo="application/json"):
        b = cuerpo if isinstance(cuerpo, bytes) else json.dumps(cuerpo).encode()
        self.send_response(codigo)
        self.send_header("Content-Type", tipo)
        self.send_header("Content-Length", str(len(b)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        u = urlsplit(self.path)
        q = {k: v[0] for k, v in parse_qs(u.query).items()}
        if u.path == "/cafe":
            P.modo = q.get("modo", P.modo)
            self.responde(200, PAGINA.read_bytes(), "text/html; charset=utf-8")
        elif u.path == "/prueba/placa":  # alguien toca la receta en la pantalla de la placa
            P.cafes[0][q["campo"]] = float(q["valor"])
            self.responde(200, {})
        elif u.path == "/prueba.js":
            self.responde(200, Path(__file__).with_name("prueba.js").read_bytes(), "text/javascript; charset=utf-8")
        elif P.modo == "caida":
            self.connection.close()
        elif u.path == "/cafe/datos":
            self.responde(200, P.datos())
        elif u.path == "/cafe/tiros":
            antes = int(q.get("antes", 0)) or 10**9
            ts = [t for t in P.de(int(q["cafe"])) if t["num"] < antes]
            self.responde(200, dict(tiros=ts[:30], mas=len(ts) > 30))
        elif u.path == "/cafe/tiros.csv":
            self.responde(200, "﻿Tiro;Café\r\n".encode(), "text/csv")
        else:
            self.responde(404, dict(error="No existe"))

    def do_POST(self):
        cuerpo = self.rfile.read(int(self.headers["Content-Length"])).decode()
        o = {k: v[0] for k, v in parse_qs(cuerpo, keep_blank_values=True).items()}
        print("ORDEN", o, flush=True)
        if P.modo == "lenta":
            time.sleep(3)
        if P.modo == "caida":
            self.connection.close()
            return
        if "X-Espresso" not in self.headers or len(cuerpo) > 1024:
            self.responde(400, dict(error="Falta X-Espresso"))
            return
        codigo, r = P.orden(o)
        self.responde(codigo, dict(ok=True, id=r) if codigo == 200 else dict(error=r))

    def log_message(self, *a):
        pass


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf8")
    puerto = int(sys.argv[1]) if len(sys.argv) > 1 else 8098
    print(f"http://localhost:{puerto}/cafe", flush=True)
    ThreadingHTTPServer(("127.0.0.1", puerto), H).serve_forever()
