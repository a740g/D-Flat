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
- **Allocation goes through `df_malloc`/`df_calloc`/`df_realloc`**
  (`src/dfalloc.c`), which report out-of-memory and terminate the
  process — OOM is unrecoverable once the OS refuses memory. Do not call
  `malloc`/`calloc`/`realloc` directly in library code; low-level code
  that cannot link `dfalloc.c` must NULL-check its
  raw allocations.
- **Out-of-memory is fatal.** `AllocationError()` displays the OOM
  dialog and exits. There is no recovery path — do not store a `df_realloc`
  result without checking, because NULL means exit is imminent, and a
  stale capacity paired with a NULL buffer would corrupt later growth.
- **Capacity is retained up to a hysteresis bound, then reclaimed.**
  `df_grow_buf` scratch buffers shrink when capacity exceeds 8× the
  requested size (floor 64KB). Per-window text (`wnd->text`,
  `TextPointers`) shrinks in `df_textbox_build_pointers` when capacity exceeds
  4× live content (floor 64KB / 256 pointers). The ratio headroom
  prevents realloc thrash on alternating grow/shrink workloads.
- **Message/event/key queues never shrink.** Their capacity reflects a
  real historical burst and stays allocated for the process lifetime;
  the memory is proportional to peak demand and bounded by actual use.

## Clipboard

- **The native OS clipboard is the single source of truth.** There is
  no internal clipboard buffer; all copy/cut/paste goes through
  `df_read_clipboard*`/`df_write_clipboard` in `src/clipbord.c`.
- **Encoding boundary:** D-Flat text is 8-bit CP437; the OS clipboard is
  UTF-8. `clipbord.c` converts at the boundary (CP437→UTF-8 on copy,
  UTF-8→CP437 on paste, normalizing CRLF→LF; unmapped code points
  become `'?'`). All clipboard buffers are dynamically allocated — size
  is bounded only by the OS/available memory.
- **Headless builds** have no platform window, so clipboard operations
  safely no-op (`df_clipboard_has_text` returns false).
- Controls never touch the OS clipboard directly — they use
  `df_clipboard_copy`/`df_clipboard_paste`/`df_clipboard_has_text`, keeping
  clipboard logic centralized for future non-text formats.

## Feature availability

- **Features are unconditional.** There are no `INCLUDE_*` or other
  feature-gating compile-time switches. Every supported feature is
  available in every build.
- **Platform differences are capability selection, not feature
  exclusion.** Guards like `_WIN32`, `DF_WINDOWS`, and `DFLAT_HEADLESS`
  choose *how* a capability is provided; they never remove a user-facing
  feature that the platform can support.
- **The linker decides what code ships.** Objects are compiled with
  `-ffunction-sections -fdata-sections` and linked with section GC
  (`--gc-sections` / `-dead_strip`) so unused subsystems are dropped by
  the toolchain, not by preprocessor directives.

## Rendering

- **The VGA cell grid is the scene graph; the GPU is only the
  rasterizer.** Every control renders by writing `{character,
  attribute}` cells through `df_screen_write_char`/`df_screen_write_string` into
  `g_df_screen->df_screen_state.buffer`. Windowing, clipping, overlap, damage, and all
  UI semantics stay in software — the renderer never sees windows,
  controls, or draw calls.
- **Frames render on demand, and the loop sleeps when idle.** Every
  cell/palette/cursor/metrics mutation sets `frame_dirty`; the
  cursor-blink phase flip sets it too. `df_screen_render_display` skips the
  rasterize+upload entirely when nothing changed. When both message
  queues drain, `dispatch_message` blocks in `df_screen_idle_wait`
  (`df_poll_events`) for up to the nearest software deadline —
  tick timers, `MenuHoverUntil`, capped at 500 ms for the cursor
  blink — so an idle app costs ~0% CPU instead of spinning. The wait
  is skipped while `frame_dirty` is set, so a repaint produced by
  message dispatch is never held back by the sleep.
- **Primary backend: OpenGL 3.3 core** (the `gl_render_*` section of `src/platform.c`). Each
  frame the cell grid is packed into an RGBA texture (r=char, g=attr)
  and drawn with a single fullscreen triangle. A fragment shader maps
  framebuffer pixels back to cells, decodes the attribute nibbles
  (fg=`attr&15`, bg=`(attr>>4)&15` — bit 7 is background intensity,
  VGA "blink disabled" semantics; there is no text blink mode),
  looks up the 16-entry CGA palette,
  and samples a 128×256 `GL_NEAREST` atlas built once from the embedded
  8×16 font. Cursor, letterbox, and integer cell scaling are uniforms —
  one draw call per frame regardless of window/control count.
- **OpenGL is the only rendering path.** There is no application-level
  software rasterizer: if `df_load_gl()` or `gl_render_init` fails
  (GL library, context creation, proc loading, shader compile),
  `df_screen_init` fails outright. When no GPU is present the OS/driver
  provides a software GL implementation transparently (e.g. Mesa
  llvmpipe, Windows GDI generic, macOS generic renderer) — the
  application never detects or selects it.
  Headless builds (`DFLAT_HEADLESS`) have no window and no rendering.
- **GL entry points are loaded via `df_get_proc_address_open_gl`** — no
  GL headers, no loader library. The platform's GL function tables must
  be loaded before context creation via `df_load_gl()` (a no-op stub
  returning false when built without `DF_OPENGL`).
- **Grid metrics stay in window coordinates** (`screen_width/height`,
  `render_scale/ox/oy`) for mouse mapping; the GL backend recomputes
  integer scale and letterbox in *device pixels*
  (`df_window_get_size_in_pixels`) so HiDPI backing stores stay correct.
- **Integer display zoom** (`df_screen_set_zoom`/
  `df_screen_get_zoom`) folds the zoom factor into `render_scale`: the cell layout
  pitch becomes `8·z × 16·z` px, `cols = w/(8·z)`, and the OS window is
  resized to keep the same `cols × rows` grid visible — zoom scales
  pixels, never cell count. Because every consumer (mouse mapping,
  the rasterizer, cursor) already keys off `render_scale`, zoom needs no
  per-consumer changes.
- **Grid size restore** (`df_screen_set_cell_size`)
  sets `cols × rows` directly and resizes the window to `cols·8·z ×
  rows·16·z`; the resize event re-derives the grid from the size the
  window manager actually grants, so clamping below 80×25 and oversized
  requests resolve naturally. `cfg.CellsX/CellsY` persist the last
  saved grid size (Options → Save options).

## Legitimate limits (do not "fix" these)

| Limit | Source |
| --- | --- |
| 16 foreground/background colors | VGA text attribute byte (4+4 bits) |
| CP437 glyph set, 256 codes | Text-cell encoding |
| 8×16 cell metrics | Default font metrics (renderer detail) |
| `PATH_MAX`/`MAXPATH` path buffers | OS filesystem APIs |
| Window class IDs, command IDs, message IDs, key codes | Compile-time API enums (ABI); app command IDs start at `DF_FIRST_APP_COMMAND` |
| Screen dimensions | OS window size — already dynamic via `df_screen_set_size` |
| `dys[42]` calendar grid | A month view is at most 6 weeks (semantic bound) |
| `clr[CLASSCOUNT][4][2]` color table | `CLASSCOUNT` is the class registry size |
