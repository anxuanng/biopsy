# biopsy

`biopsy` is a standalone [Blood](https://github.com/anomalyco/blood) port of `oh-snap`. It replaces Windows Snipping Tool with a 1.54 MB native binary using direct Win32 and DXGI Desktop Duplication bindings.

![biopsy overlay preview](docs/overlay.png)

## Status: v0.2.0

Shipped on Windows:

- **Fast screen capture**: pre-warmed DXGI Desktop Duplication with zero-allocation buffer reuse, GDI `BitBlt` fallback, Per-Monitor DPI v2, and `CF_DIB` plus PNG clipboard copy.
- **Interactive glass overlay**: cool charcoal shade via 256-entry LUT, floating Light/Dark pill toolbar with hairline logo divider and rounded `<kbd>` chips, opposite-half docking, drag-triggered opposite-edge dodge with soft dimming, `Tab` flip, 48 px ghost peek, loupe, crosshair, Space pan, Shift square lock, lazy window pick, freeform lasso, and particle trails.
- **Markup editor**: pen, arrow, box, highlighter, pixelation hide box, color swatches, undo/redo, and save.
- **Redesigned preview card**: non-blocking bottom-right card with edge-to-edge aspect-fit thumbnail, `W x H` metadata pill, frosted close pill, centered `edit` / `pin` / `copy` / `dir` buttons, hover pause (> 4 px movement), 4.5 s countdown bar, and instant close on repeat capture.
- **Tray daemon and hotkeys**: single-instance `biopsy.daemon` with `WM_COPYDATA` IPC, Print Screen / `Win+Shift+S` hook, tray menu, cached monitor/theme state, `biopsy install` / `uninstall`, and `biopsy quit`.
- **Offscreen test mode**: `--offscreen` runs the real Win32 daemon, overlay, and card pipeline offscreen without touching the primary display or tray.
- **Pin, OCR, record, GIF**: always-on-top pin window, local Windows OCR (`biopsy text`), MP4 recording via ffmpeg pipe (`biopsy record`), and GIF export (`biopsy gif`).
- **Prebuilt previews**: `biopsy preview docs` renders `overlay.png`, `markup.png`, and `card.png` from the live drawing code.

| Markup editor | Post-capture preview card |
| --- | --- |
| ![biopsy markup preview](docs/markup.png) | ![biopsy preview card](docs/card.png) |

## Benchmarks (Windows 11, 1920x1080)

Measured head-to-head in warm steady state (5 rounds, identical `WM_COPYDATA` IPC and 96x54 GDI `StretchBlt` luminance probe, `IsWindowVisible` check across all three apps):

| Metric | biopsy (Blood v0.2.0) | oh-snap (Rust) | Windows 11 Snipping Tool |
| --- | ---: | ---: | ---: |
| Release binary size | 1,609,728 B (1.54 MB) | 1,861,632 B (1.78 MB) | UWP / XAML package |
| Window shown (median) | 18.74 ms (min 12.32 ms) | 20.08 ms (min 17.52 ms) | 395.21 ms (min 365.67 ms) |
| Screen dimmed (median) | 34.33 ms (min 28.83 ms) | 35.42 ms (min 30.93 ms) | n/a |
| Speedup vs Snipping Tool | 21.09x faster | 19.68x faster | 1.00x |
| Speedup vs Rust oh-snap | 1.07x shown / 1.03x dimmed | 1.00x | n/a |

Micro-benchmarks (`biopsy bench 5`, 1920x1080, 1 output):

- DXGI capture: median `1.208 ms` (`min 0.766 ms`, `max 2.987 ms`)
- Full-screen LUT shade: median `1.141 ms` (`min 1.040 ms`, `max 1.429 ms`)
- GDI capture fallback: median `15.545 ms` (`min 12.886 ms`, `max 19.235 ms`)
- PNG encode (1080p): median `26.050 ms` (`min 15.897 ms`, `max 29.350 ms`, `206 KB`)

## Prerequisites

- Blood `0.0.25+` (`blood` on `PATH`)
- LLVM Clang 16+ and `lld-link` (`BLOOD_CC` pointing to `clang.exe`)
- Windows 10/11 x64 SDK
- Optional: `ffmpeg` on `PATH` for `record` and `gif`

## Build and fast offscreen tests

Run the full zero-disruption suite (typecheck, native unit tests, build, CLI smoke checks, preview renders, and offscreen overlay lifecycle):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1 -Release
```

`-Release` builds with `--release --lto full`. Warm dev runs finish in ~1.5 s with zero windows on the primary screen:

- `blood check`: ~60 ms
- `blood test --engine native`: ~570 ms (14 unit tests)
- `blood build`: ~410 ms
- CLI + preview + offscreen overlay smoke tests: ~330 ms

Manual release build:

```powershell
blood pkg lock
blood check
blood test --engine native
blood build biopsy.main.main --release --lto full -o biopsy.exe
```

## Usage

```powershell
.\biopsy.exe                                         # start tray daemon with hooks
.\biopsy.exe daemon --no-hooks --offscreen            # isolated test daemon
.\biopsy.exe screens --json
.\biopsy.exe capture --screen 0 --out shot.png --json
.\biopsy.exe capture --rect 0,0,640,360 --format jpg --no-clipboard --out crop.jpg
.\biopsy.exe edit shot.png
.\biopsy.exe pin shot.png
.\biopsy.exe text shot.png
.\biopsy.exe record --rect 0,0,640,360 --seconds 5 --fps 30 --out clip.mp4
.\biopsy.exe gif clip.mp4 --fps 15 --width 960 --out clip.gif
.\biopsy.exe preview docs
.\biopsy.exe bench 5
.\biopsy.exe bench compare 5
.\biopsy.exe install | uninstall | quit
```

## Architecture

```text
src/
  main.blood            CLI entrypoint and subcommand dispatch
  app/
    compare.blood       New-HWND latency benchmark vs Windows Snipping Tool
    daemon.blood        Single-instance tray daemon, IPC, hotkeys, warm cache, offscreen mode
    install.blood       Install/uninstall helpers and IPC verb parser
    ocr.blood           Windows local OCR runner
    preview.blood       Offscreen preview generator for docs/
    recorder.blood      Screen recording and GIF export via ffmpeg
  core/
    annotate.blood      Annotation stack, undo/redo, flatten
    core_tests.blood    Pure Blood unit tests (14 cases)
    geometry.blood      PixelRect, intersection, Shift square lock, freeform bounds
    image_ops.blood     BGRA/RGBA, crop, DIB header, pixelate, polygon mask, encode
    mode.blood          Mode and Tool enums plus parsing
    palette.blood       Light/Dark monochrome design tokens
    particles.blood     Trail and burst particle physics
    settings.blood      Settings INI round-trip
    sound.blood         Synthesized RIFF WAV shutter sound
    toolbar.blood       Opposite-half dock, drag dodge, proximity ghost, keycap sizing
  platform/
    cb_addrs.c          12-line symbol-address getter for Blood @c_fn callbacks
    com.blood           Pure-Blood COM @indirect vtable wrapper
    dxgi.blood          Pre-warmed DXGI Desktop Duplication capturer
    win32.blood         DPI, monitors, BitBlt, DWM attributes, clipboard, theme
    win32_ui.blood      Win32 windows, hooks, tray icon, IPC, shell execution
  ui/
    canvas.blood        Anti-aliased SDF renderer with fast-path and vector icons
    card.blood          Post-capture preview card with hover pause and countdown
    dib_surface.blood   DIB surface and bundled Inter/JetBrains Mono text rendering
    markup.blood        Interactive annotation editor window
    overlay.blood       Interactive overlay, warm buffers, LUT shade, offscreen mode
    pin.blood           Always-on-top pin window
scripts/
  test.ps1              Fast offscreen verification suite
assets/
  biopsy.ico            App icon embedded via package.blood
  biopsy.svg            Crop-frame and sparkle mark
  fonts/                Bundled Inter (SIL OFL) and JetBrains Mono subsets
```

See [PORTING.md](PORTING.md) for parity status against `oh-snap`.
