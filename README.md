# D-Flat

D-Flat Text User Interface Library for Modern Systems

This software is licensed under CC0 1.0 Universal License.

This software was originally published as public domain.

## Overview

D-Flat is a Text User Interface (TUI) library for C applications. Originally developed for DOS, it has been ported to modern operating systems (Linux, macOS, Windows) using VGA text mode emulation with RGFW software surfaces.

The port maintains the original D-Flat API while replacing DOS-specific hardware access with a pure C VGA emulation layer that renders to a graphics window.

## Features

- **Pure C11** - No C++ required
- **Cross-platform** - Linux (X11), macOS (Cocoa), Windows (GDI)
- **VGA Text Mode Emulation** - 16-color palette, 8x16 font rendering
- **Complete Window System** - 20 window classes with inheritance
- **Message-driven Architecture** - Event-based programming model
- **Dialog Boxes** - Modal and modeless dialogs
- **Menu System** - Menubars, popdown menus, command handling
- **Text Editing** - Editboxes, textboxes, listboxes, comboboxes
- **Help System** - Compressed help files with Huffman compression
- **Graphics** - Picture box for drawing lines, boxes, and bar charts

## Building

### Prerequisites

- **Linux**: X11 development libraries (`libx11-dev`, `libxrandr-dev`)
- **macOS**: Xcode command line tools
- **Windows**: MinGW or similar

### Build Commands

```bash
make          # Build the static library, memopad example, and tools
make lib      # Build only the static library (build/<platform>/libdflat.a)
make memopad  # Build the memopad example application
make tools    # Build the huffc and fixhelp help-file tools
make test     # Build and run the test suite (headless)
make clean    # Clean build artifacts
make rebuild  # Clean and rebuild
make info     # Show build information
```

### Build Output

The build produces in `build/<platform>/` (`build/windows/`, `build/linux/`, or `build/macos/`; variants like `build/linux-headless/` share the same root):

- `libdflat.a` - Static library containing the D-Flat library
- `memopad` - Example application (memopad text editor)
- `huffc`, `fixhelp` - Help-file compression tools
- `dflat_tests` - greatest.h test runner (in `build/<platform>-headless/`, via `make test`)

### Platform Detection

The Makefile automatically detects the platform and selects the appropriate libraries:

- **Linux**: Links with `-lX11 -lXrandr -lm`
- **macOS**: Links with Cocoa frameworks
- **Windows**: Links with GDI libraries

## Running

```bash
./build/<platform>/memopad
```

The example application (memopad) is a multiple-document text editor that demonstrates D-Flat's capabilities.

## Project Structure

```
D-Flat/
├── include/           # Header files
│   ├── dflat.h       # Main D-Flat header
│   ├── dflatmsg.h    # Message definitions
│   ├── commands.h    # Command codes
│   ├── menu.h        # Menu structures
│   ├── video.h       # Video functions
│   ├── vga_emu.h     # VGA emulation header
│   └── RGFW.h        # RGFW windowing library
├── src/             # D-Flat library sources (compiled into libdflat.a)
│   ├── window.c         # Window management
│   ├── message.c        # Message dispatching
│   ├── video.c          # Video functions
│   ├── vga_emu.c        # VGA emulation implementation
│   ├── dfappl.cpp       # DFWrap C++ wrappers (first-class sources)
│   └── ...              # Other D-Flat components
├── examples/
│   └── memopad/      # Example application (text editor)
│       ├── memopad.c     # Source code
│       └── memopad.txt   # Help file source / format documentation
├── tools/            # Host utilities
│   ├── huffc.c       # Help file compressor (.txt -> .hlp)
│   └── fixhelp.c     # Help file index builder
├── tests/            # Test programs
│   ├── minimal_test.c
│   └── test_vga.c
├── doc/              # Documentation
│   ├── API_REFERENCE.md    # Complete API reference
│   └── EN/README         # Historical information
├── build/<platform>/  # Build output (gitignored)
└── Makefile          # Build system
```

## Documentation

- **[API Reference](doc/API_REFERENCE.md)** - Complete API documentation including window classes, messages, attributes, and functions
- **[Historical README](doc/EN/README)** - Original D-Flat history and credits

## Quick Start

### Basic Application Structure

```c
#include "dflat.h"

int main(int argc, char *argv[])
{
    // Initialize message processing
    if (!init_messages())
        return 1;

    // Initialize VGA emulation
    if (!vga_init("My Application"))
        return 1;

    // Create application window
    WINDOW wnd = CreateWindow(
        APPLICATION,           // Window class
        "My Application",     // Title
        0, 0,                 // Position
        25, 80,               // Dimensions (rows, cols)
        NULL,                 // Extension data
        NULL,                 // Parent (NULL = APPLICATION)
        NULL,                 // Window procedure (NULL = default)
        HASBORDER | TITLEBAR  // Attributes
    );

    // Show the window
    SendMessage(wnd, SHOW_WINDOW, 0, 0);
    SendMessage(wnd, SETFOCUS, TRUE, 0);

    // Message loop
    while (dispatch_message())
        ;

    // Cleanup
    vga_shutdown();
    return 0;
}
```

### Creating a Dialog Box

```c
static DBOX my_dialog[] = {
    {TEXT, 0, 0, 30, 1, 0, 0, "Enter your name:", 0},
    {EDITBOX, ID_NAME, 0, 30, 1, 30, 0, NULL, 0},
    {BUTTON, ID_OK, 10, 3, 0, 0, 0, "OK", 0},
    {BUTTON, ID_CANCEL, 20, 3, 0, 0, 0, "Cancel", 0},
    {0, 0, 0, 0, 0, 0, 0, NULL, 0}
};

if (DialogBox(wnd, my_dialog, TRUE, NULL)) {
    // User pressed OK
    char *name = GetEditBoxText(my_dialog, ID_NAME);
    // Use the name...
}
```

## VGA Emulation

The modern port uses VGA text mode emulation with the following features:

### VGA Palette

16-color VGA palette (CGA/EGA/VGA standard):

- 0: Black, 1: Blue, 2: Green, 3: Cyan
- 4: Red, 5: Magenta, 6: Brown, 7: Light Gray
- 8: Dark Gray, 9: Light Blue, 10: Light Green, 11: Light Cyan
- 12: Light Red, 13: Light Magenta, 14: Yellow, 15: White

### VGA Font

Full 8x16 font data for all 256 characters, rendered from the original VGA font.

### Cursor Rendering

White block cursor at character position for visual feedback.

## Help System

D-Flat uses compressed help files with Huffman compression.

### Creating Help Files

1. Create a text file with help content (e.g., `appname.txt`)
2. Compress to help file:

   ```bash
   ./build/<platform>/huffc appname.txt appname.hlp
   ./build/<platform>/fixhelp appname
   ```

### Using Help Files

```c
LoadHelpFile("appname");      // Load at startup
DisplayHelp(wnd, "Topic");   // Display help
UnLoadHelpFile();             // Unload when done
```

## History

- **1991**: Al Stevens released first version of D-Flat
- **1995**: Al Stevens released D-Flat 2.0
- **2017-2018**: Alexey Frunze applied changes to D-Flat
- **2020-present**: Ercan Ersoy updates D-Flat
- **2024**: Ported to modern systems with VGA emulation

## Credits

- **Al Stevens**: Original author of D-Flat Library
- **Alexey Frunze**: Contributions (2017, 2018)
- **Ercan Ersoy**: Updates since 2020
- **Dr. Dobb's Journal**: Original publisher

## License

This software is licensed under CC0 1.0 Universal License. You may use it in your applications without restriction. Credit to Dr. Dobb's Journal as the original publisher is appreciated.

## Contributing

Contributions are welcome! Please ensure:

- Code follows the existing style
- Changes are pure C11 compatible
- Cross-platform compatibility is maintained
- VGA emulation layer is not broken

## Porting Notes

This modern port replaces:

- DOS BIOS interrupts with RGFW windowing
- Direct VGA memory access with software surface rendering
- DOS mouse driver with RGFW mouse events
- DOS keyboard input with RGFW keyboard events

The API remains compatible with the original D-Flat, so existing D-Flat applications can be ported with minimal changes.
