# proton-borderless-rawinput

A hacky fix for older games under Wine and Proton. It does two things:

- **Borderless fullscreen** for games that don't have it
- **Raw mouse input** for games that read the Windows cursor, in place of [RInput](https://github.com/VolsandJezuz/Rinput-Library)

## Requirements

- A game running in windowed mode
- Wine's Wayland driver for raw input (`PROTON_ENABLE_WAYLAND=1` on Proton)

Borderless also works on X11 and XWayland. The cursor lock might fix jittery
or fps-dependent mouse input there as well, but that is untested.

## Install

Download the DLLs from Releases (or see Building): `blri-x86.zip` for 32-bit
games, `blri-x64.zip` for 64-bit games. Copy one of them next to the game's exe
and add the matching override to the launch options:

| DLL | Launch options |
|---|---|
| `dsound.dll` | `WINEDLLOVERRIDES="dsound=n,b" %command%` |
| `version.dll` | `WINEDLLOVERRIDES="version=n,b" %command%` |

Use the one the game doesn't already ship or use for a mod.
`blri.dll` is for DLL injectors (untested).

## Options

| Env var | Default | Effect |
|---|---|---|
| `BLRI_BORDERLESS` | `1` | Set `0` to leave the window alone |
| `BLRI_CURSOR` | `1` | Set `0` to leave the cursor alone |
| `BLRI_DEBUG` | `0` | Set `1` for verbose focus and cursor-lock logging |

The log is written to
`compatdata/<appid>/pfx/drive_c/users/steamuser/AppData/Local/Temp/blri.log`
under Proton (`%TEMP%` in the prefix) and to stderr (`PROTON_LOG=1`).

## Tested games

| Game | Setup | Status |
|---|---|---|
| Call of Duty: World at War | Proton-Wineland, dsound proxy | Works |
| Call of Duty: Modern Warfare 2 | Proton-Wineland, x64 dsound proxy | Works |
| Call of Duty: Black Ops | Proton-Wineland, dsound proxy | Works |
| Call of Duty: Black Ops II | Proton-Wineland, dsound proxy | Works |

## Building

Needs `i686-w64-mingw32-gcc` and `x86_64-w64-mingw32-gcc` (`mingw-w64-gcc` on
Arch, `gcc-mingw-w64-i686` and `gcc-mingw-w64-x86-64` on Debian and Ubuntu,
`mingw32-gcc` and `mingw64-gcc` on Fedora).

```sh
./build.sh          # both, into build/x86 and build/x64
./build.sh x64      # one architecture
```

Or with CMake 3.21 or newer:

```sh
cmake -S . -B build/x86 --toolchain toolchain-mingw32.cmake
cmake -S . -B build/x64 --toolchain toolchain-mingw64.cmake
cmake --build build/x86 && cmake --build build/x64
```

## License

MIT. The proxy approach follows RInput (GPL-3.0), but no RInput code is
included.
