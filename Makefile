# D-Flat Makefile - Pure C, Makefile Only
# Cross-platform build for Linux, macOS, Windows
#
# Targets:
#   make          - build the static library, memopad example, and tools
#   make lib      - build only lib/libdflat.a (static library)
#   make memopad  - build the memopad example application
#   make huffc    - build the help-file compressor tool
#   make fixhelp  - build the help-file index tool
#   make tests    - build the test programs
#   make clean    - remove build artifacts
#   make info     - show build information

# Detect platform
ifeq ($(OS),Windows_NT)
    PLATFORM = windows
else
    UNAME_S := $(shell uname -s)
    ifeq ($(UNAME_S),Linux)
        PLATFORM = linux
    else ifeq ($(UNAME_S),Darwin)
        PLATFORM = macos
    else
        PLATFORM = windows
    endif
endif

# Compiler (pure C only - no C++)
CC = gcc
AR = ar
CFLAGS = -std=c11 -Wall -Wextra -Iinclude

# Library-only flags: RGFW implementation is compiled into vga_emu.o
LIB_CFLAGS = $(CFLAGS) -DRGFW_IMPLEMENTATION
ifeq ($(PLATFORM),linux)
    LIB_CFLAGS += -no-pie
endif

# Platform-specific libraries
ifeq ($(PLATFORM),linux)
    LDFLAGS = -lX11 -lXrandr -lm
else ifeq ($(PLATFORM),macos)
    LDFLAGS = -framework Cocoa -framework CoreVideo -framework IOKit -lm
else ifeq ($(PLATFORM),windows)
    LDFLAGS = -lgdi32 -luser32 -lm
endif

# GUI-subsystem flag for windowed applications on Windows: builds a
# GUI app that does not allocate a console. Command-line tools
# (huffc, fixhelp, tests) must NOT use this.
GUI_LDFLAGS =
ifeq ($(PLATFORM),windows)
    GUI_LDFLAGS = -mwindows
endif

# mkdir -p is not available in cmd.exe; md creates intermediate dirs itself
MKDIR = mkdir -p
ifeq ($(PLATFORM),windows)
    MKDIR = mkdir
endif

# Build directory (per-platform so objects from different toolchains
# never mix; flattened, no subdir, because cmd.exe mkdir cannot
# create "a/b" paths)
BUILD = build-$(PLATFORM)
LIB = $(BUILD)/libdflat.a

# Library sources (all C - no C++)
LIB_SRCS = $(wildcard lib/src/*.c)
LIB_OBJS = $(patsubst lib/src/%.c,$(BUILD)/%.o,$(LIB_SRCS))

# Example application
MEMOPAD_SRC = examples/memopad/memopad.c
MEMOPAD = $(BUILD)/memopad

# Tools
HUFFC_SRC = tools/huffc.c
HUFFC = $(BUILD)/huffc
FIXHELP_SRC = tools/fixhelp.c
FIXHELP = $(BUILD)/fixhelp

# Tests
TEST_SRCS = $(wildcard tests/*.c)
TESTS = $(patsubst tests/%.c,$(BUILD)/%,$(TEST_SRCS))

# Default target: library + example + tools
all: $(LIB) $(MEMOPAD) $(HUFFC) $(FIXHELP)

# ---- Static library ----

# $(BUILD) is an order-only prerequisite: it is a real directory, so
# make only runs the recipe when it does not exist yet.
$(BUILD):
	@$(MKDIR) $(BUILD)

$(LIB): $(LIB_OBJS) Makefile | $(BUILD)
	$(AR) rcs $@ $(LIB_OBJS)

$(BUILD)/%.o: lib/src/%.c Makefile | $(BUILD)
	$(CC) $(LIB_CFLAGS) -c $< -o $@

lib: $(LIB)

# ---- Example application ----

$(MEMOPAD): $(MEMOPAD_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS) $(GUI_LDFLAGS)

memopad: $(MEMOPAD)

# ---- Tools ----

$(HUFFC): $(HUFFC_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

$(FIXHELP): $(FIXHELP_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

huffc: $(HUFFC)
fixhelp: $(FIXHELP)
tools: $(HUFFC) $(FIXHELP)

# ---- Tests ----

tests: $(TESTS)

$(BUILD)/%: tests/%.c $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

# ---- Housekeeping ----

clean:
	rm -rf build build-$(PLATFORM)

rebuild: clean all

# Display build info
info:
	@echo "Platform: $(PLATFORM)"
	@echo "Compiler: $(CC)"
	@echo "CFLAGS: $(CFLAGS)"
	@echo "LIB_CFLAGS: $(LIB_CFLAGS)"
	@echo "AR: $(AR)"
	@echo "LDFLAGS: $(LDFLAGS)"
	@echo "Library: $(LIB)"
	@echo "Library sources: $(LIB_SRCS)"

.PHONY: all lib memopad huffc fixhelp tools tests clean rebuild info
