# borderless-rawinput

A 32-bit Win32 helper DLL for Proton/Wine games (native Wayland / winewayland)
that does two things with plain Win32 calls — no input hooks, no injector
required:

1. **Borderless fullscreen.** Strips the game window's frame and sizes it to the
   monitor. Wine infers fullscreen from a window that covers the monitor and
   sets the Wayland toplevel fullscreen, so the compositor shows it borderless
   and alt-tab keeps working.
2. **Native raw input.** Hides and clips the cursor while the game is
   foreground. Under winewayland that triggers a pointer lock + relative mode,
   which feeds unaccelerated raw deltas into the Win32 cursor itself, so games
   that read `GetCursorPos` (Black Ops 1, etc.) get raw input without RInput.

It does **not** do resolution stretching — handle that separately.

## Building

Requires the 32-bit mingw-w64 toolchain (`i686-w64-mingw32-gcc`).

On Arch/CachyOS: `sudo pacman -S mingw-w64-gcc`

```sh
./build.sh
```

or with CMake:

```sh
cmake -S . -B build --toolchain toolchain-mingw32.cmake
cmake --build build
```

Outputs in `build/`:

| File | Use |
|---|---|
| `borderless_rawinput.dll` | Plain DLL, for an injector or `LoadLibrary` |
| `version.dll` | Proxy — `WINEDLLOVERRIDES="version=n,b"` |
| `dsound.dll` | Proxy — `WINEDLLOVERRIDES="dsound=n,b"` |

## Deploying (proxy method)

Copy `version.dll` (or `dsound.dll`) next to the game's exe, then add the
override to the Steam launch options:

```
WINEDLLOVERRIDES="version=n,b" %command%
```

The DLL self-initializes on load. Run the game in **windowed mode** (BO1:
`seta r_fullscreen "0"`); the helper converts that window into borderless
fullscreen. If `version.dll` does not engage (some
Proton builds cache the builtin resolution), use `dsound.dll` with
`dsound=n,b` instead.

## Configuration

| Env var | Default | Effect |
|---|---|---|
| `BLRI_BORDERLESS` | `1` | Set `0` to leave the window alone |
| `BLRI_CURSOR` | `1` | Set `0` to leave the cursor alone |
| `BLRI_DEBUG` | `0` | Set `1` for verbose focus and cursor-lock logging |

## Diagnostics

Logs to the process stderr (captured by `PROTON_LOG=1`) and to
`%TEMP%\borderless_rawinput.log` inside the Wine prefix.

## Status

Verified end to end on Black Ops 1 MP under Proton-Wineland: borderless
fullscreen, native raw input, and working alt-tab. The game must run in
windowed mode (BO1: `seta r_fullscreen "0"` in `players/config_mp.cfg`); the
helper turns that into borderless fullscreen. The dsound/version proxies are
trampolines into Wine's builtins.

## License

MIT. Deployment patterns (proxy-DLL forwarders, injector concept) follow the
RInput project (GPL-3.0); no RInput code is included here.
