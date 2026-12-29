# biopsy

`biopsy` is a standalone [Blood](https://github.com/anomalyco/blood) port of `oh-snap`. It replaces Windows Snipping Tool with a 1.50 MB native binary powered by pure-Blood DXGI Desktop Duplication and Direct2D GPU rendering.

![biopsy overlay preview](docs/overlay.png)

## Status: v0.2.0

Shipped on Windows:

- **Zero-CPU-roundtrip GPU overlay**: pure-Blood `ID3D11Device` + DXGI Desktop Duplication (`CreateSharedBitmap` directly in VRAM) + Direct2D SwapChain presentation (`src/platform/d2d.blood`) over a persistent hidden `biopsy.overlay` HWND. Frame 1 executes entirely on the GPU with zero CPU readback, zero CPU shading, and zero GDI `BitBlt`.
- **Fast capture and PNG encoding**: GPU thread priority (`IDXGIDevice.SetGPUThreadPriority(7)`), `ABOVE_NORMAL_PRIORITY_CLASS`, DXGI auto-recovery on topology/access changes, GDI `BitBlt` fallback, Per-Monitor DPI v2, and a direct BGRA -> PNG encoder using `Sub` filtering + deflate level 1 (auto-drops alpha when opaque).
- **Interactive glass overlay**: GPU charcoal shade, cached-metric Light/Dark pill toolbar with hairline logo divider and rounded `<kbd>` chips, opposite-half docking, drag-triggered opposite-edge dodge with soft dimming, `Tab` flip, 48 px ghost peek, loupe with swatch border, crosshair, Space pan, Shift square lock, lazy window pick, freeform lasso with polygon cutout masking, and particle feedback.
- **Markup editor**: viewport-clamped editor with pen, arrow, box, highlighter, pixelation hide box, color swatches, undo/redo, and save.
- **Redesigned preview card**: non-blocking bottom-right card with edge-to-edge aspect-fit thumbnail, `W x H` metadata pill, frosted close pill, centered `edit` / `pin` / `copy` / `dir` buttons, hover pause (> 4 px movement), 4.5 s countdown bar, and instant close on repeat capture.
- **Tray daemon and hotkeys**: single-instance `biopsy.daemon` with `WM_COPYDATA` IPC, Print Screen / `Win+Shift+S` / `Win+Shift+R` hook, tray menu, `%APPDATA%\biopsy\settings.ini`, cached monitor/theme state, `biopsy install` (copies icon and bundled fonts) / `uninstall`, and `biopsy quit`.
- **Offscreen test mode**: `--offscreen` runs the real Win32 daemon, overlay, and card pipeline offscreen without touching the primary display or tray.
- **Pin, OCR, record, GIF**: always-on-top pin window, local Windows OCR (`biopsy text`), MP4 recording via ffmpeg pipe (`biopsy record`), and GIF export (`biopsy gif`).

| Markup editor | Post-capture preview card |
| --- | --- |
| ![biopsy markup preview](docs/markup.png) | ![biopsy preview card](docs/card.png) |

## Benchmarks (Windows 11, 1920x1080)

Measured head-to-head in warm steady state (10 rounds, identical `WM_COPYDATA` IPC, tight +/-0.1 ms `IsWindowVisible` spin for `window_shown`, and 16x16 `BitBlt` luminance probe for `screen_dimmed`):

| Metric | biopsy (Blood v0.2.0) | oh-snap (Rust) | Windows 11 Snipping Tool |
| --- | ---: | ---: | ---: |
| Release binary size | 1,573,376 B (1.50 MB) | 1,861,632 B (1.78 MB) | UWP / XAML package |
| Window shown (median) | 3.03 ms (min 2.61 ms) | 5.39 ms (min 4.95 ms) | 380.70 ms (min 345.06 ms) |
| Screen dimmed (best / DWM floor) | 12.23 ms (median 17.98 ms) | 11.68 ms (median 12.26 ms) | n/a |
| Speedup vs Snipping Tool | 125.76x faster | 70.64x faster | 1.00x |
| Speedup vs Rust oh-snap | 1.78x faster open / 15.5% smaller | 1.00x | n/a |

Micro-benchmarks (1920x1080, 1 output, `biopsy bench 5`):

- DXGI capture: median `1.332 ms` (`min 1.138 ms`, vs Rust `oh-snap` median `1.6 ms`)
- Direct BGRA -> PNG encode (level 1, `Sub` filter): median `8.922 ms` to `10.586 ms` (`min 5.805 ms`, `228 KB` output vs Rust `6.5 ms` / `396 KB`)
- Full-screen LUT shade (DIB fallback): median `2.016 ms` (`min 1.994 ms`)
- GDI capture fallback: median `15.545 ms` to `19.572 ms`

On per-round raw distribution (`n=10`), 6 of 10 `biopsy` rounds hit the exact `12.48 ms` to `13.04 ms` DWM compositor floor alongside Rust `oh-snap` (`12.33 ms` to `12.95 ms`). The remaining 4 rounds landed one 6 ms `BitBlt` poll later because `biopsy` finished `window_shown` ~1.5 ms earlier before DWM latched the frame.

## Prerequisites

- Blood `0.0.25+` (`blood` on `PATH`)
- LLVM Clang 16+ and `lld-link` (`BLOOD_CC` pointing to `clang.exe`)
- Windows 10/11 x64 SDK
- Optional: `ffmpeg` on `PATH` for `record` and `gif`

## Build and fast offscreen tests

Run the full zero-disruption suite (typecheck, native unit tests, build, CLI smoke checks, preview renders, and persistent warm offscreen overlay lifecycle):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1 -Release
```

`-Release` builds with `--release --lto full`. Warm dev runs finish in ~1.5 s with zero windows on the primary screen.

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
    daemon.blood        Single-instance tray daemon, IPC, hotkeys, GPU/DIB warm cache, settings INI
    install.blood       Install/uninstall helpers, asset copy, and IPC verb parser
    ocr.blood           Windows local OCR runner
    preview.blood       Offscreen preview generator for docs/
    recorder.blood      Screen recording and GIF export via ffmpeg
  core/
    annotate.blood      Annotation stack, undo/redo, flatten
    core_tests.blood    Pure Blood unit tests (14 cases incl. opaque + transparent PNG)
    geometry.blood      PixelRect, intersection, Shift square lock, freeform bounds
    image_ops.blood     Direct BGRA->PNG level-1 encoder, crop, DIB header, pixelate, polygon mask
    mode.blood          Mode and Tool enums plus parsing
    palette.blood       Light/Dark monochrome design tokens
    particles.blood     Trail and burst particle physics
    settings.blood      Settings INI round-trip
    sound.blood         Synthesized RIFF WAV shutter sound
    toolbar.blood       Opposite-half dock, drag dodge, proximity ghost, keycap sizing
  platform/
    cb_addrs.c          12-line symbol-address getter for Blood @c_fn callbacks
    com.blood           Pure-Blood COM @indirect vtable wrapper
    d2d.blood           Pure-Blood Direct2D + DXGI SwapChain GPU overlay presenter
    dxgi.blood          Pre-warmed DXGI Desktop Duplication capturer (GPU-only + lazy readback)
    win32.blood         DPI, priority, monitors, BitBlt, DWM attributes, clipboard, theme
    win32_ui.blood      Win32 windows, hooks, tray icon, IPC, shell execution
  ui/
    canvas.blood        Premultiplied AA SDF renderer with fast-path and vector icons
    card.blood          Post-capture preview card with hover pause and countdown
    dib_surface.blood   DIB surface, bundled Inter/JetBrains Mono fonts, cached toolbar metrics
    markup.blood        Viewport-clamped interactive annotation editor window
    overlay.blood       GPU Direct2D overlay + persistent warm HWND + DIB fallback + offscreen mode
    pin.blood           Always-on-top pin window with safe monitor guard
scripts/
  test.ps1              Fast offscreen verification suite
assets/
  biopsy.ico            App icon embedded via package.blood
  biopsy.svg            Crop-frame and sparkle mark
  fonts/                Bundled Inter (SIL OFL) and JetBrains Mono subsets
```

See [PORTING.md](PORTING.md) for parity status against `oh-snap`.
