"""Pruebas de casa/espresso.yaml y casa/panel.yaml: nombres de entidad y cuándo sale cada aviso.

Las condiciones se sacan del propio YAML y se evalúan con jinja2 y estados simulados.
"""
import json
import re
import unicodedata
import unittest
from datetime import datetime
from pathlib import Path

import jinja2
import yaml

RAIZ = Path(__file__).resolve().parents[2]
PAQUETE, PANEL = RAIZ / "casa/espresso.yaml", RAIZ / "casa/panel.yaml"
MALOS = ("unknown", "unavailable")
BAT, LAV = "sensor.timemore_poc_bateria", "sensor.timemore_poc_tiros_hasta_el_lavado"
CAFE, DIAS = "sensor.timemore_poc_cafe_en_uso", "sensor.timemore_poc_dias_desde_el_tueste"


class Lector(yaml.SafeLoader):
    pass


Lector.add_multi_constructor("!", lambda c, sufijo, n: None)  # !include, !lambda… de ESPHome


def carga(p):
    return yaml.load(p.read_text(encoding="utf-8"), Lector)


def slug(s):
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode().lower()
    return re.sub(r"[^a-z0-9]+", "_", s).strip("_")


def entidades_placa():
    r = set()
    for f in ("timemore-poc.yaml", "paquetes/casa.yaml", "paquetes/web.yaml"):
        d = carga(RAIZ / f)
        for tipo in ("sensor", "text_sensor", "number", "button"):
            r |= {f"{tipo.replace('text_', '')}.timemore_poc_{slug(x['name'])}" for x in d.get(tipo) or [] if x.get("name")}
    return r | {BAT, "sensor.timemore_poc_estado"}  # nacen dentro de timemore_dot


class Nombres(unittest.TestCase):
    def test_entidades_existen(self):
        p = carga(PAQUETE)
        hay = entidades_placa()
        for tipo in ("input_boolean", "input_datetime", "input_select", "input_text", "script", "shell_command"):
            hay |= {f"{tipo}.{k}" for k in p[tipo]}
        for f in (PAQUETE, PANEL):
            usadas = set(re.findall(r"\b(?:sensor|number|button|input_\w+|script|shell_command)\.cafe_\w+|\b\w+\.timemore_poc_\w+",
                                    f.read_text(encoding="utf-8")))
            self.assertTrue(usadas)
            self.assertEqual(usadas - hay, set(), f.name)

    def test_ip_y_carpeta(self):
        t = PAQUETE.read_text(encoding="utf-8")
        self.assertEqual(len(re.findall(r"192\.168\.\d+\.\d+", t)), 1)
        self.assertNotIn("/config/www", t)

    def test_sin_valores_iniciales(self):
        p = carga(PAQUETE)
        for tipo in ("input_boolean", "input_datetime", "input_select", "input_text"):
            for k, v in p[tipo].items():
                self.assertNotIn("initial", v or {}, k)  # con ellos se olvidaría lo ya avisado al reiniciar
        self.assertEqual(p["input_select"]["cafe_dias_max"]["options"][0], "45")

    def test_copia(self):
        self.assertNotIn("{", carga(PAQUETE)["shell_command"]["cafe_copia"])
        for rc, esperado in ((0, "input_datetime.set_datetime"), (1, None), (2, "persistent_notification.create")):
            hechas = corre(carga(PAQUETE)["script"]["cafe_copia"]["sequence"], {}, 12, r={"returncode": rc, "stdout": "x"}, hoja="", nuevos=[])
            self.assertEqual([a["action"] for a in hechas if a["action"] != "persistent_notification.dismiss"],
                             ["shell_command.cafe_copia"] + ([esperado] if esperado else []), rc)


def corre(pasos, estados, hora, **variables):
    """Las acciones que haría Home Assistant con esos estados."""
    env = jinja2.Environment(undefined=jinja2.StrictUndefined)
    env.globals.update(
        states=lambda e: estados.get(e, "unknown"),
        is_state=lambda e, v: estados.get(e, "unknown") == v,
        has_value=lambda e: estados.get(e, "unknown") not in MALOS,
        now=lambda: datetime(2026, 12, 13, hora, 0),
        **variables,
    )
    cierto = lambda c: env.from_string(c).render().strip() == "True"  # noqa: E731
    r = []
    for p in pasos:
        if "choose" in p:
            for o in p["choose"]:
                if all(cierto(c) for c in o["conditions"]):
                    r += corre(o["sequence"], estados, hora, **variables)
                    break
        elif "if" in p:
            if all(cierto(c) for c in p["if"]):
                r += corre(p["then"], estados, hora, **variables)
        elif "action" in p:
            r.append(p)
    return r


class Avisos(unittest.TestCase):
    def hace(self, aviso, estados, hora=10):
        auto = next(a for a in carga(PAQUETE)["automation"] if a["id"] == f"cafe_aviso_{aviso}")
        r = []
        for a in corre(auto["actions"], estados, hora):
            n = a["action"].split(".")[1]
            r.append({"cafe_avisa": "avisa", "turn_on": "marca", "turn_off": "rearma"}.get(n) or
                     ("marca" if a["data"]["value"] else "rearma"))
        return r

    def test_bateria(self):
        M = "input_boolean.cafe_aviso_bateria"
        for valor, ya, hora, esperado in (
            ("20", "off", 10, ["marca", "avisa"]), ("21", "off", 10, []), ("20", "on", 10, []), ("unavailable", "on", 10, []),
            ("unknown", "off", 10, []), ("40", "on", 10, []), ("41", "on", 10, ["rearma"]), ("5", "off", 8, []),
            ("5", "off", 9, ["marca", "avisa"]), ("5", "off", 21, ["marca", "avisa"]), ("5", "off", 22, []),
        ):
            with self.subTest(valor=valor, ya=ya, hora=hora):
                self.assertEqual(self.hace("bateria", {BAT: valor, M: ya}, hora), esperado)

    def test_lavado(self):
        M = "input_boolean.cafe_aviso_lavado"
        for valor, ya, hora, esperado in (
            ("0", "off", 10, ["marca", "avisa"]), ("1", "off", 10, ["rearma"]), ("0", "off", 23, []), ("0", "off", 9, ["marca", "avisa"]),
            ("0", "on", 10, []), ("unavailable", "on", 10, []), ("100", "on", 10, ["rearma"]), ("100", "on", 23, ["rearma"]),
        ):
            with self.subTest(valor=valor, ya=ya, hora=hora):
                self.assertEqual(self.hace("lavado", {LAV: valor, M: ya}, hora), esperado)

    def test_tueste(self):
        for cafe, dias, ya, limite, hora, esperado in (
            ("A", "45", "unknown", "45", 10, ["marca", "avisa"]), ("A", "44", "", "45", 10, []), ("A", "45", "A", "45", 10, []),
            ("B", "46", "A", "45", 10, ["marca", "avisa"]), ("B", "46", "A", "45", 23, ["rearma"]), ("B", "10", "A", "45", 10, ["rearma"]),
            ("A", "2", "A", "45", 10, ["rearma"]), ("A", "unknown", "", "45", 10, []), ("A", "unknown", "A", "45", 10, []),
            ("unavailable", "unavailable", "A", "45", 10, []), ("A", "45", "", "60", 10, []), ("A", "31", "", "30", 10, ["marca", "avisa"]),
        ):
            with self.subTest(cafe=cafe, dias=dias, ya=ya, limite=limite, hora=hora):
                e = {CAFE: cafe, DIAS: dias, "input_text.cafe_aviso_tueste": ya, "input_select.cafe_dias_max": limite}
                self.assertEqual(self.hace("tueste", e, hora), esperado)

    def test_punto(self):
        M, MOM = "input_text.cafe_aviso_punto", "sensor.timemore_poc_momento_del_cafe"
        for cafe, mom, ya, hora, esperado in (
            ("A", "En su punto", "", 10, ["marca", "avisa"]), ("A", "En su punto", "A", 10, []), ("B", "En su punto", "A", 10, ["marca", "avisa"]),
            ("A", "En su punto", "", 23, []), ("A", "Reposando", "A", 10, ["rearma"]), ("A", "Reposando", "B", 10, []),
            ("A", "Pasándose", "A", 10, []), ("A", "unknown", "", 10, []), ("unavailable", "En su punto", "A", 10, []),
        ):
            with self.subTest(cafe=cafe, mom=mom, ya=ya, hora=hora):
                self.assertEqual(self.hace("punto", {CAFE: cafe, MOM: mom, M: ya}, hora), esperado)

    def test_hoja(self):
        s = carga(PAQUETE)["script"]["cafe_copia"]
        for hoja, salida, esperado in (("", "x\n[{\"Tiro\": \"1\"}]", False), ("abc", "x\n[]", False), ("abc", "x", False),
                                       ("abc", "x\n[{\"Tiro\": \"1\"}]", True)):
            with self.subTest(hoja=hoja, salida=salida):
                pasos = [p for p in s["sequence"]]
                exito = next(p for p in pasos if "choose" in p)["choose"][0]["sequence"]
                env = jinja2.Environment()
                env.filters["from_json"] = json.loads
                nuevos = env.from_string(next(p for p in exito if "variables" in p)["variables"]["nuevos"]).render(r={"stdout": salida})
                nuevos = json.loads(nuevos.replace("'", '"')) if nuevos.strip() else []
                cond = next(p for p in exito if "if" in p)["if"][0]
                hace = env.from_string(cond).render(hoja=hoja, nuevos=nuevos).strip() == "True"
                self.assertEqual(hace, esperado)

    def test_disparos(self):
        for a in carga(PAQUETE)["automation"]:
            if not a["id"].startswith("cafe_aviso_"):
                continue
            t = a["triggers"]
            self.assertIn("09:00:00", [x.get("at") for x in t])
            self.assertIn("homeassistant", [x["trigger"] for x in t])
            # café y días llegan por separado: sin esperar, un cambio de café avisaría con los días del anterior
            self.assertTrue(all(x.get("for") for x in t if x["trigger"] == "state"))
            if a["id"] == "cafe_aviso_tueste":  # da tiempo a cambiar la fecha al reutilizar la ficha de un café viejo
                self.assertEqual(t[0]["for"], "00:05:00")


if __name__ == "__main__":
    unittest.main()
