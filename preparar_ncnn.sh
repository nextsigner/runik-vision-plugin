#!/bin/sh
# Compila ncnn, el motor de reconocimiento, para una arquitectura. Lo corre compilar.sh la primera vez y
# tarda unos minutos. Se compila acá para que use el mismo NDK que el plugin.
#   ANDROID_NDK_ROOT=... sh preparar_ncnn.sh arm64-v8a
# Necesita git y cmake (3.12 o más nuevo).
set -e
cd "$(dirname "$0")"
ABI="$1"
VERSION_NCNN="${VERSION_NCNN:-20260526}"
[ -n "$ABI" ] && [ -d "$ANDROID_NDK_ROOT" ] || { echo "Uso: ANDROID_NDK_ROOT=... sh preparar_ncnn.sh arm64-v8a"; exit 1; }
CMAKE="${CMAKE:-$(command -v cmake || ls -d "$HOME"/Qt/Tools/CMake/bin/cmake /opt/Qt/Tools/CMake/bin/cmake \
    "$HOME"/Android/Sdk/cmake/*/bin/cmake 2>/dev/null | tail -n 1)}"
[ -n "$CMAKE" ] || { echo "preparar_ncnn.sh: falta cmake. Se instala con: sudo apt install cmake"; exit 1; }
if [ ! -f ncnn/fuente/CMakeLists.txt ]; then
    echo "Bajando ncnn $VERSION_NCNN"
    git clone -q --depth 1 --branch "$VERSION_NCNN" https://github.com/Tencent/ncnn ncnn/fuente
fi
rm -rf "ncnn/build-$ABI"
"$CMAKE" -S ncnn/fuente -B "ncnn/build-$ABI" -G "Unix Makefiles" \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$ABI" -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_shared -DANDROID_ARM_NEON=ON \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/ncnn/$ABI" \
    -DNCNN_VULKAN=OFF -DNCNN_SIMPLEOMP=ON -DNCNN_INT8=OFF -DNCNN_PYTHON=OFF \
    -DNCNN_BUILD_TOOLS=OFF -DNCNN_BUILD_EXAMPLES=OFF -DNCNN_BUILD_BENCHMARK=OFF -DNCNN_BUILD_TESTS=OFF
"$CMAKE" --build "ncnn/build-$ABI" --target install -- -j"$(nproc)"
rm -rf "ncnn/build-$ABI"
