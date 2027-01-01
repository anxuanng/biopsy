# biopsy

`biopsy` is a standalone [Blood](https://github.com/anomalyco/blood) port of `oh-snap` for **Windows, macOS, and Linux**. It ships as a single ~1.5 MB native binary with zero runtime dependencies.

![biopsy overlay preview](assets/overlay.png)

## Status: v0.3.0

Shipped across Windows, macOS, and Linux:

| Feature | Windows 10/11 | macOS 14+ (Apple Silicon / Intel) | Linux (X11 & Wayland) |
| --- | --- | --- | --- |
| Screen capture | Pure-Blood DXGI Desktop Duplication + Direct2D GPU (GDI fallback) | Native ScreenCaptureKit (`SCScreenshotManager`) + `screencapture` fallback | Dynamic X11 `XGetImage` + XRandR, Wayland `grim` |
| Interactive overlay | Persistent warm Direct2D HWND, drag-dodge bar, loupe, crosshair, lasso, particles | Native `NSWindow` + `CGImage` blit + CoreText, drag-dodge bar, loupe, lasso, particles | Dynamic `dlopen` X11 overlay (`libX11.so.6`), zero `-dev` headers, drag-dodge bar, loupe, lasso |
| Markup, preview card, pin | Native interactive editor, card, always-on-top pin | Native `NSWindow` editor, floating card, always-on-top zoom/opacity pin | Native X11 editor, floating card, always-on-top zoom/opacity pin |
| Clipboard | Win32 `CF_DIB` + `PNG` + Unicode text | Native `NSPasteboard` (PNG + TIFF + text) | `wl-copy` (Wayland) / `xclip` / `xsel` (X11) |
| Local OCR (`biopsy text`) | Built-in `Windows.Media.Ocr` | Built-in Apple `Vision` (`VNRecognizeTextRequest`) | `tesseract` |
| Recording & GIF | `ffmpeg` H.264 MP4 + palette GIF | `ffmpeg` H.264 MP4 + palette GIF | `ffmpeg` H.264 MP4 + palette GIF |
| Daemon, IPC & hotkeys | Single-instance Win32 tray + `WM_COPYDATA` + `PrtSc`/`Win+Shift+S`/`R` | `NSStatusBar` menu bar + Unix domain socket + `Cmd+Shift+4`/`3` + LaunchAgent | Unix domain socket + X11 `Print`/`Shift+Print`/`Ctrl+Print` + XDG autostart |
| Offscreen tests | `scripts/test.ps1` (`--offscreen`, zero main-screen disruption) | `scripts/test.sh` (`--offscreen`) | `xvfb-run bash scripts/test.sh` |

| Markup editor | Post-capture preview card |
| --- | --- |
| ![biopsy markup preview](assets/markup.png) | ![biopsy preview card](assets/card.png) |

## Benchmarks

### Windows 11 (1920x1080, head-to-head 10-round warm steady state)

Measured with identical IPC, tight +/-0.1 ms `IsWindowVisible` spin for `window_shown`, and 16x16 `BitBlt` luminance probe for `screen_dimmed`:

| Metric | biopsy (Blood) | oh-snap (Rust) | Windows 11 Snipping Tool |
| --- | ---: | ---: | ---: |
| Release binary size | 1.50 MB (v0.2.0) / 1.64 MB (v0.3.0) | 1.78 MB (1,861,632 B) | UWP / XAML package |
| Window shown (median) | 3.03 ms (min 2.61 ms) | 5.39 ms (min 4.95 ms) | 380.70 ms (min 345.06 ms) |
| Screen dimmed (best / DWM floor) | 12.23 ms (median 17.98 ms) | 11.68 ms (median 12.26 ms) | n/a |
| Speedup vs Snipping Tool | 125.76x faster | 70.64x faster | 1.00x |
| Speedup vs Rust oh-snap | 1.78x faster open | 1.00x | n/a |

### macOS Apple Silicon (1470x956, `biopsy bench 3`)

- Release ARM64 binary: **1.44 MB** (`1,506,387 B`)
- Full-screen LUT shade: median **`0.929 ms`** (`min 0.877 ms`)
- Direct BGRA -> PNG encode (level 1, `Sub` filter): median **`2.329 ms`** (`min 2.152 ms`)

## Prerequisites

- Blood `0.0.28+` (`blood` on `PATH`)
- **Windows:** LLVM Clang 16+ (`BLOOD_CC` pointing to `clang.exe`) and Windows 10/11 x64 SDK
- **macOS:** Xcode Command Line Tools (`clang` with system frameworks; zero external libraries)
- **Linux:** `clang` (no X11 `-dev` headers needed; `libX11.so.6` and `libXrandr.so.2` load dynamically via `dlopen`). Optional runtime helpers: `wl-copy`/`grim` on Wayland, `xclip` on X11, `tesseract` for OCR, `ffmpeg` for video/GIF.

## Build and test

### Windows

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1 -Release
blood build biopsy.main.main --release --lto full -o biopsy.exe
```

### macOS and Linux

```bash
bash scripts/build.sh release biopsy
bash scripts/test.sh --release
bash scripts/install.sh
```

## Usage

```text
biopsy                                               # start tray/hotkey daemon
biopsy daemon --no-hooks --offscreen                 # isolated offscreen test daemon
biopsy screens --json                                # list monitors (with platform tag on Unix)
biopsy capture --screen 0 --out shot.png --json
biopsy capture --rect 0,0,640,360 --format jpg --no-clipboard --out crop.jpg
biopsy capture region | window | screen | freeform | last
biopsy edit shot.png
biopsy pin shot.png
biopsy text shot.png
biopsy record --rect 0,0,640,360 --seconds 5 --fps 30 --out clip.mp4
biopsy gif clip.mp4 --fps 15 --width 960 --out clip.gif
biopsy preview docs
biopsy bench 5
biopsy install | uninstall | quit
```

## Architecture

```text
src/
  main.blood              Windows CLI entrypoint (pure-Blood DXGI + Direct2D)
  unix_main.blood         macOS & Linux CLI entrypoint
  core/                   100% OS-agnostic Blood core (geometry, cli, mode, palette, toolbar,
                          settings, image_ops PNG/JPG, sound, particles, annotate, 15 unit tests)
  platform/
    com.blood, dxgi.blood, d2d.blood, win32.blood, win32_ui.blood, cb_addrs.c   (Windows)
    unix_abi.h, unix.blood, unix_win32_stubs.c                                  (Shared Unix ABI)
    macos_sys.m, macos_ui.m                                                     (macOS native)
    linux_sys.c, linux_ui.c                                                     (Linux X11/Wayland)
  ui/
    canvas.blood          Pure-Blood premultiplied AA SDF renderer & vector icons (all 3 OSes)
    dib_surface.blood, overlay.blood, card.blood, markup.blood, pin.blood       (Windows UI)
    unix_overlay.blood, unix_windows.blood                                      (macOS & Linux UI)
  app/
    daemon.blood, install.blood, ocr.blood, preview.blood, recorder.blood, compare.blood (Windows)
    unix_daemon.blood                                                           (macOS & Linux)
scripts/
  test.ps1                Fast Windows offscreen test suite
  build.sh, test.sh, install.sh   macOS & Linux build, test, and install scripts
.github/workflows/ci.yml  3-OS CI matrix (ubuntu-24.04 Xvfb, macos-latest, windows-latest)
```

See [PORTING.md](PORTING.md) for module parity details.
