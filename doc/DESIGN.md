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
  (`lib/src/dfalloc.c`), which route out-of-memory to the existing
  `AllocError` recovery path. Do not call `malloc`/`calloc`/`realloc`
  directly in library code.
- **Long-lived structures keep their capacity** after shrinking demand
  (e.g. message queues). Short-lived structures are freed when done.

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
