# D-Flat Port - Remaining Issues and Observations

This document tracks outstanding issues for the D-Flat TUI→native port
(RGFW + VGA text-mode emulation). Entries are removed or marked done as
they are resolved.

## Resolved (kept for history)

- **Help system** — `memopad.hlp` is now built by the Makefile
  (`huffc` + `fixhelp`) and placed next to the executable;
  `LoadHelpFile("memopad")` is enabled and verified (Help menu →
  "Keys help" opens the dialog; F1 works contextually).
- **`scdos.c.disabled` / `scdos.h`** — deleted; every function had a
  modern replacement (`keyhit`/`vga_get_key`, `posix_fnsplit`/`fnmerge`,
  console.c stubs, dirent-based enumeration).
- **FixTabMenu segfault** — root cause was a write into a string
  literal (`"~Tabs ( )"` lives in `.rodata` on Windows). The title is
  now a writable `static char TabsTitle[]` in `lib/src/menus.c`, and
  the startup call in memopad is re-enabled.
- **Window menu / multi-window crash** — `PrepWindowMenu` copied window
  names into `Menus[]`, an array of *pointers to string literals*
  (read-only). Now `static char Menus[9][26]` writable buffers.
  `INCLUDE_MULTI_WINDOWS` is enabled; the `PrepWindowMenu` stub in
  `stubs.c` was removed (the real implementation in `applicat.c` is
  used). Verified: two document windows + Window menu works.
- **`strncpy` truncation warning** (`window.c`) — replaced with
  `memcpy` (fixed-length field, no NUL needed).
- **Console-subsystem binaries** — memopad links with `-mwindows`
  (GUI subsystem); `huffc`, `fixhelp`, and tests stay console apps.
- **`PARAM` pointer truncation** — `PARAM` is `intptr_t`; event queue
  params and `mx/my` widened. This was the original "black window /
  dies on click" crash.
- **Keyboard/mouse input** — RGFW button enum → D-Flat bitmask, full
  keycode map, real modifier state via `getshift()`.
- **Dynamic resize (Phase 2)** — `vga_set_size()` + `SCREEN_RESIZED`
  message; grid follows window size (cols=w/8, rows=h/16, ≥80×25),
  app window refills screen, memopad rescales document windows.
  Fixed buffers audited to `MAXTEXTLINE`.
- **Editbox `textlen` bug** — `ClearTextMsg` left `textlen=0`, causing
  AV on first keystroke (`text[-1]`). Fixed in `editbox.c`.
- **`BuildFileName` stack smash** — `argv[0]` copied into `char[64]`;
  long paths (>64 chars, e.g. via the `C:\Users\samue\Source` symlink)
  crashed at startup. Buffers now `MAXPATH+1`, copy is bounded.
- **Dropped keystrokes** — single `last_key` slot in `vga_emu` lost
  keys arriving between polls; replaced with a 64-entry ring buffer.
- **About box / `TextProc` crash** — `TextProc` rewrote `\n`→`\0` in
  `ct->itext` in place, but dialog text is often a string literal
  (`msgbox.c` passes `msg` directly). It now works on a `DFmalloc`'d
  copy per line. Also fixed a pre-existing NULL `ct` deref on entry.
- **`ListProc` (combobox) crash** — `combobox.c` dereferenced
  `wnd->ct->command` on *every* message, but `ct` is only allocated by
  `CREATE_WINDOW` and freed by `CLOSE_WINDOW` — the `CREATE_WINDOW`
  itself crashed (`ControlWindow` got a garbage `command`). Opening
  File → Printer Setup reliably killed memopad. The `pwnd`/`db`/`cwnd`
  lookup is now lazy (only in `LB_SELECTION`/`KEYBOARD`/`LB_CHOOSE`)
  and other messages early-out to `DefaultWndProc` when `ct == NULL`.
- **Button-click freeze (`waitformouse`)** — `waitformouse()` was a
  macro `while(mousebuttons());` that spun on the event-derived button
  state without pumping RGFW events, so the button-release event was
  never seen → any click on a D-Flat BUTTON (e.g. About's OK) froze
  the app. Now a real function in `mouse.c` that pumps events via
  `vga_pump_events()` and polls `vga_any_mouse_button_down()`
  (RGFW's synchronous `RGFW_isMouseDown` state).
- **Stale-object trap** — the Makefile had no header dependencies, so
  `message.o` kept the old `waitformouse` macro inlined long after
  `system.h` changed (this masked the fix above). `CFLAGS` now has
  `-MMD -MP` and the generated `.d` files are included.
- **Button push animation** — `vga_pump_events()` (used by
  `waitformouse`) now calls `vga_render_display()` each iteration, so
  the pushed-state redraw in `LeftButtonMsg` actually reaches the
  screen while a button is held. Verified: pixel diff confined to the
  button rect while mouse held.
- **File → Exit crash** — `YesNoBox` passes `ttl = NULL`, and
  `GenericMessage` did `strlen(ttl)` unconditionally → AV on the exit
  confirmation. Now guarded (`ttl ? strlen(ttl)+2 : 2`); NULL titles
  were already safe downstream (`CreateWindow`/`DisplayTitle` check).
  Verified: 'y' key and real mouse click on Yes both exit cleanly.
- **Utilities menu (Calendar / Bar chart) invisible** — root cause was
  `#define PICTUREBOX 18` in `dflat.h`, which shadowed the real enum
  value (7). `CreateWindow(PICTUREBOX,...)` therefore created the
  windows with `Class=18` = HELPBOX: messages chained through
  HelpBoxProc/DialogProc instead of PictureProc/TextBoxProc, so the
  BORDER/PAINT handling that draws the frame, title, and controls
  never ran correctly. Fix: removed the bogus `#define` and enabled
  `INCLUDE_PICTUREBOX` unconditionally (it had only been defined under
  `BUILD_FULL_DFLAT`, which is why the wrong literal was added as a
  workaround). `Calendar()`/`BarChart()` also send explicit
  `SHOW_WINDOW` + `SETFOCUS` + `PAINT` after creation. Verified via
  pixel analysis: calendar frame, title, min/max/restore controls, and
  full date grid render; bar chart window border paints. Note: menu
  hitboxes use `x1-4*i` which correctly compensates for the invisible
  CHANGECOLOR/RESETCOLOR bytes each title emits — display position and
  click target do align.

## Currently enabled features

All `INCLUDE_*` flags are enabled unconditionally in `include/dflat.h`:
`MULTI_WINDOWS`, `LOGGING`, `WINDOWOPTIONS`, `PICTUREBOX`,
`MINIMIZE`, `MAXIMIZE`, `RESTORE`, `EXTENDEDSELECTIONS`.
(`INCLUDE_SHELLDOS` remains disabled — DOS-specific, not applicable.)
`BUILD_FULL_DFLAT` is now redundant since the flags are unconditional.

## Open issues

### 1. Minimize/Maximize/Restore — needs manual verification
System menu renders with the new items, and everything compiles, but
synthetic key injection couldn't fully exercise the commands
(arrow keys report scancode 0 under `SendKeys`; see below). The code
paths are the original D-Flat logic — please verify interactively:
system menu (Alt+- or control-box click) → Minimize / Maximize /
Restore on the app window and document windows.

### 2. Arrow keys under synthetic input report `key.value = 0`
RGFW's Win32 backend derives the key from the scancode in `WM_KEYDOWN`'s
`lParam`. `SendKeys`/`keybd_event` injects keys with a zero scancode
field, so arrows/Home/End/etc. arrive as `RGFW_keyNULL` and are
dropped. **Real keyboards are unaffected** (proper scancodes), but it
limits UI automation — use mnemonics (`Alt+H`, `k`) or the mouse in
tests.

### 3. Vestigial `setvect`/`getvect` calls
`message.c` still calls them for `TIMER`/`KEYBOARDVECT`/`CRIT`; they
are no-ops in `console.c`. Harmless, but the DOS ISR-emulation
pretense could be removed for clarity.

### 4. Automated tests are minimal
`tests/` has `minimal_test.c` and `test_vga.c`. No coverage for the
message loop, window tree, or menu system — regression risk remains.

### 5. Phase 3 resize polish (not yet done)
- HiDPI: pixel vs logical size handling in RGFW surface sizing.
- Persist window size across runs (e.g. in `memopad.cfg`).
- `Set25/43/50` are stubs — obsolete under dynamic sizing; the Display
  dialog's screen-lines option does nothing.
- Non-memopad windows clamp into view on `SCREEN_RESIZED` but do not
  reflow; apps handle `SCREEN_RESIZED` in their wndproc (see memopad's
  proportional rescale as the template).
- Grid caps at 2048 cols × 512 rows.

### 6. Linux build warning
`memopad.c` `snprintf` path-join could truncate on very long paths —
mitigated by enlarging `full_path`; a `-Wformat-truncation` warning
may still appear on some GCC versions.

## Platform status

- **Windows**: extensively tested (build, run, resize, menus, help,
  multi-window, input).
- **Linux**: builds clean; less interactive testing done.
- **macOS**: not tested.
