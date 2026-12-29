# biopsy

`biopsy` is a standalone, 100% [Blood](https://github.com/anomalyco/blood) port of `oh-snap`, built to explore a zero-Rust, zero-C native screenshot and recording tool with explicit effect boundaries and native Win32 FFI.

## Current status: v0.1.0 (Phase 1)

Shipped in Phase 1:

- **Pure Blood core (`src/core/`)**: pixel geometry (`PixelRect`, 1:1 Shift square lock, freeform bounds), capture modes/tools, Light/Dark monochrome palette tokens, toolbar opposite-half docking + ghost proximity + `<kbd>` keycap sizing, settings INI round-trip, and pixel kernels (BGRA->RGBA, crop, top-down `CF_DIB`, privacy pixelate, freeform ray-cast mask, PNG/JPEG encoding via Blood's `image` package).
- **Native Win32 backend (`src/platform/win32.blood`)**: zero-C `extern service Win32` bindings for Per-Monitor DPI v2, multi-monitor enumeration (`EnumDisplayDevicesA` / `EnumDisplaySettingsA`), live screen capture (`BitBlt` + `GetDIBits`), and `CF_DIB` clipboard copy.
- **CLI (`src/main.blood`)**: `--version`, `--help`, `screens`, `capture`, and `bench`.
- **Parity roadmap**: see [PORTING.md](PORTING.md) for the full 5-phase migration plan covering all `oh-snap` subsystems.

## Prerequisites

- Blood `0.0.25+` (`blood` on `PATH`)
- LLVM Clang 16+ and `lld-link` (`BLOOD_CC` pointing to `clang.exe`)
- Windows 10/11 x64 SDK (for Phase 1 live capture backend)

## Build and test

```powershell
blood pkg lock
blood check
blood test
blood build biopsy.main.main --release -o biopsy.exe
```

## Usage

```powershell
.\biopsy.exe --version
.\biopsy.exe screens --json
.\biopsy.exe capture --screen 0 --out shot.png --json
.\biopsy.exe capture --rect 0,0,640,360 --format jpg --no-clipboard --out crop.jpg
.\biopsy.exe bench 5
```

## Architecture

```text
src/
  main.blood            CLI entrypoint, argument parsing, PNG/JPEG output, bench
  core/
    geometry.blood      PixelRect, intersection, Shift square lock, freeform bounds
    mode.blood          Mode and Tool enums + string parsing
    palette.blood       Light/Dark monochrome design tokens
    toolbar.blood       Opposite-half dock, proximity ghost trigger, keycap sizing
    settings.blood      Settings struct + INI parse/format round-trip
    image_ops.blood     BGRA/RGBA, crop, DIB header, pixelate, polygon mask, encode
    core_tests.blood    Unit tests across core modules + PNG round-trip
  platform/
    win32.blood         Pure-Blood Win32 FFI (DPI, monitors, BitBlt capture, CF_DIB)
assets/
  biopsy.ico         App icon embedded into PE resources via package.blood
  biopsy.svg         Monochrome crop-frame + flash mark
  fonts/                Bundled Inter (SIL OFL) and JetBrains Mono subsets
```
