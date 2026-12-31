#!/bin/sh
# Compila el plugin para Runik Linux y lo deja en lib/linux-x86_64/librunikvision.so
# Se corre DENTRO de Alpine 3.24 (Qt 6.11.1): usa musl, así que no sirve para Ubuntu ni otras distribuciones con glibc.
#   apk add build-base qt6-qtdeclarative-dev qt6-qtmultimedia-dev cmake git
set -e
cd "$(dirname "$0")"
AQUI=$(pwd)
N="$AQUI/ncnn/linux-x86_64"
if [ ! -f "$N/lib/libncnn.a" ]; then
    [ -f ncnn/fuente/CMakeLists.txt ] || git clone -q --depth 1 --branch 20260526 https://github.com/Tencent/ncnn ncnn/fuente
    cmake -S ncnn/fuente -B build/ncnn-linux -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$N" \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DNCNN_VULKAN=OFF -DNCNN_OPENMP=ON -DNCNN_INT8=OFF -DNCNN_PYTHON=OFF \
        -DNCNN_AVX512=OFF -DNCNN_BUILD_TOOLS=OFF -DNCNN_BUILD_EXAMPLES=OFF -DNCNN_BUILD_BENCHMARK=OFF -DNCNN_BUILD_TESTS=OFF
    cmake --build build/ncnn-linux --target install -- -j"$(nproc)"
fi
rm -rf build/linux
mkdir -p build/linux lib/linux-x86_64
( cd build/linux && qmake6 "$AQUI/runik-vision-plugin.pro" CONFIG+=release "NCNN=$N" && make -j"$(nproc)" )
cp -L build/linux/librunikvision.so lib/linux-x86_64/librunikvision.so
strip --strip-unneeded lib/linux-x86_64/librunikvision.so
ls -la lib/linux-x86_64
