# D-Flat Porting Plan: VGA Emulation with RGFW (Pure C)

## Executive Summary

This document outlines the plan to port the D-Flat Text User Interface library from DOS to modern operating systems (Windows, macOS, Linux) by replacing the terminal/console output with VGA text mode emulation using RGFW software surfaces. **The entire port will be done in pure C** - we will adapt NTUI's C++ VGA emulation code to C, ensuring D-Flat remains a pure C project.

## Current State Analysis

### D-Flat Architecture

**Platform Dependencies:**
- DOS BIOS interrupts (VIDEO 0x10, KEYBRD 0x16, MOUSE 0x33)
- Direct video memory access (0xB800 segment for VGA text mode)
- DOS mouse driver
- Near/far pointers (segmented memory model)
- Turbo C/Borland C++ specific functions

**Core Components:**
1. **Video System** (`video.c`, `video.h`):
   - Direct VGA memory access via `poke()`, `peek()`, `movedata()`
   - Hardware scrolling via BIOS int 0x10
   - CGA "snow" handling with retrace synchronization
   - Screen dimensions from BIOS data area (0x40:0x4a, 0x40:0x84)

2. **Console System** (`console.c`):
   - BIOS video mode detection
   - Cursor management via BIOS
   - Keyboard input via BIOS int 0x16
   - Sound generation via hardware ports
   - EGA/VGA detection

3. **Mouse System** (`mouse.c`):
   - DOS mouse driver (int 0x33)
   - Mouse cursor show/hide
   - Button state and position

4. **Window System** (`window.c`, `message.c`):
   - Message-based event system
   - Window class hierarchy
   - wndproc callback architecture
   - Z-order management

5. **Color System**:
   - 16 VGA colors (0-15)
   - Attribute byte format: (bg << 4) | fg
   - Per-class color schemes

### NTUI VGA Emulation Architecture (to be adapted to C)

**Key Features (will be adapted to C):**
- C++ object-oriented API with singleton pattern → C struct with global instance
- RGFW for cross-platform windowing (X11/Cocoa/GDI) - C-compatible
- Software surface rendering (pixel buffer → RGFW surface) - same in C
- VGA 8x16 font bitmap (256 characters) - pure C data
- 80x25 text mode (resizable) - same in C
- Event loop with keyboard/mouse/window events - same in C
- VGA color palette (16 colors) - pure C data
- Blink support - same in C
- Cursor emulation - same in C

**Original C++ API** (`vga.hpp`) - will be adapted to C:
```cpp
class TextModeRenderer {
    bool init();
    void shutdown();
    void clearScreen();
    void writeChar(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr);
    void writeString(std::string_view str, uint16_t row, uint16_t col, uint8_t attr);
    void setCursor(uint16_t row, uint16_t col);
    void setCursorVisible(bool visible);
    void processEvents();
    bool shouldClose() const;
    uint16_t getMouseButtons() const;
    std::pair<uint16_t, uint16_t> getMousePosition() const;
    uint16_t getLastKey() const;
    // ... color constants, etc.
};
```

**Will become C API** (see VGA Emulation C Struct Design section below)

## Porting Strategy

### Approach: Pure C Implementation

Since D-Flat is pure C, we will adapt NTUI's VGA emulation code to pure C. This means:

1. Copy and adapt NTUI's vga.cpp to pure C (remove C++ classes, use structs)
2. Use RGFW directly (it's C-compatible)
3. Keep D-Flat as pure C
4. No C++ compilation needed - entire project stays C

### Phase 1: Foundation (Pure C VGA Emulation)

**1.1 Adapt NTUI VGA Code to Pure C**

Create `src/vga_emu.h` and `src/vga_emu.c`:

```c
/* vga_emu.h - C compatibility layer for NTUI VGA emulation */
#ifndef VGA_EMU_H
#define VGA_EMU_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Initialization
bool vga_emu_init(const char* title);
void vga_emu_shutdown(void);

// Screen operations
void vga_emu_clear_screen(void);
void vga_emu_clear_window(uint16_t row1, uint16_t col1, 
                          uint16_t row2, uint16_t col2);

// Character operations
void vga_emu_write_char(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr);
void vga_emu_write_string(const char* str, uint16_t row, uint16_t col, uint8_t attr);
uint16_t vga_emu_read_char(uint16_t row, uint16_t col);

// Block operations (for getvideo/storevideo)
void vga_emu_read_rect(uint16_t row1, uint16_t col1, 
                       uint16_t row2, uint16_t col2, 
                       void* buffer);
void vga_emu_write_rect(uint16_t row1, uint16_t col1, 
                        uint16_t row2, uint16_t col2, 
                        const void* buffer);

// Cursor operations
void vga_emu_set_cursor(uint16_t row, uint16_t col);
void vga_emu_set_cursor_visible(bool visible);
void vga_emu_get_cursor(uint16_t* row, uint16_t* col);

// Event processing
void vga_emu_process_events(void);
bool vga_emu_should_close(void);

// Input
uint16_t vga_emu_get_key(void);
uint16_t vga_emu_get_mouse_buttons(void);
void vga_emu_get_mouse_position(uint16_t* row, uint16_t* col);

// Screen dimensions
uint16_t vga_emu_get_width(void);
uint16_t vga_emu_get_height(void);

// Color helpers
#define VGA_ATTR(fg, bg) ((bg << 4) | (fg & 0x0F))

// Color constants (matching D-Flat)
#define VGA_BLACK     0
#define VGA_BLUE      1
#define VGA_GREEN     2
#define VGA_CYAN      3
#define VGA_RED       4
#define VGA_MAGENTA   5
#define VGA_BROWN     6
#define VGA_LIGHTGRAY 7
#define VGA_DARKGRAY  8
#define VGA_LIGHTBLUE 9
#define VGA_LIGHTGREEN 10
#define VGA_LIGHTCYAN  11
#define VGA_LIGHTRED   12
#define VGA_LIGHTMAGENTA 13
#define VGA_YELLOW     14
#define VGA_WHITE      15

#ifdef __cplusplus
}
#endif

#endif // VGA_EMU_H
```

**1.2 Implement Pure C VGA Emulation**

Implementation in `vga_emu.c` will:
- Adapt NTUI's vga.cpp to pure C (no classes, use structs)
- Use RGFW directly for windowing
- Implement VGA text buffer as simple array
- Implement font rendering from bitmap data
- Handle events with RGFW API

Key adaptations from C++ to C:
- Replace `class TextModeRenderer` with `struct VGA_Renderer`
- Replace `std::unique_ptr` with malloc/free
- Replace `std::string_view` with const char*
- Replace `std::function` callbacks with function pointers
- Remove namespace (use global functions with prefix)

**1.3 Copy Dependencies**

- Copy `RGFW.h` from NTUI to D-Flat `include/` directory
- Copy VGA 8x16 font data from NTUI's vga.cpp to vga_emu.c
- Copy VGA color palette from NTUI's vga.cpp to vga_emu.c

### Phase 2: Replace DOS-Specific Code

**2.1 Replace video.c**

Changes needed:
- Replace `poke()`, `peek()`, `movedata()` with `vga_emu_write_char()`, `vga_emu_read_char()`
- Replace `int86(VIDEO, ...)` scrolling with buffer-based scrolling
- Remove retrace synchronization (not needed with software rendering)
- Replace `video_address` calculation with buffer indexing
- Remove CGA "snow" handling

Key functions to modify:
- `getvideo()` → `vga_emu_read_rect()`
- `storevideo()` → `vga_emu_write_rect()`
- `GetVideoChar()` → `vga_emu_read_char()`
- `PutVideoChar()` → `vga_emu_write_char()`
- `wputch()` → use `vga_emu_write_char()`
- `wputs()` → use `vga_emu_write_string()`
- `scroll_window()` → implement buffer-based scrolling
- `movetoscreen()`, `movefromscreen()` → remove or adapt

**2.2 Replace console.c**

Changes needed:
- Replace `videomode()` with fixed values (80x25)
- Replace `cursor()`, `set_cursor_type()` with `vga_emu_set_cursor()`
- Replace `getkey()` with `vga_emu_get_key()`
- Replace `getshift()` with RGFW modifier key handling
- Remove `beep()` or implement with platform-specific sound
- Remove `isEGA()`, `isVGA()` (always VGA mode)
- Remove `Set25()`, `Set43()`, `Set50()` (fixed 25 lines initially)
- Remove BIOS interrupt calls

Key functions to modify:
- `clearscreen()` → `vga_emu_clear_screen()`
- `getkey()` → `vga_emu_get_key()` with key mapping
- `cursor()` → `vga_emu_set_cursor()`
- `hidecursor()`, `unhidecursor()` → `vga_emu_set_cursor_visible()`
- Remove all `int86()` calls

**2.3 Replace mouse.c**

Changes needed:
- Replace `mouse_installed()` with always true
- Replace `mousebuttons()` with `vga_emu_get_mouse_buttons()`
- Replace `get_mouseposition()` with `vga_emu_get_mouse_position()`
- Remove `set_mouseposition()` (not needed initially)
- Replace `show_mousecursor()`, `hide_mousecursor()` with RGFW cursor handling
- Remove all `int86(MOUSE, ...)` calls

**2.4 Replace system.h**

Changes needed:
- Remove interrupt vector definitions
- Remove BIOS interrupt macros
- Replace `SCREENWIDTH`, `SCREENHEIGHT` with `vga_emu_get_width()`, `vga_emu_get_height()`
- Remove hardware port macros
- Remove `peek()`, `poke()` macros
- Keep color constants (they match VGA)
- Keep message enum and class enum

**2.5 Replace dflat.h**

Changes needed:
- Remove DOS-specific includes (`dos.h`, `bios.h`, `conio.h`)
- Add standard C includes (`stdint.h`, `stdbool.h`)
- Remove far/near pointer macros
- Keep window structure and message system
- Add VGA emulation include

### Phase 3: Event Loop Integration

**3.1 Replace Main Event Loop**

D-Flat's current event loop in `message.c` uses:
- Timer interrupts for timing
- Keyboard interrupts for input
- Mouse interrupts for input

New event loop will:
- Call `vga_emu_process_events()` in main loop
- Use RGFW's event system instead of interrupts
- Implement timing with `clock()` or platform-specific timers
- Map RGFW key codes to D-Flat key codes

**3.2 Key Code Mapping**

Create key mapping function in `vga_emu.cpp`:

```c
// Map RGFW keys to D-Flat key codes
uint16_t map_rgfw_to_dflat_key(uint16_t rgfw_key) {
    // Map F1-F10
    // Map arrow keys
    // Map ALT combinations
    // Map CTRL combinations
    // Return D-Flat key code (with OFFSET if needed)
}
```

**3.3 Timer Implementation**

Replace interrupt-based timers with:
- `clock()` from time.h for basic timing
- Or platform-specific high-resolution timers
- Maintain timer variables in message.c

### Phase 4: Build System (Makefile Only)

**IMPORTANT: This project uses Makefile ONLY. No CMake, no other build systems.**

**4.1 Create Modern Makefile**

Create `Makefile` in the project root (pure C compilation, Makefile only):

```makefile
# D-Flat Makefile - Pure C, Makefile Only
# Cross-platform build for Linux, macOS, Windows

# Detect platform
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
    PLATFORM = linux
else ifeq ($(UNAME_S),Darwin)
    PLATFORM = macos
else
    PLATFORM = windows
endif

# Compiler (pure C only - no C++)
CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Iinclude -Isrc -DRGFW_IMPLEMENTATION

# Platform-specific libraries
ifeq ($(PLATFORM),linux)
    LDFLAGS = -lX11 -lXrandr -lm
else ifeq ($(PLATFORM),macos)
    LDFLAGS = -framework Cocoa -framework CoreVideo -framework IOKit -lm
else ifeq ($(PLATFORM),windows)
    LDFLAGS = -lgdi32 -luser32 -lm
endif

# Source files (all C - no C++ files)
SOURCES = $(wildcard src/*.c)
OBJECTS = $(SOURCES:.c=.o)

# Target
TARGET = dflat_example

# Default target
all: $(TARGET)

# Link target
$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -o $(TARGET) $(LDFLAGS)

# Compile C files
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Clean build artifacts
clean:
	rm -f $(OBJECTS) $(TARGET)

# Rebuild everything
rebuild: clean all

# Display build info
info:
	@echo "Platform: $(PLATFORM)"
	@echo "Compiler: $(CC)"
	@echo "CFLAGS: $(CFLAGS)"
	@echo "LDFLAGS: $(LDFLAGS)"
	@echo "Sources: $(SOURCES)"
	@echo "Objects: $(OBJECTS)"

.PHONY: all clean rebuild info
```

**4.2 Makefile Features**

- Pure C compilation only (no C++)
- Automatic platform detection (Linux/macOS/Windows)
- Automatic source file discovery
- Clean target for removing build artifacts
- Rebuild target for full rebuild
- Info target for debugging build configuration
- Standard targets: `make`, `make clean`, `make rebuild`, `make info`

**4.3 Building the Project**

```bash
# Build the project
make

# Clean build artifacts
make clean

# Full rebuild
make rebuild

# Show build configuration
make info
```

**4.4 Windows Compatibility**

For Windows users who don't have Make:
- Use MinGW/MSYS2 which includes make
- Or use the Windows Subsystem for Linux (WSL)
- The Makefile works identically on all platforms with make installed

**4.5 Create Example Program**

Create `examples/simple.c` to test basic functionality:

```c
#include "dflat.h"
#include "vga_emu.h"

int main(void) {
    // Initialize VGA emulation
    if (!vga_emu_init("D-Flat Test")) {
        return 1;
    }
    
    // Initialize D-Flat
    init_messages();
    
    // Create a simple window
    WINDOW wnd = CreateWindow(APPLICATION, "D-Flat Test", 
                              0, 0, -1, -1, NULL, NULL, 
                              ApplicationProc, 0);
    
    // Main event loop
    while (!vga_emu_should_close()) {
        vga_emu_process_events();
        dispatch_message();
    }
    
    // Cleanup
    vga_emu_shutdown();
    return 0;
}
```

### Phase 5: Testing and Refinement

**5.1 Test Basic Rendering**
- Text display
- Colors
- Window borders
- Cursor positioning

**5.2 Test Input**
- Keyboard input (regular keys, function keys, arrows)
- Mouse input (clicks, movement)
- Modifier keys (ALT, CTRL, SHIFT)

**5.3 Test Window System**
- Window creation
- Window movement
- Window focus
- Z-order
- Dialog boxes

**5.4 Test Controls**
- Buttons
- Checkboxes
- Radio buttons
- Text boxes
- List boxes
- Menus

**5.5 Performance Optimization**
- Optimize rendering (only redraw changed areas)
- Implement dirty rectangle tracking
- Optimize event processing

## Detailed Implementation Notes

### Video Memory Mapping

D-Flat uses:
```c
#define vad(x,y) ((y)*(SCREENWIDTH*2)+(x)*2)
poke(video_address, vad(x,y), ch);
```

Replace with:
```c
#define vad(x,y) ((y)*vga_emu_get_width()*2+(x)*2)
vga_emu_write_char(ch & 0xFF, x, y, ch >> 8);
```

### Scrolling

D-Flat uses BIOS int 0x10 for scrolling. Replace with:
```c
void scroll_window(WINDOW wnd, RECT rc, int d) {
    // Implement buffer-based scrolling
    // Copy buffer rows up or down
    // Fill new area with background color
}
```

### Color Mapping

D-Flat and NTUI use the same VGA color palette (0-15), so no mapping needed.

### Font

NTUI uses VGA 8x16 font. D-Flat expects 8x8/8x14/8x16 depending on mode. We'll use 8x16 consistently.

### Screen Dimensions

D-Flat detects dimensions from BIOS. We'll use fixed 80x25 initially, with potential for resize support later.

## Potential Challenges and Solutions

### Challenge 1: Interrupt-Based Timing
**Problem:** D-Flat uses timer interrupts for double-click detection, delays, etc.
**Solution:** Use `clock()` or platform-specific timers, maintain timer variables in main loop.

### Challenge 2: Direct Memory Access
**Problem:** D-Flat uses direct video memory access for performance.
**Solution:** VGA emulation buffer is in RAM, similar performance characteristics.

### Challenge 3: DOS Mouse Driver
**Problem:** D-Flat expects DOS mouse driver with specific behavior.
**Solution:** RGFW provides mouse events, map to D-Flat's expectations.

### Challenge 4: Keyboard Mapping
**Problem:** D-Flat uses BIOS key codes (scancodes).
**Solution:** Map RGFW key codes to D-Flat key codes via lookup table.

### Challenge 5: Sound
**Problem:** D-Flat uses hardware ports for beep.
**Solution:** Use platform-specific sound APIs or remove beep functionality.

### Challenge 6: Near/Far Pointers
**Problem:** D-Flat uses segmented memory model.
**Solution:** Remove all far/near keywords, use flat memory model.

## Migration Path

### Stage 1: Minimal Working Example
- Basic VGA emulation
- Simple text display
- Keyboard input
- No window system

### Stage 2: Window System
- Window creation and display
- Basic window management
- Focus handling

### Stage 3: Full D-Flat
- All window classes
- All controls
- Menus
- Dialogs

### Stage 4: Advanced Features
- Resize support
- Multiple screen modes (43/50 lines)
- Performance optimizations
- Sound support

## File Structure

```
D-Flat/
├── include/
│   ├── RGFW.h              # Copied from NTUI (C-compatible)
│   └── vga_emu.h           # Pure C VGA emulation header
├── src/
│   ├── vga_emu.c           # Pure C VGA emulation implementation
│   ├── video.c             # Modified for VGA emulation
│   ├── console.c           # Modified for VGA emulation
│   ├── mouse.c             # Modified for VGA emulation
│   ├── system.h            # Modified (remove DOS dependencies)
│   ├── dflat.h             # Modified (remove DOS includes)
│   ├── window.c            # Largely unchanged
│   ├── message.c           # Modified event loop
│   └── ... (other files largely unchanged)
├── examples/
│   └── simple.c            # Simple test program
├── Makefile                # Pure C build system
└── PORTING_PLAN.md         # This document
```

## VGA Emulation C Struct Design

Adapting NTUI's C++ class to C struct:

```c
/* vga_emu.h - VGA renderer state */
#include <stdbool.h>  // For bool type in C11

typedef struct {
    uint8_t character;
    uint8_t attribute;
} VGA_Cell;

typedef struct {
    uint16_t width;
    uint16_t height;
    uint8_t cursor_row;
    uint8_t cursor_col;
    bool cursor_visible;
    bool cursor_blink;
    bool blink_enabled;
    uint8_t current_attr;
    VGA_Cell* buffer;
} VGA_TextMode;

typedef struct {
    void* window;           // RGFW_window*
    void* surface;         // RGFW_surface*
    uint8_t* pixel_buffer; // RGB pixel buffer
    uint16_t screen_width;
    uint16_t screen_height;
    int blink_counter;
    int blink_state;
    bool should_close;
    VGA_TextMode vga_state;
    uint16_t last_key;
    uint16_t mouse_buttons;
    uint16_t mouse_row;
    uint16_t mouse_col;
    void (*resize_callback)(uint16_t, uint16_t);
} VGA_Renderer;

/* Global renderer instance (simpler for D-Flat integration) */
extern VGA_Renderer* g_vga_renderer;

/* API functions (using global instance for simplicity) */
bool vga_init(const char* title);
void vga_shutdown(void);
void vga_clear_screen(void);
void vga_write_char(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr);
void vga_write_string(const char* str, uint16_t row, uint16_t col, uint8_t attr);
void vga_process_events(void);
bool vga_should_close(void);
uint16_t vga_get_key(void);
uint16_t vga_get_mouse_buttons(void);
void vga_get_mouse_position(uint16_t* row, uint16_t* col);
uint16_t vga_get_width(void);
uint16_t vga_get_height(void);

/* Alternative: API functions with explicit renderer parameter */
/* bool vga_init_renderer(VGA_Renderer* renderer, const char* title); */
/* void vga_shutdown_renderer(VGA_Renderer* renderer); */
/* ... etc */
```

## C Adaptation Details from NTUI vga.cpp

### Font Data
Copy the `vga8x16` array from NTUI's vga.cpp (lines 14-356) - this is pure C data, no changes needed.

### Color Palette
Copy the `vga_palette` array from NTUI's vga.cpp (lines 359-376) - this is pure C data, no changes needed.

### Init Function
```c
// C++: bool TextModeRenderer::init()
// C:
bool vga_init(const char* title) {
    // Create global renderer instance
    g_vga_renderer = malloc(sizeof(VGA_Renderer));
    if (!g_vga_renderer) return false;

    // Initialize RGFW
    if (RGFW_init() < 0) {
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    // Initialize VGA state
    g_vga_renderer->vga_state.width = 80;
    g_vga_renderer->vga_state.height = 25;
    g_vga_renderer->vga_state.cursor_row = 0;
    g_vga_renderer->vga_state.cursor_col = 0;
    g_vga_renderer->vga_state.cursor_visible = true;
    g_vga_renderer->vga_state.cursor_blink = true;
    g_vga_renderer->vga_state.blink_enabled = true;
    g_vga_renderer->vga_state.current_attr = VGA_ATTR(7, 0);

    // Allocate text buffer
    g_vga_renderer->vga_state.buffer = malloc(
        g_vga_renderer->vga_state.width * g_vga_renderer->vga_state.height * sizeof(VGA_Cell)
    );
    if (!g_vga_renderer->vga_state.buffer) {
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    // Clear buffer
    memset(g_vga_renderer->vga_state.buffer, 0,
           g_vga_renderer->vga_state.width * g_vga_renderer->vga_state.height * sizeof(VGA_Cell));

    // Create RGFW window
    g_vga_renderer->window = RGFW_createWindow(title, 100, 100,
                                              g_vga_renderer->screen_width,
                                              g_vga_renderer->screen_height,
                                              RGFW_windowCenter);
    if (!g_vga_renderer->window) {
        free(g_vga_renderer->vga_state.buffer);
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    // Allocate pixel buffer
    g_vga_renderer->pixel_buffer = malloc(
        g_vga_renderer->screen_width * g_vga_renderer->screen_height * 3
    );
    if (!g_vga_renderer->pixel_buffer) {
        free(g_vga_renderer->vga_state.buffer);
        RGFW_window_close(g_vga_renderer->window);
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    // Create software surface
    g_vga_renderer->surface = RGFW_window_createSurface(g_vga_renderer->window,
                                                       g_vga_renderer->pixel_buffer,
                                                       g_vga_renderer->screen_width,
                                                       g_vga_renderer->screen_height,
                                                       RGFW_formatRGB8);
    if (!g_vga_renderer->surface) {
        free(g_vga_renderer->pixel_buffer);
        free(g_vga_renderer->vga_state.buffer);
        RGFW_window_close(g_vga_renderer->window);
        free(g_vga_renderer);
        g_vga_renderer = NULL;
        return false;
    }

    // Enable events
    RGFW_window_setEnabledEvents(g_vga_renderer->window,
                                 RGFW_keyEventsFlag |
                                 RGFW_mouseEventsFlag |
                                 RGFW_windowResizedFlag);

    return true;
}
```

### Destructor → Shutdown Function
```c
// C++: TextModeRenderer::~TextModeRenderer()
// C:
void vga_shutdown(void) {
    if (!g_vga_renderer) return;

    if (g_vga_renderer->surface) {
        RGFW_surface_free(g_vga_renderer->surface);
        g_vga_renderer->surface = NULL;
    }

    if (g_vga_renderer->pixel_buffer) {
        free(g_vga_renderer->pixel_buffer);
        g_vga_renderer->pixel_buffer = NULL;
    }

    if (g_vga_renderer->window) {
        RGFW_window_close(g_vga_renderer->window);
        g_vga_renderer->window = NULL;
    }

    if (g_vga_renderer->vga_state.buffer) {
        free(g_vga_renderer->vga_state.buffer);
        g_vga_renderer->vga_state.buffer = NULL;
    }

    free(g_vga_renderer);
    g_vga_renderer = NULL;
}
```

### Member Functions → Global Functions (using global instance)
```c
// C++: void TextModeRenderer::writeChar(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr)
// C:
void vga_write_char(uint8_t ch, uint16_t row, uint16_t col, uint8_t attr) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer) return;
    if (row >= g_vga_renderer->vga_state.height || col >= g_vga_renderer->vga_state.width) return;

    g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col].character = ch;
    g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col].attribute = attr;
}
```

### std::function → Function Pointer
```c
// C++: void setResizeCallback(ResizeCallback callback);
// C:
void vga_set_resize_callback(void (*callback)(uint16_t, uint16_t)) {
    if (g_vga_renderer) {
        g_vga_renderer->resize_callback = callback;
    }
}
```

### String Handling
```c
// C++: void writeString(std::string_view str, ...)
// C:
void vga_write_string(const char* str, uint16_t row, uint16_t col, uint8_t attr) {
    if (!g_vga_renderer || !g_vga_renderer->vga_state.buffer || !str) return;

    uint16_t len = strlen(str);
    for (uint16_t i = 0; i < len && col + i < g_vga_renderer->vga_state.width; i++) {
        g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col + i].character = (uint8_t)str[i];
        g_vga_renderer->vga_state.buffer[row * g_vga_renderer->vga_state.width + col + i].attribute = attr;
    }
}
```

### std::pair → Separate Parameters
```c
// C++: std::pair<uint16_t, uint16_t> getMousePosition() const;
// C:
void vga_get_mouse_position(uint16_t* row, uint16_t* col) {
    if (g_vga_renderer) {
        if (row) *row = g_vga_renderer->mouse_row;
        if (col) *col = g_vga_renderer->mouse_col;
    }
}
```

### Rendering Loop
The rendering logic (converting VGA buffer to pixels) needs to be adapted from C++ to C but the algorithm remains the same - iterate through VGA buffer, look up font glyphs, render to pixel buffer.

## Success Criteria

1. D-Flat compiles on Linux, macOS, and Windows (pure C only)
2. Basic window system works (create, display, move windows)
3. Keyboard input works (regular keys, function keys, arrows)
4. Mouse input works (clicks, movement)
5. All window classes work
6. All controls work
7. Performance is acceptable (responsive UI)
8. Memory usage is reasonable

## Timeline Estimate

- Phase 1 (Foundation): 2-3 days
- Phase 2 (Replace DOS Code): 5-7 days
- Phase 3 (Event Loop): 2-3 days
- Phase 4 (Build System): 1-2 days
- Phase 5 (Testing): 3-5 days

**Total: 13-20 days**

## References

- D-Flat source code
- NTUI source code (especially vga.cpp, vga.hpp)
- RGFW documentation
- VGA text mode specifications
- DOS BIOS interrupt documentation
