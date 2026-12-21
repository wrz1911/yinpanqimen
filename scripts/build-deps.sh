#!/usr/bin/env bash
# 构建并安装 yinpanqimen 的两个领域依赖到项目内固定前缀。
# 只读引用 ~/jing 下的源码树，不修改源仓库；构建目录与安装前缀都在本项目内。
#
# 编译基线与本项目一致：C++26 + -O3 -march=native（见 CMakeLists.txt 的
# YINPANQIMEN_BASELINE_FLAGS）。两个依赖自己的 CMakeLists 也是 C++26，这里
# 再显式传一遍，把基线写在明处。libliui 本体不在这里重编，直接链接它已构建的
# 共享库。
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="${YINPANQIMEN_DEPS_SRC:-/home/wrz/jing}"
PREFIX="$ROOT/_prefix"
BUILD="$ROOT/_build"
JOBS="${JOBS:-8}"
BASELINE_FLAGS="${YINPANQIMEN_BASELINE_FLAGS:--O3 -march=native -DNDEBUG}"

mkdir -p "$BUILD" "$PREFIX"

echo "== tyme4cpp -> $PREFIX ($BASELINE_FLAGS) =="
cmake -S "$SRC/tyme4cpp" -B "$BUILD/tyme" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_STANDARD=26 \
    -DCMAKE_CXX_STANDARD_REQUIRED=ON \
    -DCMAKE_CXX_FLAGS_RELEASE="$BASELINE_FLAGS" \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DCMAKE_CXX_COMPILER=/usr/bin/c++
cmake --build "$BUILD/tyme" -j "$JOBS"
cmake --install "$BUILD/tyme"

echo "== libqimen -> $PREFIX ($BASELINE_FLAGS) =="
cmake -S "$SRC/libqimen" -B "$BUILD/qimen" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_STANDARD=26 \
    -DCMAKE_CXX_STANDARD_REQUIRED=ON \
    -DCMAKE_CXX_FLAGS_RELEASE="$BASELINE_FLAGS" \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DCMAKE_PREFIX_PATH="$PREFIX" \
    -DCMAKE_CXX_COMPILER=/usr/bin/c++
cmake --build "$BUILD/qimen" -j "$JOBS"
cmake --install "$BUILD/qimen"

echo "== installed =="
find "$PREFIX" -maxdepth 4 \( -name '*.cmake' -o -name '*.a' \) | sort
echo "DEPS_OK"
