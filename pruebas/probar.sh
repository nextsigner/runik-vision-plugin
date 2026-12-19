#!/bin/sh
# Prueba en la PC la parte que no depende de Qt ni de Android: lectura de imágenes, seguimiento, avisos y frases.
#   sh pruebas/probar.sh                    (usa la carpeta donde se instaló ncnn para la PC: NCNN=...)
set -e
cd "$(dirname "$0")/.."
[ -n "$NCNN" ] || { echo "Uso: NCNN=/carpeta/de/ncnn sh pruebas/probar.sh"; exit 1; }
S=$(mktemp -d)
g++ -std=c++17 -O2 -Wall -Wextra -isystem "$NCNN/include" pruebas/reconocer.cpp src/detector.cpp -o "$S/reconocer" "$NCNN/lib/libncnn.a" $LIBS_EXTRA -lpthread
"$S/reconocer" "$@"
