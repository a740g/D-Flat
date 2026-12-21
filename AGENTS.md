# D-Flat agent notes

## C standard

All code must be **gnu17 (C17) or newer** — this is the minimum.
The Makefile enforces it via `CFLAGS = -std=gnu17
-Werror=implicit-function-declaration`. Do not use C11-only
assumptions or older dialects; do not lower the standard; every
function must have a visible prototype.

## Build

- Windows (from WSL): `powershell.exe -NoProfile -File <script>` running
  `mingw32-make PLATFORM=windows` in the repo root (LLVM-MinGW UCRT
  toolchain). Kill any running `memopad*.exe` first or the linker
  fails with Permission denied.
- Linux: `make` (or `make lib` for just the static library).
- Output goes to `build/<platform>/` (`build/linux/`,
  `build/windows/`, `build/macos/`); Windows exe is
  `build/windows/memopad.exe`. Variants share the `build/` root:
  `-headless`, `-release`, `asan` (via `BUILD=build/asan`).
- Tests use [greatest.h](tests/greatest.h): all suites compile into a
  single `dflat_tests` runner (`tests/runner.c` + `tests/testenv.c`
  shared env). `make test` (Linux) / `mingw32-make PLATFORM=windows
  test` builds the lib with `DFLAT_HEADLESS` (text grid only, no
  OS window) into `build/<platform>-headless/` and runs the runner
  once -- this is the CI entry point. Filter with `-s <suite>` / `-t <test>` / `-x <exclude>` /
  `-l` (list); `-s`/`-t` are single substring filters (last wins).
  `make test-runner` builds the same runner against the full
  (non-headless) lib. Interactive probes (keytest, test_vga) were removed — keep all
  tests non-interactive for CI.

## Vendored libraries

Vendored libraries in D-Flat (e.g. `include/platform.h`, `include/ini.h`)
are considered fully integrated into the project — not third-party
dependencies. When bugs are found in them, fix them in place rather
than working around them in caller code.

## Documentation

Always update the API docs (`doc/API_REFERENCE.md`) whenever making
changes that affect the public API, window attributes, messages, or
observable library behavior.

## Git

- Local repo identity is configured (`Samuel Gomes
  <samuel_gomes@outlook.com>`); global git config is empty — do not
  change git config, the local setting is intentional.
