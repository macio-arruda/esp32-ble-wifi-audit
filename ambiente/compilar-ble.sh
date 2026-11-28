#!/bin/sh
# Gera um cabeçalho local com o nome e o PIN do BLE (vindos do .env, pela env do container) e compila.
# O cabeçalho fica fora do Git (.gitignore). O PIN nunca é impresso: entra só como #define.
set -e
printf '#pragma once\n#define BLE_NOME "%s"\n#define BLE_PIN "%s"\n' "$BLE_NOME" "$BLE_PIN" > "sketches/$SKETCH/ble_config.h"
arduino-cli compile --fqbn "$FQBN" --output-dir "build/$SKETCH" "sketches/$SKETCH"
