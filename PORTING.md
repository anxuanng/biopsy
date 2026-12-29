# Porting status (`oh-snap` Rust -> `biopsy` Blood)

Module parity between `oh-snap` (Rust) and `biopsy` (Blood v0.2.0 on Windows).

## Completed on Windows (v0.2.0)

| Subsystem | `biopsy` modules | Status |
| --- | --- | --- |
| Geometry, modes, palette, toolbar math, settings | `src/core/{geometry,mode,palette,toolbar,settings}.blood` | Done |
| Direct BGRA->PNG encoder, sound, particles, annotations | `src/core/{image_ops,sound,particles,annotate}.blood` | Done |
| Unit tests (14 pure Blood tests) | `src/core/core_tests.blood` | Done |
| Win32 core, DPI, process priority, clipboard, DWM | `src/platform/win32.blood` | Done |
| Win32 windows, IPC, tray, hooks, shell launch | `src/platform/win32_ui.blood`, `src/platform/cb_addrs.c` | Done |
| Pure-Blood COM `@indirect` + DXGI Desktop Duplication | `src/platform/{com,dxgi}.blood` | Done |
| Pure-Blood Direct2D + DXGI SwapChain GPU presenter | `src/platform/d2d.blood` | Done |
| Premultiplied AA canvas, icons, cached font metrics | `src/ui/{canvas,dib_surface}.blood` | Done |
| GPU overlay + persistent warm HWND + DIB fallback + offscreen mode | `src/ui/overlay.blood` | Done |
| Viewport-clamped markup annotation editor | `src/ui/markup.blood` | Done |
| Redesigned post-capture preview card + hover pause | `src/ui/card.blood` | Done |
| Always-on-top pin window | `src/ui/pin.blood` | Done |
| Tray daemon, hotkeys (`Win+Shift+R`), settings INI, installer | `src/app/{daemon,install}.blood` | Done |
| Windows OCR (`text`) | `src/app/ocr.blood` | Done |
| Recording and GIF export (`record`, `gif`) | `src/app/recorder.blood` | Done |
| Preview renderer and compare benchmark | `src/app/{preview,compare}.blood` | Done |
| Fast offscreen test script | `scripts/test.ps1` | Done |

Notes:

- `src/platform/cb_addrs.c` is the sole C file (~12 lines, symbol-address getters only, zero logic) because Blood `0.0.25` cannot coerce `@c_fn` directly to `u64`.
- `blood lint` reports zero warnings on v0.2.0.

## Remaining optional work

- macOS and Linux backends and desktop UI.
- Native WASAPI loopback and microphone audio mixing during screen recording.
- Interactive settings window, update checker, and video trim UI.
- Built-in QR decoding.
