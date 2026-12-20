#!/usr/bin/env bash
# Compila en el servidor "dev" y trae los firmwares a firmware/. Uso: ./compilar.sh [pre-v3|v3]...
set -euo pipefail
cd "$(dirname "$0")"
HOST=${HOST:-dev}
# Pocas conexiones SSH seguidas: hay servidores que bloquean la IP si se abren muchas; Git Bash no admite ControlMaster
export SSHOPT="-o BatchMode=yes -o ConnectTimeout=30"
# RD: carpeta remota. Cada agente usa la suya (RD=esphome-timemore-x) para no pisarse; el venv es siempre el compartido.
RD=${RD:-esphome-timemore}
V='~/esphome-timemore/venv/bin/esphome'
# ESPHome fijado a 2026.10.2: usa ESP-Hosted 2.x, como el C6 de esta placa. 2026.11+ usa 3.x y deja el Bluetooth inactivo.
tar cz components tests timemore-poc.yaml $(ls -d paquetes 2>/dev/null) | ssh $SSHOPT "$HOST" "mkdir -p ~/$RD && rm -rf ~/$RD/components ~/$RD/tests && tar xzC ~/$RD"
ssh $SSHOPT "$HOST" "cd ~/$RD && for t in tests/test_*.cpp; do n=\$(basename \$t .cpp); g++ -std=c++17 -Wall -Icomponents -o /tmp/\$RD-\$n \$t \$(ls components/espresso/core/*.cpp 2>/dev/null) && /tmp/\$RD-\$n || exit 1; done"
mkdir -p firmware
for rev in "${@:-pre-v3}"; do
  [ "$rev" = v3 ] && pre=false || pre=true
  # Carpeta por revisión para no recompilar entera al alternar
  ssh $SSHOPT "$HOST" "cd ~/$RD && mkdir -p home build-$rev && rm -rf build-$rev/components && cp -r components timemore-poc.yaml \$(ls -d paquetes 2>/dev/null) build-$rev/ && \
    HOME=\$PWD/home nice -n 10 $V -s P4_PRE_V3 $pre compile build-$rev/timemore-poc.yaml > build-$rev.log 2>&1; \
    rc=\$?; grep -E 'ERROR|error:|undefined reference|RAM:|Flash:|Successfully|Failed' build-$rev.log | tail -25; [ \$rc -ne 0 ] && tail -c 3000 build-$rev.log; exit \$rc"
  f=$(ssh $SSHOPT "$HOST" "find ~/$RD/build-$rev/.esphome/build -name firmware.factory.bin | head -1")
  scp $SSHOPT -q "$HOST:$f" "firmware/timemore-poc-$rev.factory.bin"
  scp $SSHOPT -q "$HOST:${f/factory/ota}" "firmware/timemore-poc-$rev.ota.bin"  # para grabar por Wi-Fi (herramientas/remoto.py)
  ls -l "firmware/timemore-poc-$rev.factory.bin"
done
