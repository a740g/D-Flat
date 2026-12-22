# D-Flat Port - Remaining Issues and Observations

This document tracks outstanding issues for the D-Flat TUI→native port
(platform layer + VGA text-mode emulation). Entries are removed or marked done as
they are resolved.

## Resolved (kept for history)

- **Help system** — `memopad.hlp` is now built by the Makefile
  (`huffc` + `fixhelp`) and placed next to the executable;
  `df_help_load("memopad")` is enabled and verified (Help menu →
  "Keys help" opens the dialog; F1 works contextually).
- **`scdos.c.disabled` / `scdos.h`** — deleted; every function had a
  modern replacement (`keyhit`/`vga_get_key`, `posix_fnsplit`/`fnmerge`,
  console.c stubs, dirent-based enumeration).
- **FixTabMenu segfault** — root cause was a write into a string
  literal (`"~Tabs ( )"` lives in `.rodata` on Windows). The title is
  now a writable `static char TabsTitle[]` in `src/menus.c`, and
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
- **Keyboard/mouse input** — platform mouse-button enum → D-Flat bitmask, full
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
- **Dropped keystrokes** — single `last_key` slot in `df_screen` lost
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
- **Button-click freeze (`waitformouse`)** — `df_mouse_wait()` was a
  macro `while(df_mouse_buttons());` that spun on the event-derived button
  state without pumping platform events, so the button-release event was
  never seen → any click on a D-Flat BUTTON (e.g. About's OK) froze
  the app. Now a real function in `mouse.c` that pumps events via
  `vga_pump_events()` and polls `vga_any_mouse_button_down()`
  (the platform's synchronous `df_is_mouse_down` state).
- **Stale-object trap** — the Makefile had no header dependencies, so
  `message.o` kept the old `waitformouse` macro inlined long after
  `system.h` changed (this masked the fix above). `CFLAGS` now has
  `-MMD -MP` and the generated `.d` files are included — for library
  *and* test objects (test `.d` files were generated but never
  `-include`d until the 16+16 color work exposed stale
  `test_dfwrap_test.o` reading `VGA_Renderer` at the old offset).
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
  value (7). `df_window_create(PICTUREBOX,...)` therefore created the
  windows with `Class=18` = HELPBOX: messages chained through
  HelpBoxProc/DialogProc instead of PictureProc/TextBoxProc, so the
  BORDER/PAINT handling that draws the frame, title, and controls
  never ran correctly. Fix: removed the bogus `#define` and enabled
  `INCLUDE_PICTUREBOX` unconditionally (it had only been defined under
  `BUILD_FULL_DFLAT`, which is why the wrong literal was added as a
  workaround). `df_calendar_open()`/`BarChart()` also send explicit
  `SHOW_WINDOW` + `SETFOCUS` + `PAINT` after creation. Verified via
  pixel analysis: calendar frame, title, min/max/restore controls, and
  full date grid render; bar chart window border paints. Note: menu
  hitboxes use `x1-4*i` which correctly compensates for the invisible
  CHANGECOLOR/RESETCOLOR bytes each title emits — display position and
  click target do align.
- **Native OS chrome for the application window** — the OS window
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
- **OS close routing (data-loss fix)** — the platform close path previously
  set `should_close` directly, bypassing memopad's save prompts. A
  `close_callback` hook on `VGA_Renderer` now routes X-button /
  Alt+F4 / taskbar-close through `df_msg_request_close()`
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
- **Alt+F4 / Alt+F1–F10 never reached D-Flat** — `df_map_dos_key` mapped
  F-keys to plain `F1..F10` before checking modifiers, and
  `map_alt_key` only covered letters/digits. Alt+F-keys now produce
  `ALT_F1..ALT_F10` codes, so `ALT_F4` (close) and `ALT_F6` (cycle
  document windows) work; menu mnemonics (`ALT_<letter>`) unchanged.
- **Resized window rendered with diagonal shear/dither** — the
  the Windows `df_window_blit_surface` copied the whole image with a
  single `df_copy_image_data` call, which writes tightly packed rows.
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
  does not cascade, so children kept their stale `wasCleared = true`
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
  windows (`!p2`); full repaints (`p2 == true`, e.g. `SHOW_WINDOW`)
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
- **Ghost of a dialog left behind after closing a nested dialog** —
  opening a dialog's Help, closing it, then cancelling the parent
  dialog left the parent's pixels on screen. Sequence: the help
  dialog's `SHOW_WINDOW` ran `InvalidateVideoSaves`, freeing the
  parent dialog's `videosave`; when focus returned to a parent
  control, `ControlProc` (`dialbox.c`) sent `SHOW_WINDOW` to the
  already-visible parent dialog, and `ShowWindowMsg` recaptured its
  *own* pixels as the "underneath" save because it only checked
  `videosave == NULL`. On close, `PutVideoBuffer` restored the
  dialog itself — a ghost only a repaint (e.g. dragging a window)
  could remove. `ShowWindowMsg` now captures only on a real
  hidden->visible transition (`!df_window_is_visible(wnd)`): a visible window's
  screen area always contains its own pixels, so recapture can never
  be correct; with no save the hide path falls back to
  `PaintOverLappers`. Covered by `saveself_test` test 5 (real
  `DIALOG` windows + `DialogProc` controls + focus return).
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
  `df_map_dos_key` in `platform.c` now maps them from DF key +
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
- **Arrow/nav keys dropped under synthetic input** — the platform's Win32
  backend derives the key from the scancode in `WM_KEYDOWN`'s `lParam`.
  `SendKeys`/`keybd_event` inject zero scancodes, and even with an
  explicit scan code Windows does not set the extended flag for
  E0-prefixed keys — the plain scancode then collides with numpad keys
  (`VK_UP` and `VK_NUMPAD8` both yield `0x48`; the table distinguishes
  them via the `0x100` extended bit that injected input lacks). Fixed
  in `src/platform.c` (`WM_KEYUP`/`WM_KEYDOWN`): after resolving the
  scancode (from `lParam`, or `MapVirtualKeyW` when empty), the
  extended bit is forced for the E0-prefixed VKs — arrows,
  Ins/Del/Home/End/PgUp/PgDn, numpad `/` — because `wParam` already
  disambiguates them from the numpad keys (which have distinct VKs).
  A fallback retry with `scancode | 0x100` remains for other extended
  keys (Apps, Win keys). Verified end-to-end with injected input:
  arrows navigate menus (`KEYBOARD p1=4304` = `DN`) and the (since
  removed) `keytest` probe produced the correct `DF_KEY_*` values.
  Real keyboards were never affected.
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
  `clipbord.c` now bridges to `df_read_clipboard*`/`df_write_clipboard`
  with CP437↔UTF-8 conversion at the boundary, CRLF normalization, and
  dynamic allocation. `PasteFromClipboard` is a function returning
  bool; `df_clipboard_has_text()` probes for menu activation; headless
  builds no-op safely. the platform implementation lives in `src/platform.c`
  with declarations in `include/platform.h`.
- **`API_REFERENCE.md` brought current** — added the Clipboard
  Functions and Memory Management (`DFmalloc`/`DFcalloc`/`DFrealloc`/
  `DFGrowBuf`) sections; all 132 `dflat.h` prototypes are now covered.
- **Close-path use-after-frees found by the unified ASan test run** —
  running all suites in one process exposed three latent bugs that
  per-file executables never reached: `statbar.c` PAINT copied 9
  bytes of an unterminated `time_string` over the status-bar buffer's
  NUL (heap-buffer-overflow in `PutWindowLine`); `editbox.c` and
  `menubar.c` `CLOSE_WINDOW` handlers called `BaseWndProc` first —
  which frees the window — then dereferenced it (`wnd->text`).
  Editbox now frees `wnd->text` before the base close and guards
  `CLEARTEXT` during the close cascade; menubar saves the text
  pointer before the base close. `testenv_reset()` also drains the
  message queue before/after closing suite windows so stale queued
  messages can't target freed windows.
- **Empty-menu crash on keyboard navigation** — with no document
  windows open, selecting the Window menu created a POPDOWNMENU
  window even though `PrepWindowMenu` produced zero selections: the
  window was never shown or given `BUILD_SELECTIONS`, but its
  `CREATE_WINDOW` still took the mouse/keyboard captures and focus,
  leaving `wnd->mnu == NULL`. The next keystroke reached
  `PopDownProc`'s `KeyboardMsg`, which dereferenced
  `wnd->mnu->Selections` unconditionally → NULL deref, app exit.
  `SelectionMsg` now skips pop-down creation entirely for menus with
  no selections, and `PopDownProc`'s `KeyboardMsg` NULL-guards the
  `wnd->mnu` deref. Because `mwnd == NULL` also meant "no menu session
  active" in the arrow/hover handlers, a new `menu_session` flag now
  tracks the session explicitly so arrowing or hovering past an empty
  menu still opens the next menu's drop-down. Covered by
  `tests/menukb_test.c`, which drives the real
  `inFocus`/`CaptureKeyboard` key routing.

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

### 3. Automated tests — unified greatest.h runner

`tests/` holds 20 suites (39 tests) built on `greatest.h`, compiled
into a single `dflat_tests` runner (`tests/runner.c` + shared
`tests/testenv.c`). `make test` / `mingw32-make PLATFORM=windows
test` builds with `DFLAT_HEADLESS` (text grid, no OS window) into
`build/<platform>-headless/` and runs the runner once; greatest CLI
filters (`-s`/`-t`/`-x`/`-l`) select suites/tests for CI. The old
interactive probes (`keytest.c`, `test_vga.c`) were removed — all
tests are non-interactive. `saveself_test` covers the SAVESELF
invalidation fixes (underlying repaint and grid resize). Still no
coverage for the menu system, editor, or file I/O.

### 4. Phase 3 polish (not yet done)

- HiDPI: pixel vs logical size handling in platform surface sizing.
- Persist window size across runs (e.g. in `memopad.cfg`).
- OS window title is set once at startup (`vga_set_window_title`);
  could be synced if the app title ever changes.
- `Set25/43/50`, the Display dialog's screen-lines options, and the
  snowy-CGA checkbox were removed entirely (DOS VGA modes, dead under
  the platform layer); border/title/status-bar options still apply to child windows.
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

### 6. Multi-level undo for edit boxes — designed, not implemented

**Current state.** Undo is a single slot: `wnd->DeletedText` /
`wnd->DeletedLength` (`include/dflat.h`, edit-box fields). Every
operation that deletes text calls `SaveDeletedText(wnd, ptr, len)`
(`src/editbox.c` ~line 1240), which `DFrealloc`s one buffer and
copies the deleted bytes into it — the previous contents are
overwritten, so only the *most recent* deletion can be undone.
`UndoCmd` (~line 985) restores it with `PasteText` and frees the
buffer. Consequences:

- Only deletions are undoable. Pure insertions (typing, paste of new
  text) leave `DeletedText` untouched, so Ctrl+Z after typing does
  nothing or restores an unrelated older deletion.
- Cut/paste/delete-block/clear/search-replace all funnel through the
  same single slot, so any second edit destroys the first undo.
- `ID_UNDO` is the only consumer; there is no redo.

**Goal.** A bounded history of edit operations per edit box, each
independently undoable (and ideally redoable), matching what users
expect from Ctrl+Z / Ctrl+Y in a modern editor. memopad's document
windows are `EDITOR`-class windows derived from `EDITBOX`, so the
work belongs in `editbox.c` and propagates automatically.

**Data model (recommended).** One record per atomic user edit:

```c
/* in struct window, edit-box fields section */
UndoRec *undo_stack;   /* dynamic array, oldest first */
int undo_count;        /* entries in use */
int undo_cap;          /* allocated capacity */
int undo_pos;          /* index of next record to undo (-1 style:
                          undo_pos == undo_count means nothing
                          undone yet) */
```

```c
typedef struct {
    long where;        /* absolute offset into wnd->text */
    unsigned ins_len;  /* chars the op inserted (0 for pure delete) */
    unsigned del_len;  /* chars the op deleted  (0 for pure insert) */
    char *dtext;       /* the del_len deleted bytes (malloc'd) */
    char *itext;       /* the ins_len inserted bytes (malloc'd) */
} UndoRec;
```

Storing *both* the deleted and inserted text (rather than deriving
one side at undo time) keeps undo/redo symmetric and avoids
re-scanning the buffer; edit sizes are small in practice and the
project already accepts memory proportional to content
(`DFGrowBuf`/`DFrealloc` everywhere, no artificial caps — see the
feature/capacity section above). A record count cap (e.g. 100) may be
added later if memory becomes a concern; do not hard-code one now.

**Recording API.** Add to `editbox.c` (static) or `dflat.h` if other
classes need it:

```c
/* call BEFORE mutating wnd->text; fills rec with what is about to
   change. Returns false if the op can't be recorded (e.g. OOM is
   fatal anyway, so mainly for "nothing to record"). */
static bool UndoBegin(WINDOW wnd, long where,
                      unsigned del_len, unsigned ins_len);
/* copies del_len bytes at 'where' into rec->dtext and, when
   ins_len > 0, the bytes that WILL occupy [where, where+ins_len)
   must be supplied by the caller AFTER the mutation via
   UndoFinishInsert(wnd, rec, ins_ptr) — or simpler: callers that
   know both sides upfront (paste-over-selection, replace) pass both
   buffers to UndoRecord(wnd, where, del_ptr, del_len, ins_ptr,
   ins_len) which snapshots them before the mutation. */
```

Simplest robust shape: **snapshot before mutate**. Every mutation
site already knows the old bytes (they're in the buffer) and the new
bytes (the key char, the clipboard text, the replacement string).
So one function suffices:

```c
static void UndoPush(WINDOW wnd, long where,
                     const char *del, unsigned del_len,
                     const char *ins, unsigned ins_len);
```

It appends a record to `undo_stack` (growing via `DFrealloc`),
mallocs/copies `del`/`ins` into it, truncates any redo tail
(`undo_pos` semantics below), and is a no-op when both lengths are 0.
Push *before* the mutation while the old bytes are still readable;
the `ins` pointer may point into `wnd->text` itself (e.g. KeyTyped
can pass the incoming char) — copy it inside UndoPush.

For ops where the inserted text is produced *by* the mutation
(KeyTyped inserting `c`, DelKey deleting), callers pass the literal
new bytes (`&c`, len 1) or NULL/0 — the record doesn't need to know
how the buffer changed, only what to restore.

**Undo/redo application.** `UndoRec` is self-describing:

- Undo record R: delete `R->ins_len` bytes at `R->where`, then insert
  `R->dtext` (`R->del_len` bytes) at `R->where`.
- Redo is the same operation with ins/del swapped — implement by
  keeping a parallel `redo` view rather than duplicate records: keep
  `undo_pos` = number of records currently "applied". Records
  `[0, undo_pos)` are undoable (oldest→newest); `[undo_pos,
  undo_count)` are redoable. `Ctrl+Z`: if `undo_pos > 0`, apply
  inverse of `stack[--undo_pos]`. `Ctrl+Y`: if `undo_pos <
  undo_count`, apply forward of `stack[undo_pos++]`. A new
  `UndoPush` sets `undo_count = undo_pos` first (redo tail dropped).

Buffer surgery helper (shared by undo/redo/paste):

```c
/* replace del_len bytes at 'where' with ins/ins_len, grow/shrink
   wnd->text as needed, rebuild TextPointers, fix textlen.
   Returns false if MaxTextLength would be exceeded. */
static bool BufferReplace(WINDOW wnd, long where,
                          unsigned del_len,
                          const char *ins, unsigned ins_len);
```

This is essentially `PasteText` generalized (PasteText already does
the memmove-grow-BuildTextPointers dance at `CurrChar`); refactor it
to take an absolute offset, then `PasteText` becomes a thin wrapper.

**Cursor/selection after undo.** Put the cursor at `where +
del_len` (end of restored deleted text) — i.e. where the user's edit
"landed". Clear the text block (`ClearTextBlock`) and set
`TextChanged = true`. `BuildTextPointers` must run before computing
`CurrLine`/`CurrCol` from `where` (or store line/col in the record —
absolute offset is simpler and survives line-count changes since
`TextLineNumber`/`TextPointers` can re-derive it; verify
`df_textbox_line_number(wnd, text+where)` gives the line and col =
`where - TextPointers[line]`).

**Mutation sites to instrument** (all text changes must push a
record *before* mutating, and must NOT push while applying undo/redo
— guard with a `bool UndoActive` flag or an `in_undo` parameter;
undo/redo must bypass the recording layer entirely):

| Site | File:line (~) | Op |
| --- | --- | --- |
| `KeyTyped` | editbox.c ~595 | insert 1 char (or overwrite 1 char when `!InsertMode && *currchar != '\n'` — that's a replace: del_len=1, ins_len=1) |
| `DelKey` | editbox.c ~542 | delete 1 char (or marked block via `ID_DELETETEXT` — that path records itself) |
| `DeleteTextCmd` | editbox.c ~907 | delete marked block |
| `ClearCmd` | editbox.c ~950 | replace marked block's inner chars with `\n`s — del/ins both nonzero |
| `PasteText` | clipbord.c ~229 | insert clipboard text (after deleting marked block — two records or one combined? see below) |
| `replacetext` | search.c ~39 | search/replace swap |
| `ParagraphCmd` | editbox.c ~994 | paragraph reformat (composite — see below) |
| `ExpandTabs`/`CollapseTabs` | editor.c ~61-90 | tab expansion on load/save — probably exclude (document-load transform, not a user edit); decide deliberately |
| `UndoCmd`/new redo | editbox.c ~985 | must NOT record |

**Composite ops.** "Type over selection" and "paste over
selection" are delete+insert. Two options: (a) push two records —
undo then takes two Ctrl+Z presses, which feels wrong; (b) push one
record with both del and ins — the model already supports this
(`ins_len`/`del_len`/`dtext`/`itext` are independent). Prefer (b):
in `DoKeyStroke`/`KeyTyped` and `PasteFromClipboard`, when a block is
marked, snapshot the block bytes as `del` and the incoming text as
`ins` in a single `UndoPush`, then do delete+insert. `DeleteTextCmd`
called from those paths must then skip its own push (add a flag or
have it take the record from the caller).

**Special cases to handle**

- `MaxTextLength`/`textlen` growth: `BufferReplace` must replicate
  `KeyTyped`'s geometric growth (`textlen += max(GROWLENGTH,
  textlen)`, capped at `MaxTextLength`) and the `text[textlen-1]=='\0'`
  sentinel convention — read `KeyTyped` carefully before writing it.
- `wlines`/`TextPointers`/`textwidth`: all rebuilt by
  `BuildTextPointers`; `textwidth` (longest-line cache) must be
  recomputed or invalidated — check every current mutation site for
  whether it updates `textwidth` and mirror that.
- `protect` (password fields): undo should still work — it's text,
  not display.
- Read-only (`READONLY`/`EditorGlobalReadOnly`): no mutations reach
  the sites, so nothing to do.
- `SETTEXT`/`CLEARTEXT`/file load: clear the undo stack (new
  document = new history). Also clear on `CLOSE_WINDOW` (free all
  `dtext`/`itext` and the stack — the current `DeletedText` free in
  `CloseWindowMsg` is the model).
- `TextChanged` flag: set on undo/redo like any edit.
- Very large ops (paste of a whole file): record stores the bytes —
  acceptable per the no-artificial-caps policy; if it ever matters,
  cap `ins_len`/`del_len` recording and skip the record (undo just
  won't cover that op).
- `search.c` replace-all loops call `replacetext` per match — each
  match becomes its own undo record (fine) or batch them if it feels
  granular; per-match is simpler and matches user expectation of
  stepping back through replaces.

**Suggested implementation order**

1. `UndoRec` struct + stack fields in `dflat.h`; alloc/free helpers.
2. `BufferReplace` (refactor `PasteText` onto it).
3. `UndoPush` + record call sites for the *simple* ops first:
   `KeyTyped`, `DelKey`, `DeleteTextCmd`, `PasteText`.
4. `UndoCmd` rewrite: pop/invert via `BufferReplace`, cursor restore,
   `undo_pos` bookkeeping; keep `ID_UNDO` command wiring unchanged.
5. Composite delete+insert ops (type/paste over selection).
6. `ClearCmd`, `replacetext`, `ParagraphCmd`.
7. Redo (`ID_REDO` command + Ctrl+Y accelerator in `menus.c`, mirroring
   how `ID_UNDO`/Ctrl+Z is wired; add key label in `keys.c` if a new
   keycode is needed — Ctrl+Y likely already maps).
8. Tests: extend `tests/` headless style — drive `df_msg_send(
   KEYBOARD, ...)` sequences on a real EDITBOX like
   `cursorkeys_test.c` does, assert `wnd->text` after undo/redo.
   Cases: type-char undo, backspace undo, block-delete undo,
   paste undo, undo-then-new-edit kills redo, multi-level chain.

**Reference points in code**

- `SaveDeletedText`/`UndoCmd`: editbox.c ~1240/~985 (the single-slot
  mechanism being replaced).
- `PasteText`: clipbord.c ~229 (buffer-surgery template).
- `KeyTyped` growth logic: editbox.c ~620-650.
- `DeleteTextCmd`/`ClearCmd`: editbox.c ~907/~950 (block byte-range
  computation incl. the mark-ordering guards ported earlier).
- `BuildTextPointers`/`TextLineNumber`/`ModTextPointers`: text.c /
  dflat.h macros — pointer-table maintenance after buffer edits.
- Command wiring: `ID_UNDO` in `include/commands.h`, `menus.c`
  accelerators, `editbox.c` `CommandMsg`.

### 7. Word wrap does not reflow opened files — designed, not implemented

**Current state.** Options > Word wrap toggles `wnd->WordWrapMode`
but has no visible effect on existing text. The flag *does*
propagate correctly: the menu `TOGGLE` flips `CHECKED`
(`menubar.c` ~142), `df_msg_send(df_menu_get_doc_focus(), SETFOCUS)` runs the
doc's focus handler which sets `WordWrapMode` from
`GetCommandToggle` (memopad.c ~592, edit.cpp ~255), then `COMMAND`
is posted to the app window which stores `cfg.WordWrap`
(memopad.c ~313, edit.cpp ~389). The field is only *read* at
`editbox.c` ~671: when typing a char at `WndCol ==
ClientWidth-1` in a multiline editbox it chooses between inserting
`'\n'` (wrap) and `HORIZSCROLL`. Nothing reflows, repaints, or
re-wraps existing content — toggling is a no-op until the user
types past the right margin.

**Goal.** Toggling word wrap (and opening a file while wrap is on —
`cfg.WordWrap` defaults true, `config.c` ~441) reflows the
displayed text at word boundaries; toggling off restores the
original hard-line structure losslessly.

**Why it's non-trivial.** The editbox stores one flat buffer
(`wnd->text`) where `'\n'` is the *only* line delimiter.
`BuildTextPointers` (`textbox.c` ~872) builds `TextPointers`, an
offset table defining "lines" for cursor math (`CurrLine`/`CurrCol`),
view state (`wtop`/`wleft`), selection blocks, display
(`GetTextLine`/`WriteTextLine`), search, clipboard, and stats.
Display-time wrapping would have to map every one of those through
a wrap layer — rejected as too invasive.

**Chosen design: soft line-break sentinels in the buffer.** Two
non-printable chars act as line terminators everywhere `'\n'` does:

- `WRAP_SP` (e.g. `'\x01'`) — break that consumed a space; unwrap
  restores `' '`.
- `WRAP_NSP` (e.g. `'\x02'`) — break inserted mid-word (overlong
  word, per user decision); unwrap deletes it.

Two sentinels make wrap→unwrap lossless. Backspace at a wrapped
line start deletes the sentinel and joins lines naturally; Delete
at a line end does the same upward — standard wrap behavior for
free.

**Consumers that must treat `{ '\n', WRAP_SP, WRAP_NSP }` as EOL**
(a shared `isBRK(c)` helper):

- `BuildTextPointers` (textbox.c ~888 `*cp != '\n'`)
- `GetTextLine` (textbox.c ~642) — display line extraction
- `GetTextMsg` (editbox.c ~109) and the `strchr(lp,'\n')` sites
  (editbox.c ~245, ~307) — line-length scans
- editbox.c `'\n'` checks that mean "end of line": ~197, ~546, ~552,
  ~1033, ~1053, ~1255, ~1271, ~1325 (audit each — some mean *hard*
  newline specifically, e.g. Enter-key handling and paragraph ops)
- `isWhite` macro (editbox.c ~7): `WRAP_SP` must count as whitespace
  (it replaced a space) for word-motion (~1348-1379) and
  `StatsForMarked` (~1481) — otherwise "word1\x01word2" merges into
  one word and word counts inflate.

**Reflow engine** (editbox.c):

- A *logical line* is the span between real `'\n'`s, containing any
  sentinels. `ReflowLogicalLine(wnd, lo, hi)`:
  1. Extract `[lo,hi)`, normalize: `WRAP_SP`→`' '`, `WRAP_NSP`→
     deleted.
  2. Wrap the logical text at `df_window_client_width(wnd)`: break at the last
     space ≤ width (emit `WRAP_SP` in place of it); if no space,
     break mid-word at width (emit `WRAP_NSP`, per user decision).
  3. Replace the buffer span (grow/shrink `wnd->text` via the
     `textlen`/`DFrealloc` convention used by `KeyTyped` ~620-650),
     `BuildTextPointers`, recompute `textwidth`.
- `ReflowAllText(wnd)` — whole-buffer pass (used on toggle, SETTEXT,
  resize, paste); build the new buffer in one sweep rather than
  per-line replacement so offsets stay sane.
- **Cursor/selection remap.** `CurrLine`/`CurrCol` and
  `BlkBeg/EndLine/Col` are *display*-line indices that shift when
  line counts change. Save each as an absolute buffer offset (or
  logical-line ordinal + logical char index — count non-sentinel
  chars, `WRAP_SP`=1, `WRAP_NSP`=0) before reflow, then re-derive
  (line,col) after `BuildTextPointers` via `TextLineNumber`. Clamp
  out-of-range endpoints.

**Hooks** (per user decision: reflow on *every* edit):

- `SetWordWrap(WINDOW, bool)` — new exported API in editbox.c +
  `dflat.h`; sets the flag, reflows or unwraps, rebuilds pointers,
  repaints. Apps call it instead of writing `WordWrapMode`:
  memopad.c ~592/~611, edit.cpp ~255/~313 (edit.cpp `OnWrapCmd`
  must read `cfg.WordWrap` *after* forwarding COMMAND to the parent,
  as it does today).
- `SetTextMsg` (~line 45): after text is set, if `isMultiLine &&
  WordWrapMode` → `ReflowAllText` — opened files appear wrapped when
  wrap is on (the default).
- `SizeMsg` (~148): width changed → `ReflowAllText` (only when
  wrapped; unwrap-then-rewrap at the new width).
- Every mutation site reflows the affected logical line:
  `KeyTyped` (~596), `DelKey` (~542), Enter (`c=='\n'` path ~652 —
  reflow the line *before* the new hard break too), block delete/
  clear/paste (`PasteText` clipbord.c ~229 — call an exported
  `ReflowText(wnd)` guarded to multiline EDITBOX + wrap), search
  replace (`replacetext` search.c ~39).
- Typing at the right edge with wrap ON (~661-687): keep the
  space-scan, but emit a sentinel instead of `'\n'` — `WRAP_SP`
  when breaking at a space, `WRAP_NSP` when no space exists —
  then position the cursor at the start of the next display line.
  With wrap OFF the path is unchanged (`HORIZSCROLL`).

**Sanitization (must not leak sentinels):**

- File save: memopad.c ~551 does `fwrite(df_window_text(wnd),
  strlen(df_window_text(wnd)), 1, fp)` — raw buffer would write `'\x01'`/
  `'\x02'` into files. Add `GetPlainText(WINDOW)` (editbox.c,
  exported): malloc'd copy with `WRAP_SP`→`' '`, `WRAP_NSP`→
  deleted; non-editbox windows return an unchanged copy. Update
  memopad `SaveFile` and edit.cpp's save path.
- Clipboard: `CopyToClipboard` (clipbord.c ~193) slices the raw
  buffer — strip sentinels the same way (safe unconditionally;
  other classes never contain them).
- Paste *into* a wrapped editbox: clipboard text can't contain
  sentinels (sanitized above + OS text), but long pasted lines
  need reflow — covered by the `PasteText` hook.

**Known edges / v1 accepts:**

- Search/replace won't match text spanning a wrap point (sentinel
  sits between the words). Could normalize during compare later.
- Paragraph-level ops see display lines as paragraph breaks —
  probably fine, verify.
- `GetTextLines`/`wlines` counts display lines — correct (wrapped
  doc genuinely has more lines); vertical scroll/`wtop` unaffected.
- `textwidth` recomputes to ≤ ClientWidth while wrapped, so the
  h-scrollbar goes inert (attr stays; scrolling is a no-op). Could
  hide `HSCROLLBAR` while wrapped as polish.
- `protect` (password) fields: sentinels still terminate display
  lines correctly; `isprint` masking unaffected.
- Undo (open issue #6) will need to treat reflow as a mutation or
  exempt it — coordinate when both land.

**Suggested implementation order**

1. Sentinel defs + `isBRK` + terminator updates in textbox.c /
   editbox.c scans; `BuildTextPointers`/`GetTextLine`.
2. `ReflowLogicalLine` + `ReflowAllText` + cursor/selection remap.
3. `UnwrapText` (sentinel→space/delete pass) + `SetWordWrap` API.
4. Hooks: SETTEXT auto-wrap, SIZE, toggle paths in both apps.
5. Per-edit reflow at mutation sites; typing-edge sentinel insert.
6. Sanitization: `GetPlainText` for save, clipboard copy strip.
7. Headless test (EDITBOX multiline, SETTEXT long lines, toggle,
   assert `TextLine` counts/cells, unwrap restores byte-exact,
   save output has no sentinels); `make test` both platforms.

**Reference points**

- Terminator scans: textbox.c ~642/~888; editbox.c ~109/~245/~307.
- Buffer growth convention: `KeyTyped` editbox.c ~620-650
  (`textlen`, `GROWLENGTH`, `MaxTextLength`, guard NULs at
  `textlen-1..textlen+1`).
- Cursor/line model: `TextLine`/`TextLineNumber`/`ModTextPointers`
  (dflat.h ~377-393, textbox.c ~937); `CurrChar` macro ~428.
- Wrap-typing path being replaced: editbox.c ~661-687.
- Flag plumbing that already works: menubar.c ~137-150,
  memopad.c ~589-615, edit.cpp ~250-266/~310-315/~389-392.

## Platform status

- **Windows**: extensively tested (build, run, resize, menus, help,
  multi-window, input, native OS chrome: move/resize/min/max/restore/
  close all delegated to the OS and verified live).
- **Linux**: builds clean; less interactive testing done. The OS-chrome
  path is platform-neutral in D-Flat (attribute strip + close callback),
  but platform close/resize event behavior on X11 is unverified.
- **macOS**: not tested.
