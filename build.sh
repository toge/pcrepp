#! /bin/sh
# ローカル開発用の補助スクリプト（CI の再現用エントリポイントではありません）。
# vcpkg パスや triplet は環境に合わせて調整してください。

BUILD_DIR=build
if [ $# -ne 0 ] && [ "$1" = "static" ]; then
    BUILD_DIR=build_static
fi

case "$(uname -s):$(uname -m)" in
    Darwin:arm64)
        # Apple Clang では -mcpu=native が使えない場合がある
        export CXXFLAG="-O3"
        export CFLAG="-O3"
        ;;
    *:aarch64|*:arm64)
        export CXXFLAG="-O3 -mcpu=native"
        export CFLAG="-O3 -mcpu=native"
        ;;
    *)
        export CXXFLAG="-Ofast -march=native"
        export CFLAG="-Ofast -march=native"
        ;;
esac

if [ -e "conanfile.py" ]; then
    export CONAN_LOG_RUN_TO_OUTPUT=1
    export CONAN_LOGGING_LEVEL=10
    export CONAN_PRINT_RUN_COMMANDS=1
    conan install -of ${BUILD_DIR} . --build=missing
    RET=$?
    if [ $RET -ne 0 ]; then
        exit $RET;
    fi

    cmake -B ${BUILD_DIR} -DCMAKE_TOOLCHAIN_FILE=conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS=${CXXFLAG}" "-DCMAKE_C_FLAGS=${CFLAG}" -S .
else
    export VCPKG_ROOT=$(readlink -f ~/vm/vcpkg)
    # export VCPKG_ROOT=$(readlink -f ~/src/github-vcpkg)
    export VCPKG_OVERLAY_PORTS="${VCPKG_ROOT}/ports"
    # triplet は環境変数 VCPKG_TARGET_TRIPLET で上書き可能。未指定時は Linux x86_64 のみ
    # x64-linux-static を既定値とし、それ以外のプラットフォームでは vcpkg の自動推測に任せる。
    if [ -z "${VCPKG_TARGET_TRIPLET:-}" ] && [ "$(uname -s):$(uname -m)" = "Linux:x86_64" ]; then
        VCPKG_TARGET_TRIPLET=x64-linux-static
    fi
    set --
    if [ -n "${VCPKG_TARGET_TRIPLET:-}" ]; then
        set -- "-DVCPKG_TARGET_TRIPLET=${VCPKG_TARGET_TRIPLET}"
    fi
    cmake -B ${BUILD_DIR} -DCMAKE_TOOLCHAIN_FILE=${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake -DVCPKG_MANIFEST_FEATURES=tests -DCMAKE_BUILD_TYPE=Release "$@" "-DCMAKE_CXX_FLAGS=${CXXFLAG}" "-DCMAKE_C_FLAGS=${CFLAG}" -S .
fi

RET=$?
if [ $RET -ne 0 ]; then
    exit $RET;
fi

cmake --build ${BUILD_DIR} --verbose --parallel 4
RET=$?
if [ $RET -ne 0 ]; then
    exit $RET;
fi
