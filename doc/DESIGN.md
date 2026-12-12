# D-Flat Design Principles

## Capacity management

The only meaningful limits in D-Flat are those imposed by the operating
system, hardware, external APIs, or file formats — never arbitrary
constants introduced by the implementation.

- **Buffers, containers, and queues grow on demand.** Fixed-size arrays
  are used only where the bound is semantic or external (e.g. the 6×7
  calendar grid, the 16-color/CP437/8×16-cell VGA text-cell format,
  `PATH_MAX`-class path buffers).
- **Growth is geometric** (typically ×2) for text storage and pointer
  tables, to avoid O(n²) copying on large documents.
- **Queues never silently drop items.** The message queue, event queue,
  and key queue grow when full; failure to grow is an allocation error.
- **Allocation goes through `DFmalloc`/`DFcalloc`/`DFrealloc`**
  (`lib/src/dfalloc.c`), which report out-of-memory and terminate the
  process — OOM is unrecoverable once the OS refuses memory. Do not call
  `malloc`/`calloc`/`realloc` directly in library code; low-level code
  that cannot link `dfalloc.c` (e.g. `vga_emu.c`) must NULL-check its
  raw allocations.
- **Out-of-memory is fatal.** `AllocationError()` displays the OOM
  dialog and exits. There is no recovery path — do not store a `DFrealloc`
  result without checking, because NULL means exit is imminent, and a
  stale capacity paired with a NULL buffer would corrupt later growth.
- **Capacity is retained up to a hysteresis bound, then reclaimed.**
  `DFGrowBuf` scratch buffers shrink when capacity exceeds 8× the
  requested size (floor 64KB). Per-window text (`wnd->text`,
  `TextPointers`) shrinks in `BuildTextPointers` when capacity exceeds
  4× live content (floor 64KB / 256 pointers). The ratio headroom
  prevents realloc thrash on alternating grow/shrink workloads.
- **Message/event/key queues never shrink.** Their capacity reflects a
  real historical burst and stays allocated for the process lifetime;
  the memory is proportional to peak demand and bounded by actual use.

## Clipboard

- **The native OS clipboard is the single source of truth.** There is
  no internal clipboard buffer; all copy/cut/paste goes through
  `RGFW_readClipboard*`/`RGFW_writeClipboard` in `lib/src/clipbord.c`.
- **Encoding boundary:** D-Flat text is 8-bit CP437; the OS clipboard is
  UTF-8. `clipbord.c` converts at the boundary (CP437→UTF-8 on copy,
  UTF-8→CP437 on paste, normalizing CRLF→LF; unmapped code points
  become `'?'`). All clipboard buffers are dynamically allocated — size
  is bounded only by the OS/available memory.
- **Headless builds** have no RGFW window, so clipboard operations
  safely no-op (`DFClipboardHasText` returns FALSE).
- Controls never touch the OS clipboard directly — they use
  `CopyToClipboard`/`PasteFromClipboard`/`DFClipboardHasText`, keeping
  clipboard logic centralized for future non-text formats.

## Feature availability

- **Features are unconditional.** There are no `INCLUDE_*` or other
  feature-gating compile-time switches. Every supported feature is
  available in every build.
- **Platform differences are capability selection, not feature
  exclusion.** Guards like `_WIN32`, `RGFW_WINDOWS`, and `DFLAT_HEADLESS`
  choose *how* a capability is provided; they never remove a user-facing
  feature that the platform can support.
- **The linker decides what code ships.** Objects are compiled with
  `-ffunction-sections -fdata-sections` and linked with section GC
  (`--gc-sections` / `-dead_strip`) so unused subsystems are dropped by
  the toolchain, not by preprocessor directives.

## Legitimate limits (do not "fix" these)

| Limit | Source |
|---|---|
| 16 foreground/background colors | VGA text attribute byte (4+4 bits) |
| CP437 glyph set, 256 codes | Text-cell encoding |
| 8×16 cell metrics | Default font metrics (renderer detail) |
| `PATH_MAX`/`MAXPATH` path buffers | OS filesystem APIs |
| Window class IDs, command IDs, message IDs, key codes | Compile-time API enums (ABI) |
| Screen dimensions | OS window size — already dynamic via `vga_set_size` |
| `dys[42]` calendar grid | A month view is at most 6 weeks (semantic bound) |
| `clr[CLASSCOUNT][4][2]` color table | `CLASSCOUNT` is the class registry size |
