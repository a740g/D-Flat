# D-Flat Makefile - Makefile Only
# Cross-platform build for Linux, macOS, Windows
#
# Targets:
#   make          - build the static library, memopad example, and tools
#   make release  - optimized build (-O2 -DNDEBUG) into build-<platform>-release
#   make lib      - build only lib/libdflat.a (static library)
#   make memopad  - build the memopad example application
#   make huffc    - build the help-file compressor tool
#   make fixhelp  - build the help-file index tool
#   make tests    - build the test programs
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

# Compilers: the library core is C; lib/dfwrap/*.cpp holds the DFWrap
# C++ wrapper classes (include/dfwrap.h) and is archived into
# libdflat.a alongside the C objects. C consumers never pull the C++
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

# Library-only flags. RGFW_IMPLEMENTATION is defined in vga_emu.c
# itself (the single TU that includes RGFW.h) so other library files
# can include RGFW.h for declarations without duplicating the impl.
# RGFW_OPENGL exposes RGFW's OpenGL context/proc-address API used by
# gl_render.c (all GL entry points are dlopen'd-style, no GL headers).
LIB_CFLAGS = $(CFLAGS) -DRGFW_OPENGL
LIB_CXXFLAGS = $(CXXFLAGS) -DRGFW_OPENGL
ifeq ($(PLATFORM),linux)
    LIB_CFLAGS += -no-pie
    LIB_CXXFLAGS += -no-pie
endif

# HEADLESS=1 compiles the library with DFLAT_HEADLESS: vga_emu keeps
# the text grid but skips all RGFW/windowing, so tests can exercise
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
endif

# Executable suffix (Windows toolchains append .exe automatically)
EXE =
ifeq ($(PLATFORM),windows)
    EXE = .exe
endif

# Build directory (per-platform so objects from different toolchains
# never mix; flattened, no subdir, because cmd.exe mkdir cannot
# create "a/b" paths)
BUILD = build-$(PLATFORM)
LIB = $(BUILD)/libdflat.a

# Library sources: C core in lib/src, C++ DFWrap wrapper in lib/dfwrap.
# Objects are flattened into $(BUILD) (cmd.exe mkdir cannot create
# subdirectories), so the C++ objects get a wrap_ prefix.
LIB_SRCS = $(wildcard lib/src/*.c)
DFWRAP_SRCS = $(wildcard lib/dfwrap/*.cpp)
LIB_OBJS = $(patsubst lib/src/%.c,$(BUILD)/%.o,$(LIB_SRCS)) \
	   $(patsubst lib/dfwrap/%.cpp,$(BUILD)/wrap_%.o,$(DFWRAP_SRCS))
DEPS = $(LIB_OBJS:.o=.d)
-include $(DEPS)

# Example application
MEMOPAD_SRC = examples/memopad/memopad.c examples/memopad/barchart.c
MEMOPAD_BASE = $(BUILD)/memopad
MEMOPAD = $(MEMOPAD_BASE)$(EXE)
MEMOPAD_TXT = examples/memopad/memopad.txt
MEMOPAD_HLP = $(BUILD)/memopad.hlp

# Second example: FreeDOS-Edit-style editor
EDIT_SRC = examples/edit/edit.c
EDIT_BASE = $(BUILD)/edit
EDIT = $(EDIT_BASE)$(EXE)
EDIT_TXT = examples/edit/edit.txt
EDIT_HLP = $(BUILD)/edit.hlp

# C++ version of the edit example, built on the DFWrap wrapper
# classes (include/dfwrap.h). Links with $(CXX) so libstdc++ resolves.
EDITCPP_SRC = examples/edit/edit.cpp
EDITCPP_BASE = $(BUILD)/editcpp
EDITCPP = $(EDITCPP_BASE)$(EXE)
EDITCPP_HLP = $(BUILD)/editcpp.hlp

# Tools
HUFFC_SRC = tools/huffc.c
HUFFC = $(BUILD)/huffc$(EXE)
FIXHELP_SRC = tools/fixhelp.c
FIXHELP = $(BUILD)/fixhelp$(EXE)

# Tests: C tests in tests/*.c link with $(CC); C++ tests (DFWrap)
# in tests/*.cpp link with $(CXX) so libstdc++ resolves.
TEST_SRCS = $(wildcard tests/*.c)
TESTS = $(patsubst tests/%.c,$(BUILD)/%$(EXE),$(TEST_SRCS))
DFWRAP_TEST_SRCS = $(wildcard tests/*.cpp)
DFWRAP_TESTS = $(patsubst tests/%.cpp,$(BUILD)/%$(EXE),$(DFWRAP_TEST_SRCS))

# Default target: library + example + tools + help file
all: $(LIB) $(MEMOPAD) $(MEMOPAD_HLP) $(EDIT) $(EDIT_HLP) $(EDITCPP) $(EDITCPP_HLP) $(HUFFC) $(FIXHELP)

# Optimized release build: -O2 plus -DNDEBUG (disables assert(),
# including RGFW_ASSERT). Runs a sub-make with BUILD and CFLAGS
# overridden on the command line so all objects, the library, and
# executables land in build-<platform>-release — target-specific
# variables cannot do this because pattern rules are expanded at
# parse time, before target context is known.
release:
	$(MAKE) BUILD=build-$(PLATFORM)-release \
	    CFLAGS="$(CFLAGS) -O2 -DNDEBUG" all

# ---- Static library ----

# $(BUILD) is an order-only prerequisite: it is a real directory, so
# make only runs the recipe when it does not exist yet.
$(BUILD):
	@$(MKDIR) $(BUILD)

$(LIB): $(LIB_OBJS) Makefile | $(BUILD)
	$(AR) rcs $@ $(LIB_OBJS)

$(BUILD)/%.o: lib/src/%.c Makefile | $(BUILD)
	$(CC) $(LIB_CFLAGS) -c $< -o $@

$(BUILD)/wrap_%.o: lib/dfwrap/%.cpp Makefile | $(BUILD)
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

# ---- Edit example application ----

$(EDIT): $(EDIT_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS) $(GUI_LDFLAGS)

$(EDIT_HLP): $(EDIT_TXT) $(HUFFC) $(FIXHELP) | $(BUILD)
	$(HUFFC) $< $@
	$(FIXHELP) $(EDIT_BASE)

edit: $(EDIT) $(EDIT_HLP)

# ---- Edit example application (C++ / DFWrap) ----

$(EDITCPP): $(EDITCPP_SRC) $(LIB) Makefile | $(BUILD)
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@ $(LDFLAGS) $(GUI_LDFLAGS)

# Same help text as the C edit; fixhelp resolves "<arg>.hlp" relative
# to the exe-less target path, so editcpp gets its own .hlp file.
$(EDITCPP_HLP): $(EDIT_TXT) $(HUFFC) $(FIXHELP) | $(BUILD)
	$(HUFFC) $< $@
	$(FIXHELP) $(EDITCPP_BASE)

editcpp: $(EDITCPP) $(EDITCPP_HLP)

# ---- Tools ----

$(HUFFC): $(HUFFC_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

$(FIXHELP): $(FIXHELP_SRC) $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

huffc: $(HUFFC)
fixhelp: $(FIXHELP)
tools: $(HUFFC) $(FIXHELP)

# ---- Tests ----

tests: $(TESTS) $(DFWRAP_TESTS)

# Display-free unit tests: build the library and test programs with
# DFLAT_HEADLESS, then run the tests listed in HEADLESS_TESTS. Tests
# that need a real RGFW window (keytest, test_vga) are built but not
# run here.
HEADLESS_BUILD = build-$(PLATFORM)-headless
HEADLESS_TESTS = saveself_test zoom_test editfunc_test cursorkeys_test classifyargs_test minmax_test sysmenuclose_test dfwrap_test valuebox_test

check:
	$(MAKE) HEADLESS=1 BUILD=$(HEADLESS_BUILD) tests
ifeq ($(PLATFORM),windows)
	@$(foreach t,$(HEADLESS_TESTS),$(HEADLESS_BUILD)\\$(t)$(EXE) && )echo headless tests passed
else
	@for t in $(HEADLESS_TESTS); do \
		echo "== $(HEADLESS_BUILD)/$$t$(EXE)"; \
		$(HEADLESS_BUILD)/$$t$(EXE) || exit 1; \
	done
endif

$(BUILD)/%$(EXE): tests/%.c $(LIB) Makefile | $(BUILD)
	$(CC) $(CFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

$(BUILD)/%$(EXE): tests/%.cpp $(LIB) Makefile | $(BUILD)
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@ $(LDFLAGS)

# ---- Housekeeping ----

clean:
	rm -rf build build-$(PLATFORM) build-$(PLATFORM)-release

rebuild: clean all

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

.PHONY: all release lib memopad edit editcpp huffc fixhelp tools tests clean rebuild info
