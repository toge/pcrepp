#! /bin/sh

BUILD_DIR="${1:-build_mingw64}"

# Windows ホストから実行した場合もホスト依存にならないよう、x86-64 baseline を明示する
export CXXFLAG="-O3 -march=x86-64"
export CFLAG="-O3 -march=x86-64"

export VCPKG_ROOT=$(readlink -f ~/vm/vcpkg)
export VCPKG_OVERLAY_PORTS="${VCPKG_ROOT}/ports"
export VCPKG_TARGET_TRIPLET=x64-mingw-static

export CC=x86_64-w64-mingw32-gcc
export CXX=x86_64-w64-mingw32-g++

cmake -B "${BUILD_DIR}" \
    -DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_MANIFEST_FEATURES=tests \
    -DVCPKG_TARGET_TRIPLET=x64-mingw-static \
    -DCMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
    -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
    -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_CXX_FLAGS=${CXXFLAG}" \
    "-DCMAKE_C_FLAGS=${CFLAG}" \
    -S .
RET=$?
if [ $RET -ne 0 ]; then
    exit $RET;
fi

cmake --build "${BUILD_DIR}" --verbose --parallel 4
RET=$?
if [ $RET -ne 0 ]; then
    exit $RET;
fi
