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
- **Native OS chrome for the application window** — the RGFW window
  always had a native frame; D-Flat was drawing a *second* title bar
  inside the client area. The app window (identified by
  `parent==NULL && class==APPLICATION` via `OsFramedWindow()` in
  `applicat.c`) now strips `HASBORDER|HASTITLEBAR|CONTROLBOX|
  MINMAXBOX|MOVEABLE|SIZEABLE|SHADOW` at `CREATE_WINDOW`, so the
  existing geometry macros yield the target layout automatically:
  menubar at client row 0, statusbar at the last row. `MOVE` is pinned
  to (0,0), `SIZE` clamps to the text grid, `MINIMIZE`/`MAXIMIZE`/
  `RESTORE` are no-ops on the app window (the OS owns them), and
  `SelectBorder`/`SelectTitle`/`SelectLines` early-return for it.
  memopad's attribs reduced to `HASSTATUSBAR|VISIBLE`.
- **OS close routing (data-loss fix)** — `RGFW_windowClose` previously
  set `should_close` directly, bypassing memopad's save prompts. A
  `close_callback` hook on `VGA_Renderer` now routes X-button /
  Alt+F4 / taskbar-close through `RequestApplicationClose()`
  (`message.c`), which posts `CLOSE_WINDOW` to the app window — or to
  the active modal dialog first with `PendingAppClose` deferral, so a
  save-confirm dialog opened during close unwinds cleanly before the
  app close is re-issued. Verified: X click and Alt+F4 both exit
  cleanly, including with a modal dialog open.
- **First resize left the client area unpainted** —
  `ScreenResizedMsg` only refit the application window when it had
  *exactly* filled the previous screen (`WindowWidth == PrevScrW &&
  WindowHeight == PrevScrH`), but `PrevScrW/H` were only recorded
  inside that same handler — so on the first `SCREEN_RESIZED` they
  were still 0 and the check could never pass. The app window stayed
  at its creation size (e.g. 80x25) while the grid grew, leaving the
  rest of the client area black. The application window is the root
  container and now always gets `SIZE` to `SCREENWIDTH-1 ×
  SCREENHEIGHT-1` on `SCREEN_RESIZED`. Verified: maximize
  (80x25 → 320x85) and restore both repaint the full client area.
- **Alt+F4 / Alt+F1–F10 never reached D-Flat** — `map_rgfw_key` mapped
  F-keys to plain `F1..F10` before checking modifiers, and
  `map_alt_key` only covered letters/digits. Alt+F-keys now produce
  `ALT_F1..ALT_F10` codes, so `ALT_F4` (close) and `ALT_F6` (cycle
  document windows) work; menu mnemonics (`ALT_<letter>`) unchanged.
- **Resized window rendered with diagonal shear/dither** — the
  Windows `RGFW_window_blitSurface` copied the whole image with a
  single `RGFW_copyImageData` call, which writes tightly packed rows.
  DIB scanlines are padded to 4-byte boundaries, so whenever
  `width * bytes_per_pixel` was not already a multiple of 4 (e.g.
  1347 px wide → 4041 vs 4044-byte pitch) every row after the first
  drifted a few bytes — visible as a diagonal shear/checkerboard over
  the whole client area. It went unnoticed at the default 640x400
  size where packed size equals pitch. `blitSurface` now copies row
  by row at the real DIB pitch. Verified: 1363x953 window renders
  level edges and correct colors across the full width.
- **Child windows showed the app texture after app resize** —
  `SizeMsg` hides then re-shows the application window, and the app
  window's `PAINT` (`ClearWindow` with `APPLCHAR`) repaints the whole
  client area, overwriting every child window's pixels. `HideWindowMsg`
  does not cascade, so children kept their stale `wasCleared = TRUE`
  flag; on the `SHOW_WINDOW` cascade their `PAINT` took the
  `PaintUnderLappers` path, which preserves overlapping windows but
  never redraws the window's own background — leaving the app texture
  visible inside dialogs/child windows. `ShowWindowMsg` now resets
  `wasCleared` before `PAINT`, so a shown window always fully clears
  and repaints (children repaint afterwards via the same cascade).
  Verified: Help→About open, resize to 1363x953 — dialog border,
  title, ASCII art, OK button all repaint correctly.
- **Edit window painted over dialogs after app resize** — memopad's
  `SCREEN_RESIZED` handler scales document EDITBOX windows *after*
  the library's hide/show repaint cascade, so the enlarged editbox
  repainted last. `PaintMsg` only enabled `ClipString` (per-char
  `CharInView` sibling occlusion) for partial paints of unfocused
  windows (`!p2`); full repaints (`p2 == TRUE`, e.g. `SHOW_WINDOW`)
  wrote every character unconditionally, painting right over the
  dialog which sits higher in z-order. `PaintMsg` now clips for any
  window that is not `inFocus` regardless of `p2` — the focused
  window is always topmost (`ReFocus` on `SETFOCUS`), so the hot
  typing path is unchanged. Verified: doc window + About dialog +
  resize to 1363x953 — dialog border, art, and OK button remain
  fully visible.
- **Artifacts left behind when closing a dialog after app resize** —
  modal dialogs (and other `SAVESELF` windows) save the underlying
  screen pixels on show and blindly restore them on hide
  (`GetVideoBuffer`/`PutVideoBuffer` in `normal.c`). After a resize
  the saved block no longer matches what is actually on the screen
  (windows moved/rescaled, text grid changed), so the restore wrote
  stale characters back — visible as stray glyphs near the dialog's
  former title bar. The window struct now records the clip rect and
  `SCREENWIDTH`/`SCREENHEIGHT` at capture time; `HideWindowMsg` only
  takes the `PutVideoBuffer` fast path when `VideoSaveValid()`
  confirms the buffer is still current, otherwise it discards the
  buffer and falls back to `PaintOverLappers`, which repaints the
  covered area from the underlying windows. Verified live: doc +
  About dialog + resize + close — cell buffer confirmed clean and
  the no-resize path still uses `PutVideoBuffer`.
- **Artifacts left behind when dragging a dialog after app resize** —
  same `SAVESELF` staleness family, but triggered by `MOVE` instead of
  close. The geometric validity check could not detect *content*
  staleness: after the resize, memopad's `SCREEN_RESIZED` handler
  scales the doc editbox after the library repaint cascade, so the
  dialog's freshly captured `videosave` still contained pre-resize
  doc pixels. Dragging the dialog restored that stale block via
  `PutVideoBuffer`. `normal.c` now invalidates the `videosave` of any
  `SAVESELF` window whose saved area intersects a screen region
  changed by `MOVE`, `SIZE`, `SHOW_WINDOW`, or `HIDE_WINDOW`
  (`InvalidateVideoSaves` walks the window tree; the changing window
  and its ancestors are skipped). The next hide falls back to
  `PaintOverLappers` and repaints the true underlying windows.
  Verified by user: doc + About dialog + shrink + drag — no artifacts.
- **`SAVESELF` staleness from in-place repaints** — the residual gap
  in the two fixes above: a window repainting *in place* (scroll,
  typing, `PAINT`) under a visible `SAVESELF` window changed the
  pixels its buffer had saved without changing any geometry, so
  neither `VideoSaveValid` nor the move/show/hide invalidation could
  see it. `video.c` now calls `InvalidateVideoSaves` after every
  text-write path (`wputch`, `wputs`, `scroll_window`,
  `PutVideoChar`) with the written cell rect; the writing window and
  its ancestors are skipped because a window's own save holds what is
  *under* it, which its own writes cannot change, and an ancestor's
  save predates the writer's pixels. `InvalidateVideoSaves` is now
  exported via `dflat.h`.
- **`chdir()` stub shadowed libc** — `console.c` defined
  `int chdir(const char *)` returning 0 without changing directory;
  because `dflat.h` includes `<unistd.h>`, every library `chdir()`
  call bound to the stub, so file-dialog directory navigation
  (`direct.c` `CreatePath`, `fileopen.c` `ID_DIRECTORY` selection)
  silently did nothing. The stub is removed; callers now use real
  libc `chdir(2)`.
- **File-dialog lists always empty** — `BuildList` passed the raw
  file spec (e.g. `"*.*"`, `"*.txt"`) to `opendir`, which always
  fails. `direct.c` now splits the spec into a directory part
  (`split_spec`) and a name pattern, matches entries with a
  DOS-style wildcard matcher (`specmatch`: `*`, `?`, case-insensitive,
  trailing `.*` matches bare names), and `BuildDirectoryList` takes
  the spec so it lists the same directory as the file list.
  `specmatch`/`split_spec` verified with a standalone test (17 cases).
- **Dead Alt+Bksp / Alt+Del / Ctrl+Ins combos** — `message.c` read
  `keyportvalue` (BIOS port 0x60) to synthesize `ALT_BS`, `ALT_DEL`,
  and `CTRL_INS`, but nothing ever set it after the ISR removal.
  `map_rgfw_key` in `vga_emu.c` now maps them from RGFW key +
  modifier state (`df_mods`), like the existing Alt+F1..F10 mapping;
  the dead `keyportvalue` block and variable are removed.
- **Vestigial `setvect`/`getvect` removed** — `message.c` no longer
  installs the fake BIOS timer/keyboard/crit ISRs. Removing them
  exposed that the tick timers (`doubletimer`, `delaytimer`,
  `clocktimer`) had *never* counted down — `setvect` was always a
  no-op, so `CLOCKTICK` fired once at startup and the status-bar
  clock was frozen, and double-click/typematic timing was stuck.
  `collect_events` now drives the timers from a real monotonic clock
  (`vga_time_ms()`, 18.2 ticks/sec). Verified: status-bar clock
  blinks/updates. Also removed the dead `oldtimer`/`oldkeyboard`/
  `newtimer`/`newkeyboard`/`newcrit` handlers, the `TIMER`/
  `KEYBOARDVECT`/`CRIT`/`KEYBOARDPORT` vector defines, `IREGS`,
  `clockticks`, `critcount`, and the `console.c` `setvect`/`getvect`
  stubs.
- **Arrow/nav keys dropped under synthetic input** — RGFW's Win32
  backend derives the key from the scancode in `WM_KEYDOWN`'s `lParam`.
  `SendKeys`/`keybd_event` inject zero scancodes, and even with an
  explicit scan code Windows does not set the extended flag for
  E0-prefixed keys — the plain scancode then collides with numpad keys
  (`VK_UP` and `VK_NUMPAD8` both yield `0x48`; the table distinguishes
  them via the `0x100` extended bit that injected input lacks). Fixed
  in `include/RGFW.h` (`WM_KEYUP`/`WM_KEYDOWN`): after resolving the
  scancode (from `lParam`, or `MapVirtualKeyW` when empty), the
  extended bit is forced for the E0-prefixed VKs — arrows,
  Ins/Del/Home/End/PgUp/PgDn, numpad `/` — because `wParam` already
  disambiguates them from the numpad keys (which have distinct VKs).
  A fallback retry with `scancode | 0x100` remains for other extended
  keys (Apps, Win keys). Verified end-to-end with injected input:
  arrows navigate menus (`KEYBOARD p1=4304` = `DN`) and
  `tests/keytest.exe` produces the correct `RGFW_key*` values. Real
  keyboards were never affected.
- **Child-window min/max/restore verified** — drove the D-Flat system
  menu on the ASCII-table child window (Utilities→ASCII table, control
  box click) with injected keys: `Ma~ximize` filled the client area
  (`rc 0,1-79,23`, `ISMAXIMIZED`), `~Restore` returned it to
  `19,2-59,21`, `Mi~nimize` collapsed it to an icon (`69,21-78,23`,
  `ISMINIMIZED`), and `~Restore` from the icon's control box brought it
  back. Menu keyboard navigation (CAPTURE_KEYBOARD → popdown
  `KeyboardMsg`) confirmed working for arrows + Enter.
- **Artificial capacity limits removed** — all `INCLUDE_*`/feature
  guards stripped; message/event/key queues, text storage, cursor
  stack, help tables, menu/dialog definitions, cascaders, and the
  Window menu are all dynamically sized (`MAXMESSAGES`, `MAXTEXTLEN`,
  `MAXPULLDOWNS`/`MAXSELECTIONS`/`MAXCONTROLS`, `MAXCASCADES`, the
  9-document Window-menu cap, `MAXTEXTLINE` scratch buffers, and
  `MAXPATH`-class constants are gone). See `doc/DESIGN.md`.
- **OOM handling made deterministic** — `DFrealloc` failure could
  store NULL alongside an updated capacity (later growth then
  returned NULL without allocating), and the `AllocError` setjmp lived
  in `init_messages` after it had returned, so OOM longjmp'd into a
  dead stack frame. `AllocationError` now exits cleanly; the
  `AllocError`/`AllocTesting` machinery is removed.
- **Buffer shrink hysteresis** — `DFGrowBuf` scratch buffers shrink
  when capacity exceeds 8× demand (64KB floor), and `BuildTextPointers`
  shrinks `wnd->text`/`TextPointers` at 4× (64KB/256-pointer floors),
  so a one-off spike (e.g. a giant paste) no longer pins memory for
  the window/process lifetime. Queues intentionally keep peak capacity.
- **Internal clipboard replaced by the native OS clipboard** —
  `Clipboard`/`ClipboardLength`/`ClearClipboard` removed;
  `clipbord.c` now bridges to `RGFW_readClipboard*`/`RGFW_writeClipboard`
  with CP437↔UTF-8 conversion at the boundary, CRLF normalization, and
  dynamic allocation. `PasteFromClipboard` is a function returning
  BOOL; `DFClipboardHasText()` probes for menu activation; headless
  builds no-op safely. `RGFW_IMPLEMENTATION` moved into `vga_emu.c`
  so other library files can include `RGFW.h` for declarations.
- **`API_REFERENCE.md` brought current** — added the Clipboard
  Functions and Memory Management (`DFmalloc`/`DFcalloc`/`DFrealloc`/
  `DFGrowBuf`) sections; all 132 `dflat.h` prototypes are now covered.

## Feature and capacity model (post limit-removal refactor)

There are no `INCLUDE_*` or other feature-gating compile-time switches
left in the codebase — every feature is compiled unconditionally, and
unused code is eliminated by the linker (`-ffunction-sections
-fdata-sections` + `--gc-sections`/`-dead_strip`, see `doc/DESIGN.md`).
All artificial capacity limits were removed: message/event/key queues
grow on demand and never drop items, text storage and pointer tables
grow geometrically, menu/dialog definitions are sentinel-terminated
arrays (the `DEFMENU`/`DIALOGBOX` syntax is unchanged), and the Window
menu is built dynamically. Remaining limits are only OS/hardware/API
or file-format imposed (16 colors/CP437/8×16 cells, `PATH_MAX` paths,
`uint16_t` grid coordinates, API enum IDs). Allocation goes through
`DFmalloc`/`DFcalloc`/`DFrealloc`/`DFGrowBuf`; out-of-memory is fatal
(the old `AllocError` longjmp targeted a dead stack frame and has been
removed), and oversized buffers shrink under hysteresis (see
`doc/DESIGN.md`).

All vestigial DOS code has been removed: `ShellDOS`/`ID_DOS`,
`getdisk`/`setdisk` (and the fake "C:" drive listbox in the file
dialogs), `beep`, `set_cursor_type`/`normalcursor`, `videomode`,
`video_mode`/`video_page`, `isEGA`/`isVGA`/`ismono`/`istext`,
`Set25/43/50` + the Display dialog's 25/43/50-line options, the
snowy-CGA checkbox, `clearBIOSbuffer`, `waitforkeyboard`/`WAITKEYBOARD`,
the `fnsplit`/`fnmerge` compat macros, and memopad's Lpt/Com printer
support (`PrintPad`, `PrintSetup` dialog, `cfg.PrinterPort`/margins).
`CONFIG` layout changed — `VERSION` bumped to "Version 21" so stale
`.cfg` files are discarded. `chdir(Cwd+2)` on exit (which skipped the
first two chars of POSIX paths) is now `chdir(Cwd)`.

The file dialogs' Directories listbox now has navigation entries
pinned to the top (`BuildDirNavEntries` in `direct.c`): on Windows,
every drive letter that `opendir("X:/")` succeeds on is listed as
`X:` — `chdir("X:")` resolves to that drive's stored per-drive
current directory (DOS semantics, verified empirically); on POSIX,
`/` is listed; `..` follows unless the working directory is the
filesystem root (`path_is_root` handles `/`, `X:\`, and UNC
`\\server\share` roots). Entries only appear when the listbox shows
the cwd (spec has no directory component). Choosing one uses the
existing `chdir` + `InitDlgBox` path.

## Open issues

### 1. Minimize/Maximize/Restore — verified
The app window's min/max/restore is handled by the OS and verified
live. D-Flat `MINIMIZE`/`MAXIMIZE`/`RESTORE` on child windows were
verified via the system menu on the ASCII-table window (see Resolved).
`Move`/`Size` enter interactive move/resize modes — same `MOVE`/`SIZE`
message paths already exercised by dragging, but not separately
verified through the menu.

### 2. Vestigial `setvect`/`getvect` calls — resolved
See Resolved: ISR plumbing removed and the tick timers are now driven
by `vga_time_ms()` in `collect_events`.

### 3. Automated tests are minimal — improving
`tests/` has `minimal_test.c`, `test_vga.c`, `keytest.c` (an RGFW
key-event harness), and `saveself_test.c`. A `DFLAT_HEADLESS` build
mode (`HEADLESS=1 make BUILD=build-<platform>-headless tests`, run
via `make check`) compiles the library with the text grid but no
RGFW window, so window/message logic can be unit-tested without a
display. `saveself_test` covers the SAVESELF invalidation fixes
(underlying repaint and grid resize). Still no coverage for the
menu system, editor, or file I/O.

### 4. Phase 3 polish (not yet done)
- HiDPI: pixel vs logical size handling in RGFW surface sizing.
- Persist window size across runs (e.g. in `memopad.cfg`).
- OS window title is set once at startup (`vga_set_window_title`);
  could be synced if the app title ever changes.
- `Set25/43/50`, the Display dialog's screen-lines options, and the
  snowy-CGA checkbox were removed entirely (DOS VGA modes, dead under
  RGFW); border/title/status-bar options still apply to child windows.
- The app window no longer has a D-Flat-drawn system menu (`Alt+-`,
  control-box click) — the native OS menu replaces it. D-Flat system
  menus still work on child windows.
- Non-memopad windows clamp into view on `SCREEN_RESIZED` but do not
  reflow; apps handle `SCREEN_RESIZED` in their wndproc (see memopad's
  proportional rescale as the template).
- ~~Grid caps at 2048 cols × 512 rows~~ — resolved: the arbitrary caps
  were removed; the grid is bounded only by the `uint16_t` cell
  coordinate type and available memory.

### 5. Linux build warning
`memopad.c` `snprintf` path-join could truncate on very long paths —
mitigated by enlarging `full_path`; a `-Wformat-truncation` warning
may still appear on some GCC versions.

## Platform status

- **Windows**: extensively tested (build, run, resize, menus, help,
  multi-window, input, native OS chrome: move/resize/min/max/restore/
  close all delegated to the OS and verified live).
- **Linux**: builds clean; less interactive testing done. The OS-chrome
  path is platform-neutral in D-Flat (attribute strip + close callback),
  but RGFW close/resize event behavior on X11/Wayland is unverified.
- **macOS**: not tested.
