# D-Flat

D-Flat Text User Interface Library for Modern Systems

Licensed under CC0 1.0 Universal (originally published as public domain).

## Overview

D-Flat is a Text User Interface (TUI) library for C applications, with
C++ wrapper classes (DFWrap) as first-class sources. Originally developed
for DOS, it has been ported to Linux, macOS, and Windows: a pure C VGA
text-mode emulation layer renders the character grid to a modern window
via RGFW, while the original D-Flat API is preserved.

## Features

- Cross-platform: Linux (X11), macOS (Cocoa), Windows (GDI)
- VGA text mode emulation: 16-color palette, 8x16 font rendering
- Complete window system: 20 window classes with inheritance
- Message-driven, event-based architecture
- Dialogs, menus, editboxes, textboxes, listboxes, comboboxes
- Compressed help-file system (Huffman compression)
- C++ DFWrap wrapper classes (`src/*.cpp`)
- `DFLAT_HEADLESS` build mode for display-free testing

## Building

### Prerequisites

- **Linux**: X11 development libraries (`libx11-dev`, `libxrandr-dev`)
- **macOS**: Xcode command line tools
- **Windows**: LLVM-MinGW or similar

### Commands

```bash
make          # Build the static library, examples, and tools
make lib      # Build only the static library
make memopad  # Build the memopad example application
make test     # Build and run the headless test suite
make clean    # Clean build artifacts
```

Output goes to `build/<platform>/` (`build/linux/`, `build/windows/`,
`build/macos/`). Variants share the same root: `build/<platform>-headless/`
for `make test`, `build/<platform>-release/` for `make release`, and
`BUILD=build/asan` for sanitizer builds. `make test` is the CI entry
point — it builds and runs the whole suite with no display required.

## Running

```bash
./build/<platform>/memopad   # C text editor example
./build/<platform>/edit      # C++ / DFWrap editor example
```

## Project Structure

```
D-Flat/
├── include/    # Public headers (dflat.h, dfwrap.h, ...)
├── src/        # Library sources: C core + DFWrap C++ (.cpp)
├── examples/   # memopad (C), edit (C++/DFWrap)
├── tools/      # huffc, fixhelp (help-file tools)
├── tests/      # greatest.h suites -> single dflat_tests runner
├── doc/        # Documentation (see below)
└── Makefile    # Build system
```

## Documentation

- **[API Reference](doc/API_REFERENCE.md)** — window classes, messages,
  attributes, and functions
- **[Design Principles](doc/DESIGN.md)** — capacity management, clipboard,
  rendering, feature availability
- **[Remaining Issues](doc/REMAINING_ISSUES.md)** — known issues, resolved
  history, and roadmap
- **[Credits](doc/CREDITS.md)** — project history and contributor credits
