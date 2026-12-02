#!/usr/bin/env bash
# Cross-compiles the 32-bit helper on Linux with mingw-w64. See README.md
# for prerequisites, outputs, and deployment.

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

TARGET=i686-w64-mingw32
CC="${TARGET}-gcc"

command -v "$CC" >/dev/null || { echo "missing $CC -- install mingw-w64 (see README.md)" >&2; exit 1; }

BUILD=build
mkdir -p "$BUILD"

CFLAGS=(-O2 -std=c11 -Wall -Wextra -DWIN32_LEAN_AND_MEAN -DUNICODE -D_UNICODE)
LIBS=(-luser32 -static-libgcc)

echo "== main.c (i686) =="
"$CC" -c "${CFLAGS[@]}" src/main.c -o "$BUILD/main.o"

echo "== borderless_rawinput.dll (plain, for an injector / LoadLibrary) =="
"$CC" -shared -o "$BUILD/borderless_rawinput.dll" "$BUILD/main.o" -Wl,--exclude-all-symbols "${LIBS[@]}"

echo "== version.dll (proxy, WINEDLLOVERRIDES=version=n,b) =="
"$CC" -c "${CFLAGS[@]}" -DBLRI_PROXY -DBLRI_PROXY_VERSION src/main.c -o "$BUILD/main_version.o"
"$CC" -c "${CFLAGS[@]}" -DBLRI_PROXY_VERSION src/proxy.c -o "$BUILD/proxy_version.o"
"$CC" -shared -o "$BUILD/version.dll" "$BUILD/main_version.o" "$BUILD/proxy_version.o" version.def "${LIBS[@]}"

echo "== dsound.dll (proxy, WINEDLLOVERRIDES=dsound=n,b) =="
"$CC" -c "${CFLAGS[@]}" -DBLRI_PROXY -DBLRI_PROXY_DSOUND src/main.c -o "$BUILD/main_dsound.o"
"$CC" -c "${CFLAGS[@]}" -DBLRI_PROXY_DSOUND src/proxy.c -o "$BUILD/proxy_dsound.o"
"$CC" -shared -o "$BUILD/dsound.dll" "$BUILD/main_dsound.o" "$BUILD/proxy_dsound.o" dsound.def "${LIBS[@]}"

echo
echo "Built: $BUILD/borderless_rawinput.dll $BUILD/version.dll $BUILD/dsound.dll"
file "$BUILD"/*.dll
