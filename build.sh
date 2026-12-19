#!/usr/bin/env bash
# Cross-compiles the helper on Linux with mingw-w64 for 32-bit (build/x86) and
# 64-bit (build/x64) games. See README.md for prerequisites, outputs, and
# deployment. Pass x86 or x64 to build only one architecture.

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

CFLAGS=(-O2 -std=c11 -Wall -Wextra -DWIN32_LEAN_AND_MEAN -DUNICODE -D_UNICODE)
LIBS=(-luser32 -static-libgcc)

build_arch() {
    local arch=$1 target=$2
    local CC="${target}-gcc" out="build/$arch"
    command -v "$CC" >/dev/null || { echo "missing $CC -- install mingw-w64 (see README.md)" >&2; exit 1; }
    mkdir -p "$out"

    echo "== [$arch] blri.dll (plain, for an injector / LoadLibrary) =="
    "$CC" -c "${CFLAGS[@]}" src/main.c -o "$out/main.o"
    "$CC" -shared -o "$out/blri.dll" "$out/main.o" -Wl,--exclude-all-symbols "${LIBS[@]}"

    echo "== [$arch] version.dll (proxy, WINEDLLOVERRIDES=version=n,b) =="
    "$CC" -c "${CFLAGS[@]}" -DBLRI_PROXY -DBLRI_PROXY_VERSION src/main.c -o "$out/main_version.o"
    "$CC" -c "${CFLAGS[@]}" -DBLRI_PROXY_VERSION src/proxy.c -o "$out/proxy_version.o"
    "$CC" -shared -o "$out/version.dll" "$out/main_version.o" "$out/proxy_version.o" version.def "${LIBS[@]}"

    echo "== [$arch] dsound.dll (proxy, WINEDLLOVERRIDES=dsound=n,b) =="
    "$CC" -c "${CFLAGS[@]}" -DBLRI_PROXY -DBLRI_PROXY_DSOUND src/main.c -o "$out/main_dsound.o"
    "$CC" -c "${CFLAGS[@]}" -DBLRI_PROXY_DSOUND src/proxy.c -o "$out/proxy_dsound.o"
    "$CC" -shared -o "$out/dsound.dll" "$out/main_dsound.o" "$out/proxy_dsound.o" dsound.def "${LIBS[@]}"
}

archs=("$@")
[ $# -eq 0 ] && archs=(x86 x64)
for arch in "${archs[@]}"; do
    case $arch in
        x86) build_arch x86 i686-w64-mingw32 ;;
        x64) build_arch x64 x86_64-w64-mingw32 ;;
        *) echo "unknown arch $arch (expected x86 or x64)" >&2; exit 1 ;;
    esac
done

echo
for arch in "${archs[@]}"; do file "build/$arch"/*.dll; done
