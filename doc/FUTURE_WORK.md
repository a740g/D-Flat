# D-Flat — Future Work

Deferred features and residual verification items, carried over from
`REMAINING_ISSUES.md` (deleted once the platform-layer work landed).
Each entry has enough design detail to implement without re-discovery.

## 1. Multi-level undo for edit boxes — designed, not implemented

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
## 2. Word wrap does not reflow opened files — designed, not implemented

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

## 3. Smaller residual items

- **Move/Size via the system menu** — `MINIMIZE`/`MAXIMIZE`/`RESTORE`
  verified live on child windows; the interactive `MOVE`/`SIZE` menu
  paths share the same message handlers as dragging but were never
  separately exercised. Verify interactively when convenient.
- **HiDPI: per-monitor awareness** — the Windows backend calls
  `SetProcessDPIAware()` (system-aware): the grid gets physical pixels
  at the *system* DPI and `update_render_metrics` integer-scales cells
  crisply. `WM_DPICHANGED` is handled but only fires for
  per-monitor-aware apps, so moving the window to a different-DPI
  monitor keeps stale scaling until restart. Upgrading to
  `PER_MONITOR_AWARE_V2` + honoring the `WM_DPICHANGED` suggested rect
  is the remaining work; needs interactive multi-monitor verification.
  X11 reads `Xft.dpi` into `monitor.scaleX/Y` and macOS reads
  `backingScaleFactor`, but nothing consumes those fields yet
  (`DF_MONITOR_SCALE`/`DF_EVENT_SCALE_UPDATED` are plumbing only).
- **File-I/O test coverage** — `tests/` covers menus, cursor keys,
  editbox helpers/messages, dialogs, SAVESELF, zoom. Still no coverage
  for file open/save paths (`direct.c`, `fileopen.c`) or the help
  database loader beyond `helpclick_test`.
- **Test count** — 25 suites / 50 tests (see `make test` output for the
  live number).

## Platform status

- **Windows**: extensively tested (build, run, resize, menus, help,
  multi-window, input, native OS chrome: move/resize/min/max/restore/
  close all delegated to the OS and verified live).
- **Linux**: builds clean; less interactive testing done. The OS-chrome
  path is platform-neutral in D-Flat (attribute strip + close callback),
  but platform close/resize event behavior on X11 is unverified.
- **macOS**: not tested.
