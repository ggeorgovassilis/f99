#!/usr/bin/env bash
set -euo pipefail

SPEED=5000
#STATIC="/static"
#VBLANK="/vblank"
DEMO="/demo"

VBLANK=${VBLANK:-""}
STATIC=${STATIC:-""}
DEMO=${DEMO:-""}

implement echo "" > target/F99.LOG || true
tail -f ./target/F99.LOG&
flatpak run com.dosbox_x.DOSBox-X -set "cycles=$SPEED" -conf .vscode/dosbox-dev.conf -c "f99.exe /dem $STATIC $VBLANK $DEMO" -c "exit"
./scripts/log-to-csv.sh target/F99.LOG target/f99.csv


averages=$(awk -F',' '{s1+=$1; s2+=$2; n++} END{print s1/n, s2/n}' target/f99.csv)

echo "Average FPS (avg, min): $averages"