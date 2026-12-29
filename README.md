# biopsy

`biopsy` is a standalone [Blood](https://github.com/anomalyco/blood) port of `oh-snap`. It replaces Windows Snipping Tool with a 1.59 MB native binary using direct Win32 and DXGI Desktop Duplication bindings.

![biopsy overlay preview](docs/overlay.png)

## Status: v0.2.0

Shipped on Windows:

- **Fast screen capture**: DXGI Desktop Duplication across multiple monitors with GDI `BitBlt` fallback, Per-Monitor DPI v2, and `CF_DIB` plus PNG clipboard copy.
- **Interactive glass overlay**: cool charcoal shade, floating Light/Dark pill toolbar with hairline logo divider and rounded `<kbd>` chips, opposite-half docking, `Tab` flip, 48 px ghost peek, loupe, crosshair, Space pan, Shift square lock, lazy window pick, freeform lasso, and particle trails.
- **Markup editor**: pen, arrow, box, highlighter, pixelation hide box, color swatches, undo/redo, and save.
- **Redesigned preview card**: non-blocking bottom-right card with edge-to-edge aspect-fit thumbnail, `W x H` metadata pill, frosted close pill, centered `edit` / `pin` / `copy` / `dir` buttons, hover pause (> 4 px movement), 4.5 s countdown bar, and instant close on repeat capture.
- **Tray daemon and hotkeys**: single-instance `biopsy.daemon` with `WM_COPYDATA` IPC, Print Screen / `Win+Shift+S` hook, tray menu, `biopsy install` / `uninstall`, and `biopsy quit`.
- **Offscreen test mode**: `--offscreen` runs the real Win32 daemon, overlay, and card pipeline offscreen without touching the primary display or tray.
- **Pin, OCR, record, GIF**: always-on-top pin window, local Windows OCR (`biopsy text`), MP4 recording via ffmpeg pipe (`biopsy record`), and GIF export (`biopsy gif`).
- **Prebuilt previews**: `biopsy preview docs` renders `overlay.png`, `markup.png`, and `card.png` from the live drawing code.

| Markup editor | Post-capture preview card |
| --- | --- |
| ![biopsy markup preview](docs/markup.png) | ![biopsy preview card](docs/card.png) |

## Benchmarks (Windows 11, 1920x1080, 2 monitors)

Measured with `biopsy bench 5` and new-HWND verified `biopsy bench compare 5` against Windows 11 `SnippingTool.exe`:

| Metric | biopsy (Blood v0.2.0) | Windows 11 Snipping Tool | Ratio |
| --- | ---: | ---: | ---: |
| Release binary size | 1,672,192 B (1.59 MB) | UWP / XAML package | n/a |
| Window shown (warm IPC) | 27.530 ms | 247.717 ms | 8.9x faster |
| Screen dimmed (warm IPC) | 61.879 ms | 247.717 ms (window) | 4.0x faster |
| DXGI capture | min 2.085 ms / median 40.523 ms | n/a | idle desktop wait |
| GDI capture fallback | median 19.362 ms | n/a | n/a |
| PNG encode (1080p) | median 20.092 ms | n/a | 437 KB output |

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

Typical warm runs finish in ~1.4 s with zero windows on the primary screen:

- `blood check`: ~60 ms
- `blood test --engine native`: ~570 ms (default VM lane is ~2.0 s)
- `blood build`: ~410 ms
- CLI + preview + offscreen overlay smoke tests: ~330 ms

Manual build:

```powershell
blood pkg lock
blood check
blood test --engine native
blood build biopsy.main.main --release -o biopsy.exe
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
    daemon.blood        Single-instance tray daemon, IPC, hotkeys, offscreen mode
    install.blood       Install/uninstall helpers and IPC verb parser
    ocr.blood           Windows local OCR runner
    preview.blood       Offscreen preview generator for docs/
    recorder.blood      Screen recording and GIF export via ffmpeg
  core/
    annotate.blood      Annotation stack, undo/redo, flatten
    core_tests.blood    Pure Blood unit tests (13 cases)
    geometry.blood      PixelRect, intersection, Shift square lock, freeform bounds
    image_ops.blood     BGRA/RGBA, crop, DIB header, pixelate, polygon mask, encode
    mode.blood          Mode and Tool enums plus parsing
    palette.blood       Light/Dark monochrome design tokens
    particles.blood     Trail and burst particle physics
    settings.blood      Settings INI round-trip
    sound.blood         Synthesized RIFF WAV shutter sound
    toolbar.blood       Opposite-half dock, proximity ghost trigger, keycap sizing
  platform/
    cb_addrs.c          12-line symbol-address getter for Blood @c_fn callbacks
    com.blood           Pure-Blood COM @indirect vtable wrapper
    dxgi.blood          DXGI Desktop Duplication capturer
    win32.blood         DPI, monitors, BitBlt, DWM attributes, clipboard, theme
    win32_ui.blood      Win32 windows, hooks, tray icon, IPC, shell execution
  ui/
    canvas.blood        Anti-aliased CPU drawing primitives and vector icons
    card.blood          Post-capture preview card with hover pause and countdown
    dib_surface.blood   DIB surface and bundled Inter/JetBrains Mono text rendering
    markup.blood        Interactive annotation editor window
    overlay.blood       Interactive selection overlay and offscreen mode
    pin.blood           Always-on-top pin window
scripts/
  test.ps1              Fast offscreen verification suite
assets/
  biopsy.ico            App icon embedded via package.blood
  biopsy.svg            Crop-frame and sparkle mark
  fonts/                Bundled Inter (SIL OFL) and JetBrains Mono subsets
```

See [PORTING.md](PORTING.md) for parity status against `oh-snap`.
