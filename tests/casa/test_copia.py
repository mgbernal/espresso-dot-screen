"""Pruebas de casa/copia_tiros.py contra un servidor local que hace de placa."""
import csv
import http.server
import io
import json
import sys
import tempfile
import threading
import unittest
from contextlib import redirect_stdout
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "casa"))
import copia_tiros  # noqa: E402

CAB = ["Tiro", "Fecha", "Café", "Taza (g)", "Sabor", "Nota"]
T1 = ["1", "2026-12-12 20:16", "Choko Monkey", "25,5", "", ""]
T2 = ["2", "2026-12-12 23:06", "Etiopía Guji", "34,8", "Ácido", ""]
RARA = 'a;b "c" ñ ☕'


def texto(filas, cab=CAB):
    s = io.StringIO()
    s.write("﻿" + ";".join(cab) + "\r\n")
    csv.writer(s, delimiter=";", lineterminator="\r\n").writerows(filas)
    return s.getvalue().encode()


class Placa(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    cuerpo, modo = b"", "normal"

    def do_GET(self):
        c = Placa.cuerpo
        self.send_response(200)
        if Placa.modo == "trozos":  # como la placa, pero se corta sin el trozo final
            self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()
            self.wfile.write(b"%x\r\n%s\r\n" % (len(c), c))
        else:
            self.send_header("Content-Length", str(len(c) + (50 if Placa.modo == "corto" else 0)))
            self.end_headers()
            self.wfile.write(c)
        self.close_connection = True

    def log_message(self, *a):
        pass


class Copia(unittest.TestCase):
    def setUp(self):
        self.srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Placa)
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()
        self.url = f"http://127.0.0.1:{self.srv.server_port}/cafe/tiros.csv"
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.addCleanup(self.srv.server_close)
        self.addCleanup(self.srv.shutdown)
        self.hist = Path(d.name) / "cafe" / "historial.csv"
        Placa.modo = "normal"

    def copia(self, filas=None, crudo=None, cab=CAB):
        Placa.cuerpo = crudo if crudo is not None else texto(filas, cab)
        s = io.StringIO()
        with redirect_stdout(s):
            rc = copia_tiros.main([self.url, str(self.hist)])
        lineas = s.getvalue().strip().split("\n")
        self.dicho = lineas[0]
        self.nuevos = json.loads(lineas[1]) if len(lineas) > 1 else None
        return rc

    def filas(self):
        with open(self.hist, encoding="utf-8-sig", newline="") as f:
            return list(csv.DictReader(f, delimiter=";"))

    def no_toca(self, codigo, **k):
        self.assertEqual(self.copia([T1, T2]), 0)
        antes = self.hist.read_bytes()
        self.assertEqual(self.copia(**k), codigo)
        self.assertEqual(self.hist.read_bytes(), antes)
        self.assertEqual(sorted(p.name for p in self.hist.parent.iterdir()), ["historial.csv", "resumen.csv"])

    def test_primera_copia(self):
        self.assertEqual(self.copia([T1, T2]), 0)
        self.assertTrue(self.hist.read_bytes().startswith(b"\xef\xbb\xbfTiro;Fecha;"))
        self.assertEqual([(f["Tiro"], f["Café"], f["En la placa"]) for f in self.filas()],
                         [("1", "Choko Monkey", "sí"), ("2", "Etiopía Guji", "sí")])
        self.assertEqual(self.dicho, "2 tiros en la placa, 2 nuevos, 0 cambiados, 2 en el historial")

    def test_repetir_no_cambia(self):
        self.copia([T1, T2])
        antes = self.hist.read_bytes()
        self.assertEqual(self.copia([T1, T2]), 0)
        self.assertEqual(self.hist.read_bytes(), antes)
        self.assertEqual(self.dicho, "2 tiros en la placa, 0 nuevos, 0 cambiados, 2 en el historial")

    def test_actualiza_sabor(self):
        self.copia([T1])
        self.copia([T1[:4] + ["Rico", "muy bueno"]])
        self.assertEqual([(f["Sabor"], f["Nota"]) for f in self.filas()], [("Rico", "muy bueno")])
        self.assertIn("0 nuevos, 1 cambiado,", self.dicho)

    def test_borrado_se_queda(self):
        self.copia([T1, T2])
        self.copia([T2])
        self.assertEqual([(f["Tiro"], f["En la placa"]) for f in self.filas()], [("1", ""), ("2", "sí")])

    def test_numeros_repetidos(self):
        self.copia([T1])
        self.copia([["1", "2027-01-02 09:00"] + T1[2:]])
        self.assertEqual([(f["Tiro"], f["Fecha"], f["En la placa"]) for f in self.filas()],
                         [("1", "2026-12-12 20:16", ""), ("1", "2027-01-02 09:00", "sí")])

    def test_notas_raras(self):
        for _ in range(3):
            self.assertEqual(self.copia([T1[:5] + [RARA]]), 0)
        self.copia([T2])  # y también cuando ya solo está en el historial
        self.assertEqual(self.filas()[0]["Nota"], RARA)

    def test_columna_nueva(self):
        self.copia([T1])
        self.copia([T2 + ["14,5"]], cab=CAB + ["Presión"])
        with open(self.hist, encoding="utf-8-sig") as f:
            self.assertEqual(f.readline().strip().split(";"), CAB + ["Presión", "En la placa"])
        self.assertEqual([f["Presión"] for f in self.filas()], ["", "14,5"])

    def test_descarga_cortada(self):
        for modo in ("corto", "trozos"):
            with self.subTest(modo):
                Placa.modo = "normal"
                self.assertEqual(self.copia([T1, T2]), 0)
                antes = self.hist.read_bytes()
                Placa.modo = modo
                self.assertEqual(self.copia([T1]), 1)
                self.assertEqual(self.hist.read_bytes(), antes)

    def test_no_es_csv(self):
        self.no_toca(2, crudo=b"<html><body>Error</body></html>")

    def test_fila_rota(self):
        self.no_toca(2, crudo=texto([T1]) + b"2;2026")

    def test_placa_vacia(self):
        self.copia([T1, T2])
        self.assertEqual(self.copia([]), 0)
        self.assertEqual([f["Tiro"] for f in self.filas()], ["1", "2"])

    def test_historial_estropeado(self):
        self.copia([T1])
        self.hist.write_bytes(b"otra cosa\r\n")
        self.assertEqual(self.copia([T1]), 2)
        self.assertEqual(self.hist.read_bytes(), b"otra cosa\r\n")

    def test_placa_apagada(self):
        self.copia([T1])
        self.srv.shutdown()
        self.srv.server_close()
        self.assertEqual(self.copia([T1]), 1)

    def test_sin_fecha_primero(self):
        self.copia([T2, ["9", ""] + T1[2:], T1])
        self.assertEqual([f["Tiro"] for f in self.filas()], ["9", "1", "2"])

    def test_sin_fecha_y_mismo_numero(self):
        self.copia([["1", "", "Viejo", "30,0", "", "buena"]])
        self.copia([["1", "", "Nuevo", "40,0", "", ""]])  # la placa se borró y volvió a empezar
        self.assertEqual({(f["Café"], f["Nota"], f["En la placa"]) for f in self.filas()}, {("Viejo", "buena", ""), ("Nuevo", "", "sí")})
        self.copia([["1", "", "Nuevo", "40,0", "Rico", "mejor"]])  # corregirlo no lo duplica
        self.assertEqual([f["Sabor"] for f in self.filas() if f["Café"] == "Nuevo"], ["Rico"])

    def test_historial_guardado_con_excel(self):
        self.copia([T1])
        otro = self.hist.read_bytes().replace(b"2026-12-12 20:16", b"12/12/2026 20:16")
        self.hist.write_bytes(otro)
        self.assertEqual(self.copia([T1]), 2)
        self.assertEqual(self.hist.read_bytes(), otro)


    def test_nuevos_para_la_hoja(self):
        self.copia([T1])
        self.assertEqual(self.nuevos, [])  # la primera vez no: el historial se importa a mano
        self.copia([T1, T2])
        self.assertEqual([(f["Tiro"], f["Café"], f["Sabor"]) for f in self.nuevos], [("2", "Etiopía Guji", "Ácido")])
        self.assertEqual(list(self.nuevos[0]), list(copia_tiros.HOJA))
        self.copia([T1, T2])
        self.assertEqual(self.nuevos, [])

    def test_resumen(self):
        cab = ["Tiro", "Fecha", "Café", "Molido (g)", "Ratio real", "Segundos", "Objetivo (s)", "Temperatura (°C)",
               "Molino: vuelta", "Molino: número", "Sabor", "Favorito", "Prueba", "Raro"]
        filas = [["1", "2026-12-10 08:00", "Guji", "18,0", "2,0", "18,0", "20 a 25", "93", "0", "14,5", "Ácido", "", "", ""],
                 ["2", "2026-12-11 08:00", "Guji", "18,0", "2,0", "22,0", "20 a 25", "93", "0", "14,25", "Rico", "", "", ""],
                 ["3", "2026-12-12 08:00", "Guji", "18,0", "2,0", "6,0", "20 a 25", "93", "0", "14,25", "", "", "", "sí"],
                 ["4", "2026-12-12 09:00", "Guji", "18,0", "2,0", "40,0", "20 a 25", "93", "0", "10", "", "", "sí", ""],
                 ["5", "2026-12-12 10:00", "Cerrado", "18,0", "2,1", "21,0", "18 a 23", "92", "0", "16", "", "sí", "", ""]]
        self.assertEqual(self.copia(filas, cab=cab), 0)
        with open(self.hist.with_name("resumen.csv"), encoding="utf-8-sig", newline="") as f:
            r = list(csv.DictReader(f, delimiter=";"))
        self.assertEqual([x["Café"] for x in r], ["Cerrado", "Guji"])  # el más reciente arriba
        g = r[1]
        self.assertEqual((g["Tiros"], g["Segundos de media"], g["En su tiempo (%)"], g["Rico (%)"]), ("2", "20,0", "50", "50"))
        self.assertEqual((g["Mejor tiro: fecha"], g["Mejor tiro: molino"], g["Mejor tiro: segundos"]), ("2026-12-11 08:00", "0 · 14,25", "22,0"))
        self.assertEqual((r[0]["Mejor tiro: segundos"], r[0]["Rico (%)"]), ("21,0", ""))  # favorito, sin sabor


if __name__ == "__main__":
    unittest.main()
