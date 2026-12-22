# D-Flat Makefile - Makefile Only
# Cross-platform build for Linux, macOS, Windows
#
# Targets:
#   make          - build the static library, memopad example, and tools
#   make release  - optimized build (-O2 -DNDEBUG) into build/<platform>-release
#   make lib      - build only the static library (build/<platform>/libdflat.a)
#   make memopad  - build the memopad example application
#   make huffc    - build the help-file compressor tool
#   make fixhelp  - build the help-file index tool
#   make test     - build and run the test suite (headless, CI-friendly)
#   make clean    - remove build artifacts
#   make info     - show build information

# Detect platform
# The .d files are -include'd before the first real target below; without
# this, make would adopt the first .d target (applicat.o) as its default
# goal and incremental `make` would build almost nothing.
.DEFAULT_GOAL := all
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

# Compilers: the library core is C; the DFWrap C++ wrapper classes
# (include/dfwrap.h) live alongside it as src/*.cpp and are archived
# into libdflat.a with the C objects. C consumers never pull the C++
# objects out of the static archive, so they still link with $(CC);
# C++ applications using DFWrap must link with a C++ compiler (or add
# the C++ runtime library) so the wrapper objects resolve.
CC ?= gcc
CXX ?= g++
AR ?= ar
# -MMD -MP: emit header dependency files so edits to include/*.h
# trigger rebuilds of every object that includes them
# -ffunction-sections/-fdata-sections + linker section GC: unused code
# is eliminated by the toolchain, per doc/DESIGN.md (no feature ifdefs).
CFLAGS = -std=gnu17 -Wall -Wextra -Werror=implicit-function-declaration -Iinclude -MMD -MP -ffunction-sections -fdata-sections
# -Wno-write-strings: the C API is char*-based throughout; C++ callers
# pass string literals through it constantly.
# gnu++17 mirrors the C side's gnu17: ISO C++17 plus GNU extensions,
# which the C resource macros (ENDDB/ENDMENU/...) rely on when included
# from C++ translation units.
CXXFLAGS = -std=gnu++17 -Wall -Wextra -Wno-write-strings -Iinclude -MMD -MP -ffunction-sections -fdata-sections

# Library-only flags. src/platform.c is the single TU implementing
# platform.h, so other library files include it for declarations only.
# DF_OPENGL exposes the OpenGL context/proc-address API
# (all GL entry points are dlopen'd-style, no GL headers).
LIB_CFLAGS = $(CFLAGS) -DDF_OPENGL
LIB_CXXFLAGS = $(CXXFLAGS) -DDF_OPENGL
ifeq ($(PLATFORM),linux)
    LIB_CFLAGS += -no-pie
    LIB_CXXFLAGS += -no-pie
endif

# HEADLESS=1 compiles the library with DFLAT_HEADLESS: the screen layer
# keeps the text grid but skips all windowing, so tests can exercise
# the window/message logic with no display.
ifdef HEADLESS
    LIB_CFLAGS += -DDFLAT_HEADLESS
    LIB_CXXFLAGS += -DDFLAT_HEADLESS
endif

# Platform-specific libraries
ifeq ($(PLATFORM),linux)
    LDFLAGS = -Wl,--gc-sections -lX11 -lXrandr -lGL -lm
else ifeq ($(PLATFORM),macos)
    LDFLAGS = -Wl,-dead_strip -framework Cocoa -framework CoreVideo -framework IOKit -framework OpenGL -lm
else ifeq ($(PLATFORM),windows)
    LDFLAGS = -Wl,--gc-sections -lgdi32 -luser32 -lopengl32 -lm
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
    # cmd.exe mkdir rejects '/' separators (file targets keep '/'
    # because gcc/ar/ld accept them -- only mkdir needs backslashes)
    MKDIR_BUILD = $(subst /,\,$(BUILD))
else
    MKDIR_BUILD = $(BUILD)
endif

# Executable suffix (Windows toolchains append .exe automatically)
EXE =
ifeq ($(PLATFORM),windows)
    EXE = .exe
endif

# Build directory: every category lives under build/ as
# build/<platform>[-variant] so toolchains never mix. Objects stay
# flattened inside each category dir -- cmd.exe mkdir cannot create
# intermediate paths, so the build/ root is made first (see rule).
BUILD = build/$(PLATFORM)
BUILD_ROOT = build
LIB = $(BUILD)/libdflat.a

# Library sources: C core and C++ DFWrap wrapper are flat under src/
# (mirroring the flat include/ headers). Objects are flattened into
# $(BUILD) (cmd.exe mkdir cannot create subdirectories), so the C++
# objects get a wrap_ prefix.
LIB_SRCS = $(wildcard src/*.c)
DFWRAP_SRCS = $(wildcard src/*.cpp)
LIB_OBJS = $(patsubst src/%.c,$(BUILD)/%.o,$(LIB_SRCS)) \
	   $(patsubst src/%.cpp,$(BUILD)/wrap_%.o,$(DFWRAP_SRCS))
DEPS = $(LIB_OBJS:.o=.d)
-include $(DEPS)

# Example application
MEMOPAD_SRC = examples/memopad/memopad.c examples/memopad/barchart.c
MEMOPAD_BASE = $(BUILD)/memopad
MEMOPAD = $(MEMOPAD_BASE)$(EXE)
MEMOPAD_TXT = examples/memopad/memopad.txt
MEMOPAD_HLP = $(BUILD)/memopad.hlp

# Second example: FreeDOS-Edit-style editor, C++ on the DFWrap
# wrapper classes (include/dfwrap.h). Links with $(CXX) so libstdc++
# resolves.
EDIT_SRC = examples/edit/edit.cpp
EDIT_BASE = $(BUILD)/edit
EDIT = $(EDIT_BASE)$(EXE)
EDIT_TXT = examples/edit/edit.txt
EDIT_HLP = $(BUILD)/edit.hlp

# Tools
HUFFC_SRC = tools/huffc.c
HUFFC = $(BUILD)/huffc$(EXE)
FIXHELP_SRC = tools/fixhelp.c
FIXHELP = $(BUILD)/fixhelp$(EXE)

# Tests: every tests/*.c (except runner.c) and tests/*.cpp compiles
# to an object; tests/runner.c provides the single main() and links
# them all into one dflat_tests executable. C tests compile with
# $(CC), C++ tests (DFWrap) with $(CXX); the final link always uses
# $(CXX) so libstdc++ resolves. greatest.h provides the framework:
# each file contributes a SUITE, and -s/-t/-x flags filter at runtime.
TEST_SRCS = $(filter-out tests/runner.c,$(wildcard tests/*.c))
TEST_CPP_SRCS = $(wildcard tests/*.cpp)
TEST_OBJS = $(patsubst tests/%.c,$(BUILD)/test_%.o,$(TEST_SRCS)) \
            $(patsubst tests/%.cpp,$(BUILD)/test_%.o,$(TEST_CPP_SRCS))
TEST_EXE = $(BUILD)/dflat_tests$(EXE)

# Test objects get the same header-dependency tracking as library
# objects: without this, editing include/*.h leaves stale test_*.o
# files compiled against old struct layouts.
TEST_DEPS = $(TEST_OBJS:.o=.d) $(BUILD)/test_runner.d
-include $(TEST_DEPS)

# Default target: library + example + tools + help file
all: $(LIB) $(MEMOPAD) $(MEMOPAD_HLP) $(EDIT) $(EDIT_HLP) $(HUFFC) $(FIXHELP)

# Optimized release build: -O2 plus -DNDEBUG (disables assert(),
# including DF_ASSERT). Runs a sub-make with BUILD and CFLAGS
# overridden on the command line so all objects, the library, and
# executables land in build/<platform>-release — target-specific
# variables cannot do this because pattern rules are expanded at
# parse time, before target context is known.
release:
	$(MAKE) BUILD=build/$(PLATFORM)-release \
	    CFLAGS="$(CFLAGS) -O2 -DNDEBUG" all

# ---- Static library ----

# $(BUILD) and its build/ parent are order-only prerequisites: they
# are real directories, so make only runs the recipes when missing.
$(BUILD_ROOT):
	@$(MKDIR) $(BUILD_ROOT)

$(BUILD): | $(BUILD_ROOT)
	@$(MKDIR) $(MKDIR_BUILD)

$(LIB): $(LIB_OBJS) Makefile | $(BUILD)
	$(AR) rcs $@ $(LIB_OBJS)

$(BUILD)/%.o: src/%.c Makefile | $(BUILD)
	$(CC) $(LIB_CFLAGS) -c $< -o $@

$(BUILD)/wrap_%.o: src/%.cpp Makefile | $(BUILD)
	$(CXX) $(LIB_CXXFLAGS) -c $< -o $@

lib: $(LIB)

# ---- Example application ----

$(MEMOPAD): $(MEMOPAD_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $(MEMOPAD_SRC) $(LIB) -o $@ $(LDFLAGS) $(GUI_LDFLAGS)

# Help file: huffc compresses memopad.txt into memopad.hlp, then
# fixhelp appends the help-index structures. fixhelp resolves
# "<arg>.hlp" relative to the path given, so passing the exe-less
# target path finds the file in the build dir regardless of CWD.
$(MEMOPAD_HLP): $(MEMOPAD_TXT) $(HUFFC) $(FIXHELP) | $(BUILD)
	$(HUFFC) $< $@
	$(FIXHELP) $(MEMOPAD_BASE)

memopad: $(MEMOPAD) $(MEMOPAD_HLP)

# ---- Edit example application (C++ / DFWrap) ----

$(EDIT): $(EDIT_SRC) $(LIB) Makefile | $(BUILD)
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@ $(LDFLAGS) $(GUI_LDFLAGS)

$(EDIT_HLP): $(EDIT_TXT) $(HUFFC) $(FIXHELP) | $(BUILD)
	$(HUFFC) $< $@
	$(FIXHELP) $(EDIT_BASE)

edit: $(EDIT) $(EDIT_HLP)

# ---- Tools ----

$(HUFFC): $(HUFFC_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

$(FIXHELP): $(FIXHELP_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

huffc: $(HUFFC)
fixhelp: $(FIXHELP)
tools: $(HUFFC) $(FIXHELP)

# ---- Tests ----

# Build the dflat_tests runner into the current BUILD dir (used by
# the test target's sub-make; also usable directly for a non-headless
# runner via `make test-runner`).
test-runner: $(TEST_EXE)

# Display-free unit tests: build the library and the single
# dflat_tests runner with DFLAT_HEADLESS, then run it once. This is
# the single entry point CI calls (`make test`). Tests needing a
# real OS window were removed (they cannot run in CI).
HEADLESS_BUILD = build/$(PLATFORM)-headless

test:
	$(MAKE) HEADLESS=1 BUILD=$(HEADLESS_BUILD) test-runner
	$(HEADLESS_BUILD)/dflat_tests$(EXE)

check: test

$(BUILD)/test_%.o: tests/%.c Makefile | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/test_%.o: tests/%.cpp Makefile | $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/test_runner.o: tests/runner.c Makefile | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(TEST_EXE): $(BUILD)/test_runner.o $(TEST_OBJS) $(LIB) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(BUILD)/test_runner.o $(TEST_OBJS) $(LIB) -o $@ $(LDFLAGS)

# ---- Housekeeping ----

# Remove every build category for this platform, plus the shared
# build/asan category and any legacy build-<platform>-* dirs left
# over from before the build/ root layout.
clean:
	rm -rf build/$(PLATFORM) build/$(PLATFORM)-headless \
	    build/$(PLATFORM)-release build/asan \
	    build-$(PLATFORM) build-$(PLATFORM)-*

rebuild: clean all

# Format first-party sources in place using .clang-format.
# tests/greatest.h is vendored and intentionally excluded.
CLANG_FORMAT ?= clang-format
FORMAT_SRCS = $(wildcard include/*.h) \
    $(wildcard src/*.c src/*.cpp) \
    $(wildcard examples/*/*.c examples/*/*.cpp) \
    $(wildcard tests/*.c tests/*.cpp) \
    $(filter-out tests/greatest.h,$(wildcard tests/*.h)) \
    $(wildcard tools/*.c)

format:
	@command -v $(CLANG_FORMAT) >/dev/null 2>&1 || \
	    { echo "error: $(CLANG_FORMAT) not found on PATH"; exit 1; }
	$(CLANG_FORMAT) -i $(FORMAT_SRCS)

# Display build info
info:
	@echo "Platform: $(PLATFORM)"
	@echo "Compiler: $(CC) / $(CXX)"
	@echo "CFLAGS: $(CFLAGS)"
	@echo "LIB_CFLAGS: $(LIB_CFLAGS)"
	@echo "AR: $(AR)"
	@echo "LDFLAGS: $(LDFLAGS)"
	@echo "Library: $(LIB)"
	@echo "Library sources: $(LIB_SRCS)"

.PHONY: all release lib memopad edit huffc fixhelp tools test-runner test check clean rebuild info format
