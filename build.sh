#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_LATEST_HOME:-${ANDROID_NDK_ROOT:-}}}"
if [ -z "$NDK" ]; then
    echo "ANDROID_NDK_HOME manquant" >&2
    exit 1
fi

cmake -S mod -B build/mod \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-29 \
    -DANDROID_STL=c++_static \
    -DCMAKE_BUILD_TYPE=Release
cmake --build build/mod -j

cmake -S mod -B build/win \
    -DCMAKE_TOOLCHAIN_FILE="$PWD/mod/mingw.cmake" \
    -DCMAKE_BUILD_TYPE=Release
cmake --build build/win -j

mkdir -p installer/payload dist
cp build/mod/libgnm.so installer/payload/libgnm.so
cp build/win/gnm.dll installer/payload/gnm.dll
(cd installer && GOOS=windows GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o ../dist/GiggerNilla.exe .)
ls -l dist/GiggerNilla.exe
