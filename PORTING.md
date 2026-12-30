# Porting status (`oh-snap` Rust -> `biopsy` Blood)

Module parity between `oh-snap` (Rust) and `biopsy` (Blood v0.3.0 across Windows, macOS, and Linux).

## Completed (v0.3.0)

| Subsystem | `biopsy` modules | Platforms | Status |
| --- | --- | --- | --- |
| Geometry, CLI helpers, modes, palette, toolbar, settings | `src/core/{geometry,cli,mode,palette,toolbar,settings}.blood` | Win / macOS / Linux | Done |
| Direct BGRA->PNG encoder, sound, particles, annotations | `src/core/{image_ops,sound,particles,annotate}.blood` | Win / macOS / Linux | Done |
| Pure-Blood SDF canvas & vector icons | `src/ui/canvas.blood` | Win / macOS / Linux | Done |
| Unit tests (15 pure Blood tests) | `src/core/core_tests.blood` | Win / macOS / Linux | Done |
| Windows DXGI + Direct2D GPU overlay, tray, hooks, OCR | `src/platform/{com,dxgi,d2d,win32,win32_ui}.blood`, `src/ui/{overlay,card,markup,pin,dib_surface}.blood`, `src/app/*` | Windows | Done |
| macOS ScreenCaptureKit, AppKit overlay/markup/card/pin, CoreText, Vision OCR, NSPasteboard, NSStatusBar, Carbon hotkeys, LaunchAgent | `src/platform/{unix_abi.h,unix.blood,macos_sys.m,macos_ui.m}`, `src/ui/{unix_overlay,unix_windows}.blood`, `src/app/unix_daemon.blood`, `src/unix_main.blood` | macOS | Done |
| Linux dynamic X11 (`dlopen` `libX11.so.6`/`libXrandr.so.2`), Wayland `grim`/`wl-copy`, X11 overlay/markup/card/pin, `tesseract` OCR, `Print` hotkeys, XDG autostart | `src/platform/{unix_abi.h,unix.blood,linux_sys.c,linux_ui.c}`, `src/ui/{unix_overlay,unix_windows}.blood`, `src/app/unix_daemon.blood`, `src/unix_main.blood` | Linux | Done |
| Recording & GIF export (`ffmpeg`) | `src/app/recorder.blood`, `src/app/unix_daemon.blood` | Win / macOS / Linux | Done |
| 3-OS CI & offscreen tests | `scripts/{test.ps1,build.sh,test.sh,install.sh}`, `.github/workflows/ci.yml` | Win / macOS / Linux | Done |

## Remaining optional work

- Native Wayland layer-shell interactive overlay (currently uses XWayland/X11 for interactive overlay and `grim` for capture).
- Native audio capture (WASAPI loopback / CoreAudio / PipeWire) during screen recording.
- Interactive settings window, self-updater, and video trim UI.
- Built-in QR decoding.
