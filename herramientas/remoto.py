"""Registro y grabación de la placa por Wi-Fi, sin USB. Usa .venv-remoto (pip install esphome==2026.10.2).

  python herramientas/remoto.py registro <ip> <segundos>
  python herramientas/remoto.py grabar <ip> [firmware.ota.bin]
"""
import asyncio
import logging
from pathlib import Path
import re
import sys

RAIZ = Path(__file__).resolve().parent.parent


async def registro(ip: str, segundos: float) -> int:
    from aioesphomeapi import APIClient, LogLevel

    cli = APIClient(ip, 6053, None)
    await asyncio.wait_for(cli.connect(login=True), 20)
    info = await cli.device_info()
    print(f"== {info.name}, compilado {info.compilation_time}", flush=True)

    def linea(m) -> None:
        t = re.sub(r"\x1b\[[0-9;]*m", "", m.message.decode("utf8", "replace"))
        print(re.sub(r"(?i)(ssid|password|psk)(\W+)'?\S+", r"\1\2<oculto>", t), flush=True)

    cli.subscribe_logs(linea, log_level=LogLevel.LOG_LEVEL_DEBUG, dump_config=True)
    await asyncio.sleep(segundos)
    await cli.disconnect()
    return 0


def grabar(ip: str, fichero: Path) -> int:
    from esphome.espota2 import run_ota

    logging.basicConfig(level=logging.INFO, format="%(message)s")
    return run_ota(ip, 3232, None, fichero)[0]


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf8")
    orden, ip = sys.argv[1], sys.argv[2]
    if orden == "registro":
        sys.exit(asyncio.run(registro(ip, float(sys.argv[3]))))
    elif orden == "grabar":
        f = Path(sys.argv[3]) if len(sys.argv) > 3 else RAIZ / "firmware" / "timemore-poc-pre-v3.ota.bin"
        sys.exit(grabar(ip, f))
    sys.exit(__doc__)
