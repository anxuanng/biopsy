# biopsy

100%-Blood port of `oh-snap` (fast screen snipping tool). Keep zero C source files and keep pure logic decoupled from OS backends.

## Decision tie-breakers

1. **Pure core first**: Geometry, modes, toolbar layout math, palette tokens, settings parsing, and pixel kernels live under `src/core/` with zero `ffi` or OS effects so every rule stays unit-testable on any host.
2. **Blood-only implementation**: Never add C/Rust logic files when Blood `extern service` + `@repr(C)` + `std` + Blood packages (`image`) cover the task directly. The sole C exception is `src/platform/cb_addrs.c` (symbol-address getters only for Blood `@c_fn` callbacks, zero logic) because Blood `0.0.25` cannot coerce `@c_fn` to `u64`.
3. **Exact Win32 ABI layouts**: Verify every `@repr(C)` struct size and field offset against Windows SDK headers before adding new platform bindings.
4. **No hidden allocations or unsafe leaks**: Use `defer` to release every GDI/clipboard handle, force opaque alpha (`0xFF`) after GDI `BitBlt`, and prefer views (`view_of()`) over cloned buffers.
5. **Explicit numeric types and no reserved names**: Keep explicit suffixes (`0u64`, `0i32`, `0u8`), `//` comments only, and avoid Blood reserved keywords (`region`, `recur`).

## Verification commands

Ensure `blood` and Clang (`$BLOOD_CC`) are on `PATH`, then run:

- Typecheck & ownership: `blood check`
- Unit tests (fast native lane): `blood test --engine native`
- Full fast offscreen suite (zero main-screen impact): `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1` (add `-Release` for optimized build)
- Release binary: `blood build biopsy.main.main --release -o biopsy.exe`
- Monitor check: `.\biopsy.exe screens --json`
- Capture check: `.\biopsy.exe capture --rect 0,0,640,360 --no-clipboard --out test.png --json`
- Benchmark: `.\biopsy.exe bench 5`
