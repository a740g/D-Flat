# D-Flat

![Screenshot](screenshot.gif)

D-Flat Text User Interface Library for Modern Systems

Licensed under CC0 1.0 Universal (originally published as public domain).

## Overview

D-Flat is a text-mode UI library for C, with first-class C++ wrapper
classes (DFWrap). Originally written for DOS, it now runs on Linux,
macOS, and Windows: the framework renders a character grid — VGA text
mode emulation with a 16-color palette and 8x16 font — to a native OS
window through a platform layer, rendered with OpenGL.

## Features

- Cross-platform: Linux (X11), macOS (Cocoa), Windows (Win32)
- VGA text-mode emulation: 16-color palette, 8x16 font, integer-scaled zoom
- Window system: 21 window classes with a single-inheritance hierarchy
- Message-driven, event-based architecture
- Dialogs, menus, editors, listboxes, comboboxes, scrollbars
- Compressed help-file system (Huffman compression)
- C API (`df_*` functions) and C++ API (`dfWindow`, `dfApplication`,
  `dfDialog`) — see `doc/API_REFERENCE.md`
- `DFLAT_HEADLESS` build mode for display-free testing

## Building

### Prerequisites

- **Linux**: X11 and OpenGL development libraries (`libx11-dev`,
  `libxrandr-dev`, `libgl1-mesa-dev` or equivalent)
- **macOS**: Xcode command line tools
- **Windows**: LLVM-MinGW or similar

### Commands

```bash
make          # Build the static library, examples, and tools
make lib      # Build only the static library
make test     # Build and run the headless test suite
make clean    # Clean build artifacts
```

Output goes to `build/<platform>/` (`build/linux/`, `build/windows/`,
`build/macos/`). `make test` is the CI entry point — it builds and runs
the whole suite with no display required.

## Running

```bash
./build/<platform>/memopad   # C text editor example
./build/<platform>/edit      # C++ / DFWrap editor example
```

## Documentation

- **[API Reference](doc/API_REFERENCE.md)** — window classes, messages,
  attributes, and functions (C and C++ APIs)
- **[Design Principles](doc/DESIGN.md)** — capacity management, clipboard,
  rendering, feature availability
- **[Future Work](doc/FUTURE_WORK.md)** — deferred features and residual
  verification items
- **[Credits](doc/CREDITS.md)** — project history and contributor credits
