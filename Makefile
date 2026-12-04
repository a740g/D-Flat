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
CFLAGS = -std=c11 -Wall -Wextra -Iinclude -Isrc -DRGFW_IMPLEMENTATION -no-pie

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
# Exclude disabled files
SOURCES := $(filter-out src/%.c.disabled,$(SOURCES))
# Exclude test files
SOURCES := $(filter-out src/test_vga.c,$(SOURCES))
# Exclude minimal test
SOURCES := $(filter-out src/minimal_test.c,$(SOURCES))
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
