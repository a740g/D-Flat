# D-Flat API Reference

## Overview

D-Flat is a Text User Interface (TUI) library for C applications. This document provides a comprehensive reference for the D-Flat API, including window classes, messages, attributes, and functions.

## License

D-Flat is public domain code. You may use it in your applications without restriction. Credit to Dr. Dobb's Journal as the original publisher is appreciated.

## Window Classes

Window classes define the behavior of windows. Each class has its own unique reaction to messages. Classes derive from other classes.

### Class Hierarchy

```
NORMAL (base window for all window classes)
├── APPLICATION (application window with menu)
├── MENUBAR (application's menu bar)
├── TEXTBOX (base window for listbox, editbox, etc.)
│   ├── LISTBOX (base window for menubar)
│   │   ├── POPDOWNMENU (popdown menu)
│   │   └── SPINBUTTON (spin button in dialog box)
│   ├── EDITBOX (editbox)
│   │   ├── COMBOBOX (combination editbox/listbox)
│   │   └── VALUEBOX (numeric input with optional range constraints)
│   ├── PICTUREBOX (text box for drawing lines)
│   ├── STATUSBAR (status bar at bottom of application window)
│   ├── TEXT (static text on dialog box)
│   ├── BUTTON (command button in dialog box)
│   ├── RADIOBUTTON (radio button on dialog box)
│   └── CHECKBOX (check box on dialog box)
└── DIALOG (dialog box, parent to editbox, button, listbox, etc.)
    ├── ERRORBOX (for displaying error message)
    ├── MESSAGEBOX (for displaying message)
    └── HELPBOX (help window)
```

### Class Descriptions

- **NORMAL**: Base window for all window classes
- **APPLICATION**: Application window with menu (derived from NORMAL)
- **TEXTBOX**: Textbox base window for listbox, editbox, etc. (derived from NORMAL)
- **LISTBOX**: Listbox base window for menubar (derived from TEXTBOX)
- **PICTUREBOX**: Picture box for drawing lines (derived from TEXTBOX)
- **EDITBOX**: Editbox (derived from TEXTBOX)
- **MENUBAR**: Application's menu bar (derived from NORMAL)
- **POPDOWNMENU**: Popdown menu (derived from LISTBOX)
- **BUTTON**: Command button in dialog box (derived from TEXTBOX)
- **SPINBUTTON**: Spin button in dialog box (derived from LISTBOX)
- **COMBOBOX**: Combination editbox/listbox (derived from EDITBOX). Its drop-down list sizes itself to the item count when opened (bounded by the screen) and is NOCLIP, so it draws over sibling controls and may extend past the dialog's edges, like a Windows combo box.
- **VALUEBOX**: Single-line numeric input with optional min/max/step/integer constraints (derived from EDITBOX)
- **DIALOG**: Dialog box, parent to editbox, button, listbox, etc. (derived from NORMAL)
- **ERRORBOX**: For displaying error message (derived from DIALOG)
- **MESSAGEBOX**: For displaying message (derived from DIALOG)
- **HELPBOX**: Help window (derived from DIALOG)
- **TEXT**: Static text on dialog box (derived from TEXTBOX)
- **RADIOBUTTON**: Radio button on dialog box (derived from TEXTBOX)
- **CHECKBOX**: Check box on dialog box (derived from TEXTBOX)
- **STATUSBAR**: Status bar at bottom of application window (derived from TEXTBOX)

## Window Attributes

Every window has an attribute word that defines some of its appearance and behavior. The following values are bitwise flags that OR together to make a window's attributes.

You can establish default attributes for a window's class, add additional attributes when you create the window, and use the `df_window_add_attrib`, `df_window_clear_attrib`, and `df_window_test_attrib` functions to change and test a window's attributes.

### Attribute Flags

- **SHADOW**: Has a shadow
- **MOVEABLE**: Can move the window with mouse or cursor
- **SIZEABLE**: Can resize the window with mouse or cursor
- **HASMENUBAR**: Has a menubar (application window)
- **VSCROLLBAR**: Has a vertical scroll bar
- **HSCROLLBAR**: Has a horizontal scroll bar
- **VISIBLE**: Is visible
- **SAVESELF**: Saves its own video memory. On `HIDE_WINDOW` the saved
  block is restored only if it is still valid — i.e. the window has not
  moved or been clipped differently, the text grid (`df_screen_get_width()` /
  `df_screen_get_height()`) has not been resized, and no other window has moved,
  resized, been shown or hidden over the saved area, or had cells
  written over the saved area by any window repaint or scroll since
  the buffer was captured (such changes free the buffer immediately
  via `df_window_invalidate_video_saves`, which is called from the `MOVE`/`SIZE`/
  `SHOW_WINDOW`/`HIDE_WINDOW` handlers and from every text-write path
  in `video.c`: `df_video_putch`, `df_video_puts`, `df_video_scroll_window`, `df_video_put_char`).
  If the buffer is stale (for example after an application window
  resize, or when a window underneath was repainted), it is
  discarded and the covered area is repainted from the underlying
  windows instead, so no artifacts are left behind.
- **HASTITLEBAR**: Has a title bar
- **CONTROLBOX**: Has a control box and control menu
- **MINMAXBOX**: Has a min/max box
- **NOCLIP**: Is not clipped to its parent's borders
- **READONLY**: Is a readonly textbox
- **MULTILINE**: Is a multiline editbox or listbox
- **HASBORDER**: Has a border
- **HASSTATUSBAR**: Has a statusbar (application window only)
- **NOMAXIMIZE**: Suppresses the maximize capability of MINMAXBOX (minimize-only windows)
- **NOMINIMIZE**: Suppresses the minimize capability of MINMAXBOX (maximize-only windows)

## Messages

A D-Flat program is message-driven. You initiate message processing with the `df_msg_init` function, create a window with the `df_window_create` function, and go into the message dispatching loop with the `df_msg_dispatch` function.

A window can have a window-processing function. When the user causes events to occur by pressing keys and using the mouse, D-Flat sends messages to the window's function. That function can send messages to itself and other windows with the `df_msg_send` and `df_msg_post` functions.

Windows are declared as members of a class. Every class has a default window-processing function. If you do not provide one for an instance of a window class, the default one receives messages for the window. Your custom window-processing function--if one exists--should chain to the default window-processing function for the class by calling the `df_window_default_wndproc` function.

### Message Processing Options

A window-processing function can do five things with a message:

1. Ignore it and let the D-Flat default processing occur
2. Suppress it by returning without chaining to the default window-processing function
3. Chain to the default window-processing function and then do some additional processing
4. Do some preliminary processing and then chain to the default window-processing function
5. Do all the processing of the message and then return without chaining to the default window-processing function

### Process Communication Messages

#### COMMAND

Send a command to a window

- **Sent**: To send command
- **P1**: Command code. Library IDs are the `enum commands` values in `commands.h`; application-defined IDs must be at or above `DF_FIRST_APP_COMMAND` (0x8000) and are declared locally by the application — do not add them to `commands.h`.
- **P2**: Additional data (command-dependent)
  - If command code is a menu selection, P2 is the position of the selection on the menu (1,2,...)
  - If command code is a dialog box control, P2 is ENTERFOCUS when command gets focus, LEAVEFOCUS when command loses focus, and 0 when user executes the control's command
- **Returns**: Nothing if sent by PostCommand, command-dependent value if sent by SendCommand

#### START

Start message processing (not used now)

- **Sent**:
- **P1**:
- **P2**:
- **Returns**:

#### STOP

Stop message processing

- **Sent**: By application window to NULL to stop message dispatch loop
- **P1**:
- **P2**:
- **Returns**:

#### Application Command IDs

`commands.h` lists only library-reserved command IDs. Applications declare their own IDs locally at or above `DF_FIRST_APP_COMMAND` (0x8000) — never add them to `commands.h`:

```c
enum { ID_BARCHART = DF_FIRST_APP_COMMAND };
```

C++ applications may equally use `enum class` or `constexpr int` constants; every API parameter involved (menu `ActionId`, `CTLWINDOW.command`, `COMMAND`'s p1) is a plain `int`, so no casts are needed.

**Caveat**: the `SELECTION` and `CONTROL` resource macros stringize the ID argument into the `help` field, which `df_help_display` uses as the `.hlp` topic name. Pass a bare identifier that matches the help topic (e.g. `ID_SAVE`), not a qualified name (`Cmd::Save`) or a cast expression, or F1 help lookups will silently miss.

### Window Management Messages

#### CREATE_WINDOW

Create a window

- **Sent**: By DFLAT to new window after window is created
- **P1**:
- **P2**:
- **Returns**:

#### SHOW_WINDOW

Show a window

- **Sent**: By the app to the window to display the window
- **P1**:
- **P2**:
- **Returns**:

#### HIDE_WINDOW

Hide a window

- **Sent**: By the app to the window to hide the window
- **P1**:
- **P2**:
- **Returns**:

#### CLOSE_WINDOW

Delete a window

- **Sent**: By the app to destroy a window
- **P1**:
- **P2**:
- **Returns**:

#### SETFOCUS

Set and clear the focus

- **Sent**: By D-Flat or the app to set or release the focus
- **P1**: true = set, false = release
- **P2**:
- **Returns**:

#### PAINT

Paint the window's data space

- **Sent**: To paint the client area of a window
- **P1**: Address of RECT relative to window (0/0 = upper left) to paint or 0 to paint entire client area
- **P2**: True to make non-focus window paint without clipping
- **Returns**:

#### BORDER

Paint the window's border

- **Sent**: To paint a window's border
- **P1**: Address of RECT relative to window (0/0 = upper left) to paint or 0 to paint entire border
- **P2**:
- **Returns**: false to suppress D-Flat title display (e.g., the window displays its own border)

#### TITLE

Display the window's title

- **Sent**: By D-Flat when it is about to display a window's title
- **P1**: Address of RECT relative to window (0/0 = upper left) to paint or 0 to paint entire title
- **P2**:
- **Returns**: false to suppress D-Flat title display (e.g., the window displays its own title)

#### MOVE

Move the window

- **Sent**: To move a window
- **P1**: New left coordinate
- **P2**: New upper coordinate
- **Returns**:

#### SIZE

Change the window's size

- **Sent**: To resize a window
- **P1**: New right coordinate
- **P2**: New lower coordinate
- **Returns**:

#### MAXIMIZE

Maximize the window

- **Sent**: To maximize a window within its parent's client area
- **P1**:
- **P2**:
- **Returns**:

#### MINIMIZE

Minimize the window

- **Sent**: To minimize a window to an icon
- **P1**:
- **P2**:
- **Returns**:

#### RESTORE

Restore the window

- **Sent**: To restore a window to its position and size prior to the maximize or minimize operation
- **P1**:
- **P2**:
- **Returns**:

#### INSIDE_WINDOW

Test x/y inside a window

- **Sent**: To test to see if coordinates are inside a window
- **P1**: x
- **P2**: y
- **Returns**: true or false

### Clock Messages

#### CLOCKTICK

The clock ticked

- **Sent**: Every second to a window that has captured the clock
- **P1**: Segment of time display string
- **P2**: Offset of time display string
- **Returns**:

#### CAPTURE_CLOCK

Capture clock into a window

- **Sent**: To capture the clock. To chain clock ticks, send this message to wnd->PrevClock when you receive the message
- **P1**:
- **P2**:
- **Returns**:

#### RELEASE_CLOCK

Release clock to the system

- **Sent**: To release the captured clock
- **P1**:
- **P2**:
- **Returns**:

### Keyboard and Screen Messages

#### KEYBOARD

Key was pressed

- **Sent**: When key is pressed. Sent to the window that has the focus
- **P1**: Keystroke
- **P2**: Shift key mask
- **Returns**:

#### CAPTURE_KEYBOARD

Capture keyboard into a window

- **Sent**: By window to itself to capture the keyboard regardless of focus
- **P1**:
- **P2**:
- **Returns**:

#### RELEASE_KEYBOARD

Release keyboard to system

- **Sent**: By window to itself to release the captured keyboard
- **P1**:
- **P2**:
- **Returns**:

#### KEYBOARD_CURSOR

Position the keyboard cursor

- **Sent**: To position the keyboard cursor
- **P1**: x (if sent by window, 0 = left client area)
- **P2**: y (if sent by window, 0 = top client area). If sent with NULL, x/y are relative to the screen
- **Returns**:

#### CURRENT_KEYBOARD_CURSOR

Read the cursor position

- **Sent**: To retrieve the cursor position
- **P1**: x (relative to the screen)
- **P2**: y (relative to the screen)
- **Returns**:

#### HIDE_CURSOR

Hide the keyboard cursor

- **Sent**: To hide the keyboard cursor
- **P1**:
- **P2**:
- **Returns**:

#### SHOW_CURSOR

Display the keyboard cursor

- **Sent**: To display the keyboard cursor
- **P1**: cursor shape hint — nonzero selects the insert-mode
  underline band, zero selects the overwrite-mode block (full cell).
  Edit boxes pass their insert-mode flag here.
- **P2**:
- **Returns**:

#### SAVE_CURSOR

Save the cursor's configuration

- **Sent**: To save the keyboard cursor's current configuration
- **P1**:
- **P2**:
- **Returns**:

#### RESTORE_CURSOR

Restore the saved cursor

- **Sent**: To restore a keyboard cursor's saved configuration
- **P1**:
- **P2**:
- **Returns**:

#### SHIFT_CHANGED

The shift status changed

- **Sent**: To in-focus window when the user presses or releases shift, alt, or ctrl key
- **P1**: Modifier key mask (platform modifier bits)
- **P2**:
- **Returns**:

### Mouse Messages

#### RESET_MOUSE

Reset the mouse

- **Sent**: To reset the mouse to the current screen configuration
- **P1**:
- **P2**:
- **Returns**:

#### MOUSE_TRAVEL

Set the mouse's travel

- **Sent**: To limit the mouse travel to a screen rectangle
- **P1**: Address of a RECT (NULL restores full-screen travel)
- **P2**:
- **Returns**:
- **Note**: While a travel rectangle is active, `df_mouse_get_position`
  (and therefore all mouse event coordinates) is clamped to it.
  Scrollbar thumb and text-selection drags use this to keep the
  pointer on their track; it does not move the visible cursor.

#### MOUSE_INSTALLED

Test for mouse installed

- **Sent**: To see if the mouse is installed
- **P1**:
- **P2**:
- **Returns**: true or false

#### RIGHT_BUTTON

Right button pressed

- **Sent**: To window when the user presses the right button (sent only when mouse cursor is within the window or the window has captured the mouse)
- **P1**: x
- **P2**: y
- **Returns**:

#### LEFT_BUTTON

Left button pressed

- **Sent**: To window when the user presses the left button (sent only when mouse cursor is within the window or the window has captured the mouse)
- **P1**: x
- **P2**: y
- **Returns**:

#### DOUBLE_CLICK

Left button double-clicked

- **Sent**: To window when the user double-clicks the left button (sent only when mouse cursor is within the window or the window has captured the mouse). A LEFT_BUTTON message will have preceded this one
- **P1**: x
- **P2**: y
- **Returns**:

#### MOUSE_MOVED

Mouse changed position

- **Sent**: To window when the mouse has moved (sent only when mouse cursor is within the window or the window has captured the mouse)
- **P1**: x
- **P2**: y
- **Returns**:

#### BUTTON_RELEASED

Mouse button released

- **Sent**: To the window that received the matching LEFT_BUTTON press when the button is released (paired delivery); if there was no tracked press, to the window under the release position. Mouse captures are honored
- **P1**: x
- **P2**: y
- **Returns**:

#### CLICK

Left button clicked (press and release inside the same window)

- **Sent**: Synthesized by the message system to the window that received the LEFT_BUTTON press, immediately after its BUTTON_RELEASED, when the release position is still inside that window's visible rectangle. This is the message controls should use to activate (buttons, checkboxes, radio buttons, titlebar boxes); LEFT_BUTTON is for press feedback only
- **P1**: x
- **P2**: y
- **Returns**:

#### CURRENT_MOUSE_CURSOR

Get mouse position

- **Sent**: To determine the current mouse position
- **P1**: Address of x
- **P2**: Address of y
- **Returns**: Mouse coordinates in x and y. If no mouse is installed, returns -1 in x and y

#### MOUSE_CURSOR

Set mouse position

- **Sent**: To set the current mouse position
- **P1**: x
- **P2**: y
- **Returns**:

#### SHOW_MOUSE

Make mouse cursor visible

- **Sent**: To display the mouse cursor
- **P1**:
- **P2**:
- **Returns**:

#### HIDE_MOUSE

Hide mouse cursor

- **Sent**: To hide the mouse cursor
- **P1**:
- **P2**:
- **Returns**:

#### WAITMOUSE

Wait until button released

- **Sent**: To wait until the user releases the mouse button
- **P1**:
- **P2**:
- **Returns**:

#### TESTMOUSE

Test any mouse button pressed

- **Sent**: To see if either mouse button is pressed
- **P1**:
- **P2**:
- **Returns**: true or false

#### CAPTURE_MOUSE

Capture mouse into a window

- **Sent**: By/to a window to capture all mouse activity regardless of whether it occurs inside this window
- **P1**:
- **P2**:
- **Returns**:

#### RELEASE_MOUSE

Release the mouse to system

- **Sent**: Release a captured mouse
- **P1**:
- **P2**:
- **Returns**:

### Text Box Messages

#### ADDTEXT

Add text to the text box

- **Sent**: To append a line of text to the text box
- **P1**: Address of null-terminated string without \n (textbox makes its own copy. string can go out of scope)
- **P2**:
- **Returns**:

#### DELETETEXT

Delete line of text from the text box

- **Sent**: To delete a line of text from the text box
- **P1**: Line number relative to zero
- **P2**:
- **Returns**:

#### INSERTTEXT

Insert line of text into the text box

- **Sent**: To insert a line of text into the text box
- **P1**: Address of null-terminated string without \n
- **P2**: Line number relative to zero that will follow new line
- **Returns**:

#### CLEARTEXT

Clear the text box

- **Sent**: Clear all text from the text box
- **P1**:
- **P2**:
- **Returns**:

#### SETTEXT

Set text buffer contents

- **Sent**: To set text buffer to caller's text
- **P1**: Address of text buffer (lines are terminated by \n without \0). Textbox makes its own copy. string can go out of scope
- **P2**: Length of text buffer
- **Returns**:

#### SCROLL

Vertical scroll of text box

- **Sent**: To scroll a text window vertically one line
- **P1**: true = scroll up, false = scroll down
- **P2**:
- **Returns**:

#### HORIZSCROLL

Horizontal scroll of text box

- **Sent**: To scroll a text window horizontally one column
- **P1**: true = scroll left, false = scroll right
- **P2**:
- **Returns**:

#### SCROLLPAGE

Vertical scroll of text box 1 page

- **Sent**: To scroll a text window vertically one page
- **P1**: true = scroll up, false = scroll down
- **P2**:
- **Returns**:

#### HORIZPAGE

Horizontal scroll of text box 1 page

- **Sent**: To scroll a text window horizontally one page
- **P1**: true = scroll left, false = scroll right
- **P2**:
- **Returns**:

#### SCROLLDOC

Document scroll of text box

- **Sent**: To scroll a text window to beginning/end of document
- **P1**: true = scroll to beginning, false = scroll to end
- **P2**:
- **Returns**:

#### MOUSE_SCROLL

Mouse wheel scroll

- **Sent**: Automatically to the window under the pointer when the mouse wheel (or horizontal wheel/tilt) moves. Deltas arrive as whole text lines (`DF_MOUSE_WHEEL_LINES` per platform notch, default 3); fractional remainders accumulate in the screen layer so high-resolution wheels still scroll smoothly.
- **P1**: Vertical line delta (+ = wheel down / scroll down)
- **P2**: Horizontal line delta (+ = wheel right / scroll right)
- **Returns**: TEXTBOX-derived controls (editbox, listbox, textbox) consume each line through the same SCROLL/HORIZSCROLL messages as the arrow keys and return true. A window that cannot scroll returns false, and `df_msg_send` then bubbles the message up the parent chain until a window handles it or the top is reached. Custom wndprocs that do not handle it should return false (the NORMAL base class already does) to let the event propagate.

### Edit Box Messages

#### GETTEXT

Get text from an edit box

- **Sent**: Get the line of text from a single-line editbox
- **P1**: Address of receiving buffer
- **P2**: Max length to copy
- **Returns**:

#### SETTEXTLENGTH

Set maximum text length in an edit box

- **Sent**: To set the maximum number of characters that an editbox may hold in its buffer
- **P1**: Maximum character count
- **P2**:
- **Returns**:

### Help Box Messages

#### DISPLAY_HELP

Display a help topic

- **Sent**: To a window to display the help topic named by P1 (same effect as calling `df_help_display`)
- **P1**: Address of the help topic name string
- **P2**:
- **Returns**:

### Application Window Messages

#### ADDSTATUS

Write text to the status bar

- **Sent**: To write to or clear status bar text area
- **P1**: Address of text (null-terminated string) or NULL to clear
- **P2**:
- **Returns**:

#### SCREEN_RESIZED

Screen size changed

- **Sent**: (posted) to the application window when the text grid dimensions change, e.g. when the OS window is resized. The application window refits itself and rebuilds its menu bar and status bar.
- **P1**: New screen width in cells
- **P2**: New screen height in cells
- **Returns**:

### List Box Messages

#### LB_SELECTION

List box selection

- **Sent**: Sent by list box to self and to parent (if parent is not a simple LISTBOX window) when user moves to an entry on the list box
- **P1**: Selection number: 0, 1, ...
- **P2**: If multi-line selection listbox, shift status mask. If not, true = selection was same as choice (e.g., mouse)
- **Returns**:

#### LB_CHOOSE

List box choice

- **Sent**: Sent to parent of list box when user chooses an item from the list box
- **P1**: Selection number: 0, 1, ...
- **P2**:
- **Returns**:

#### LB_CURRENTSELECTION

Return the current selection

- **Sent**: To get the current selection number (where the listbox cursor is positioned)
- **P1**:
- **P2**:
- **Returns**: Selection number: 0, 1, ..., or -1 if listbox is empty or no line is selected

#### LB_GETTEXT

Return the text of selection

- **Sent**: To get a copy of the text at a specified line
- **P1**: Address of string to receive copy of text
- **P2**: Line number: 0, 1, ...
- **Returns**:

#### LB_SETSELECTION

Sets the listbox selection

- **Sent**: To change where the listbox cursor points
- **P1**: Line number: 0, 1, ... (or -1 to turn off selections)
- **P2**:
- **Returns**:

### Picture Box Messages

#### DRAWVECTOR

Draws a vector

- **Sent**: To draw a vector in the window's client area
- **P1**: Address of RECT that describes the vector relative to the window's client area (either lf = rt [vertical vector] or tp = bt [horizontal vector])
- **P2**:
- **Returns**:

#### DRAWBOX

Draws a box

- **Sent**: To draw a box in the window's client area
- **P1**: Address of RECT that describes the box relative to the window's client area
- **P2**:
- **Returns**:

#### DRAWBAR

Draws a barchart bar

- **Sent**: To draw a bar in the window's client area
- **P1**: Address of RECT that describes the bar relative to the window's client area (either lf = rt [vertical vector] or tp = bt [horizontal vector])
- **P2**: One of these: SOLIDBAR, HEAVYBAR, CROSSBAR, LIGHTBAR (4 different bar textures)
- **Returns**:

## API Functions

### Message Processing

#### df_msg_init

```c
bool df_msg_init(void)
```

Call this function first to initialize message processing. Continue only if the function returns a true value. Otherwise, terminate the processing of your program. A false return occurs from a longjmp that is executed when D-Flat attempts to allocate memory that is not available.

#### df_window_create

```c
WINDOW df_window_create(CLASS Class, const char *ttl, int left, int top, int height, int width, void*extension, WINDOW parent, int (*wndproc)(struct window*, MESSAGE, PARAM, PARAM), int attrib)
```

This function creates a window. It returns the WINDOW handle that messages and functions use to identify the window. If you specify NULL for the parent, the APPLICATION window becomes the parent.

- **Class**: Class of this window
- **ttl**: Title or NULL
- **left, top**: Upper left coordinates
- **height, width**: Dimensions
- **extension**: Pointer to additional data
- **parent**: Parent of this window
- **wndproc**: Window processing function
- **attrib**: Window attribute

#### df_msg_post

```c
void df_msg_post(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
```

Post a message to a window. The window will receive the message in turn during the message-dispatching loop.

#### df_msg_send

```c
int df_msg_send(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
```

Send a message to a window. The window will receive the message immediately. Control returns to the sender after the window has processed the message. The window can return an integer value. This function can send system messages to NULL. System messages are ones that D-Flat processes without regard to a particular window.

#### df_msg_dispatch

```c
bool df_msg_dispatch(void)
```

The message dispatching loop. After opening the first window (usually the applications window), continue to call this function until it returns a false value.

#### df_msg_handshake

```c
void df_msg_handshake(void)
```

This function dispatches messages without allowing any keyboard or click events to pass through. You use it to allow the clock to run or the watch icon to move during a lengthy process without allowing anything to execute a command that might interfere with what your program is doing.

#### df_window_default_wndproc

```c
int df_window_default_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
```

Call this from a window-processing function to chain to the default window-processing function for the window's class.

#### df_window_base_wndproc

```c
int df_window_base_wndproc(CLASS Class, WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
```

Call this from the window-processing function of a derived window class to chain to the window-processing function of the base window's class.

### Window Geometry

#### df_window_height

```c
int df_window_height(WINDOW wnd)
```

#### df_window_width

```c
int df_window_width(WINDOW wnd)
```

These functions return the window's height and width.

#### df_window_client_width

```c
int df_window_client_width(WINDOW wnd)
```

#### df_window_client_height

```c
int df_window_client_height(WINDOW wnd)
```

These functions return the height and width of the window's client area.

#### df_window_top

```c
int df_window_top(WINDOW wnd)
```

#### df_window_bottom

```c
int df_window_bottom(WINDOW wnd)
```

#### df_window_left

```c
int df_window_left(WINDOW wnd)
```

#### df_window_right

```c
int df_window_right(WINDOW wnd)
```

These functions return the screen coordinates of the four corners of the window.

#### df_window_client_top

```c
int df_window_client_top(WINDOW wnd)
```

#### df_window_client_bottom

```c
int df_window_client_bottom(WINDOW wnd)
```

#### df_window_client_left

```c
int df_window_client_left(WINDOW wnd)
```

#### df_window_client_right

```c
int df_window_client_right(WINDOW wnd)
```

These functions return the screen coordinates of the four corners of the window's client area.

#### df_window_top_border_adj

```c
int df_window_top_border_adj(WINDOW wnd)
```

Returns the value to add to a y coordinate of the window's client area to make it relative to the window top.

#### df_window_border_adj

```c
int df_window_border_adj(WINDOW wnd)
```

Returns the value to add to an x coordinate relative to the window's client area to make it relative to the window's left edge.

### Window Navigation

#### df_window_parent

```c
WINDOW df_window_parent(WINDOW wnd)
```

Returns the parent of the window or NULL if the window has no parent.

#### df_window_first_child

```c
WINDOW df_window_first_child(WINDOW wnd)
```

Returns the first child window that wnd is a parent of or NULL if wnd has no children.

#### df_window_last_child

```c
WINDOW df_window_last_child(WINDOW wnd)
```

Returns the last child window that wnd is a parent of or NULL if wnd has no children.

#### df_window_next_sibling

```c
WINDOW df_window_next_sibling(WINDOW wnd)
```

Returns the next adjacent sibling window of wnd or NULL if wnd has no siblings.

#### df_window_prev_sibling

```c
WINDOW df_window_prev_sibling(WINDOW wnd)
```

Returns the previous adjacent sibling window of wnd or NULL if wnd has no siblings.

### Window Attributes

#### df_window_title

```c
char *df_window_title(WINDOW wnd)
```

Returns the address of a window's title, or NULL if the window has no title.

#### df_window_add_title

```c
void df_window_add_title(WINDOW wnd, const char *title)
```

Adds or changes the title to an existing window.

#### df_window_class

```c
CLASS df_window_class(WINDOW wnd)
```

Returns the class of the window.

#### df_window_attrib

```c
int df_window_attrib(WINDOW wnd)
```

Returns the attribute word of a window.

#### df_window_add_attrib

```c
void df_window_add_attrib(WINDOW wnd, int attrib)
```

Adds one or more attributes to a window. OR the attribute values together.

#### df_window_clear_attrib

```c
void df_window_clear_attrib(WINDOW wnd, int attrib)
```

Clears one or more attributes from a window. OR the attribute values together.

#### df_window_test_attrib

```c
int df_window_test_attrib(WINDOW wnd, int attrib)
```

Tests one or more attributes in a window. Returns true if any of them are set. OR the attribute values together.

#### df_window_is_visible

```c
bool df_window_is_visible(WINDOW wnd)
```

Returns true if the window is visible.

### Text Box Functions

#### df_window_text

```c
char *df_window_text(WINDOW wnd)
```

Returns the address of the text buffer for a TEXTBOX or derived window class.

#### df_window_text_line_count

```c
int df_window_text_line_count(WINDOW wnd)
```

Returns the number of text lines in a TEXTBOX or derived window class.

#### df_window_text_line

```c
char *df_window_text_line(WINDOW wnd, int line)
```

Returns the address of a specified line of text (0, 1, ...) in a TEXTBOX or derived class.

#### df_window_set_protected

```c
void df_window_set_protected(WINDOW wnd)
```

Protects a TEXTBOX or control derived from a TEXT from having its data displayed. Displays * for each displayable character. Typically used for EDITBOX controls used for password input.

### Menu Functions

#### df_menu_is_active

```c
bool df_menu_is_active(MBAR *mnu, int command)
```

Returns true if the command (commands.h) on the menu is active (enabled).

#### df_menu_get_command_text

```c
char *df_menu_get_command_text(MBAR*mn, int cmd)
```

Returns the address of a menu command's title text.

#### df_menu_is_cascaded

```c
bool df_menu_is_cascaded(MBAR *mnu, int cmd)
```

Returns true if the command on the menu is a cascaded (submenu) command.

#### df_menu_activate

```c
void df_menu_activate(MBAR *mnu, int command)
```

#### df_menu_deactivate

```c
void df_menu_deactivate(MBAR *mnu, int command)
```

Activate (enable) or deactivate (disable) a command (commands.h) on a menu.

#### df_menu_get_toggle

```c
bool df_menu_get_toggle(MBAR *mnu, int command)
```

#### df_menu_set_toggle

```c
void df_menu_set_toggle(MBAR *mnu, int command)
```

#### df_menu_clear_toggle

```c
void df_menu_clear_toggle(MBAR *mnu, int command)
```

#### df_menu_invert_toggle

```c
void df_menu_invert_toggle(MBAR *mnu, int command)
```

Some menu commands are toggles rather than executors of processes. Examples are the Insert and Word wrap commands on the Options menu. These functions get, set, clear, and invert the toggle setting for a specified command on a specified menu.

### List Box Functions

#### df_listbox_item_selected

```c
bool df_listbox_item_selected(WINDOW wnd, int line)
```

This function returns true if the specified item (0, 1, ...) on a multiple-line selection listbox is selected.

### Dialog Box Functions

#### df_dial_dialog

```c
bool df_dial_dialog(WINDOW wnd, DBOX *db, bool Modal, int (*wndproc)(struct window *, MESSAGE, PARAM, PARAM))
```

This function executes a dialog box. If it is a modal dialog box, the function does not return until the user completes the dialog box. The return value will be true if the user has selected OK and false if the user has selected Cancel on the dialog box. If the dialog box is modeless, the function returns immediately, and the user can select other things from the screen while the dialog box is still active.

- **wnd**: Parent window of the dialog box
- **db**: Address of dialog box definition array
- **Modal**: true if it is a modal dialog box
- **wndproc**: The window processing function or NULL

#### df_dial_control_window

```c
WINDOW df_dial_control_window(const DBOX *db, int cmd)
```

This function returns the WINDOW handle of the control specified by the cmd parameter.

### File Dialog Functions

The file dialogs are modernized for contemporary filesystems: they impose no 8.3 or arbitrary filename/path length limits (buffers are MAXPATH), the dialog tracks its own current directory instead of calling chdir(), and the result is a full normalized path. The dialog is a fixed 78x23 cells and contains a "Name" edit box, an editable "Look in" directory box, a "Files of type" filter combo box, side-by-side file and directory lists with automatic scrollbars, and OK/Cancel/Help buttons on the bottom row. Validation and error conditions (missing directory, wildcards in a file name, unreadable directory, etc.) are reported with a modal error box. Long paths scroll horizontally in the edit boxes; long names scroll in the lists.

#### df_file_dialog

```c
bool df_file_dialog(const FILEDLGOPTS *opts)
```

Generalized file dialog. Fill a FILEDLGOPTS structure:

```c
typedef struct {
    const char *Title;      /* dialog title; NULL -> "Open File"/"Save As" */
    const char *FileSpec;   /* initial directory + file filter */
    const char **Filters;   /* "Files of type" list; NULL -> { "*.*" } */
    const char *Suggest;    /* suggested file name (save mode); a
                               directory part also sets the start dir */
    bool SaveMode;          /* false: open, true: save-as */
    char *Result;           /* out: absolute path, ResultLen bytes */
    size_t ResultLen;
} FILEDLGOPTS;
```

Returns true on OK with Result holding the full path, false on Cancel.

File-name patterns are DOS-style wildcards ('*' any sequence, '?'
one character, case-insensitive). A pattern may contain
';'-separated alternatives — a file matching ANY alternative is
listed, e.g. `"*.txt;*.md;*.log"`. Spaces adjacent to the
separators are ignored. Both `FileSpec`'s filter part and every
`Filters` entry accept this syntax.

#### df_path_normalize

```c
void df_path_normalize(char *path)
```

Canonicalizes a path in place: collapses separator runs, resolves "." and ".." components, strips the trailing separator (except at a root), and emits native separators. On Windows handles "X:" drive prefixes and "\\\\server\\share" UNC anchors. Both '/' and '\\' are accepted as input separators on all platforms. The buffer must hold at least MAXPATH+1 bytes.

#### df_path_is_absolute

```c
bool df_path_is_absolute(const char *path)
```

Returns true for absolute paths: leading '/' or '\\' on all platforms, plus "X:"/"X:\\" drive forms on Windows.

#### df_path_join

```c
void df_path_join(char *out, size_t outsz, const char*dir, const char *name)
```

Joins dir and name into out. If name is itself absolute it is copied verbatim.

#### df_path_resolve

```c
bool df_path_resolve(const char *curdir, const char*text, char *out, size_t outsz)
```

Resolves a typed path or list entry ("..", "/", "X:", subdirectory name) against curdir into a normalized absolute path in out. Relative text is joined to curdir first. Returns false for empty input.

#### df_path_is_root

```c
bool df_path_is_root(const char *path)
```

Returns true if path is a filesystem root: "/" on POSIX, "X:\\"/"X:" or a "\\\\server\\share" UNC root on Windows.

#### df_path_split_spec

```c
void df_path_split_spec(const char *fspec, char*dirpart, size_t dirlen, const char **pattern)
```

Splits a file spec into its directory part (copied to dirpart) and the file-name pattern (returned as a pointer into fspec). A spec without a separator yields dirpart "." and the whole spec as pattern.

### Message Box Functions

#### df_msgbox_show

```c
bool df_msgbox_show(char *title, char*message)
```

#### df_msgbox_cancel

```c
bool df_msgbox_cancel(WINDOW wnd, char *message)
```

#### df_msgbox_error

```c
bool df_msgbox_error(char *message)
```

#### df_msgbox_test_error

```c
bool df_msgbox_test_error(char *message)
```

#### df_msgbox_yes_no

```c
bool df_msgbox_yes_no(char *question)
```

#### df_msgbox_momentary

```c
WINDOW df_msgbox_momentary(char *message)
```

These functions display generic message boxes. The message text is one null-terminated string with newlines (\n) to indicate where lines are to be broken. The size of the boxes adjusts to the width of the longest line and the number of lines of text. A message may have no more lines of text than will fit into the largest window that the screen can display. You must account for the window's border's and the presence at the bottom of one or more command buttons.

- **df_msgbox_show**: Displays a message in a window with a title provided by the caller. The window contains the message and an OK command button.
- **df_msgbox_cancel**: Displays a message in a window with a "Wait..." title. The window contains the message and a Cancel command button. If the user presses the Cancel button before the program closes the window, the COMMAND, ID_CANCEL message is sent to the parent window.
- **df_msgbox_error**: Displays the message in an error box window with an OK command button.
- **df_msgbox_test_error**: An error message with OK and Cancel command buttons. Returns true if the user selects OK or presses Enter and false if the user selects Cancel or presses Esc.
- **df_msgbox_yes_no**: Displays the message with Yes and No command buttons. Returns true if the user selects Yes or presses Enter and false if the user selects No or presses Esc.
- **df_msgbox_momentary**: Displays a message box and returns its WINDOW handle. The caller must close the window. The purpose of this function is to allow you to display a message while some time consuming process is underway and then erase the message after the process is done but without any action required from the user.

#### df_msgbox_input

```c
bool df_msgbox_input(WINDOW wnd, char *ttl, char*msg, char *text, int len, int wd)
```

This function executes a generic one-line user input dialog box.

- **wnd**: Parent window of the dialog box
- **ttl**: Title string for the dialog box
- **msg**: Prompting text message
- **text**: String that will receive the user's input
- **len**: Length of the input string not including the null terminator
- **wd**: Width of the string display. If 0, the function computes a width based on the len parameter

Returns true if the user chooses the OK command button and false if the user selects Cancel.

#### df_slidebox_open

```c
WINDOW df_slidebox_open(int len, char *ttl, char*msg)
```

This function displays a dialog box with the specified title and message, a slider bar of the specified length, and a Cancel button. The slider bar displays a percent value.

You use the slider box to display feedback to the user when the program is doing a time-consuming task, such as printing a file. Periodically, through your process, you send a PAINT message to the window handle that the SliderBox function returns. The second parameter is the new percent value. When you have sent 100, the slider dialog box closes itself. If the user chooses the Cancel command on the dialog box, your next PAINT message returns false. Otherwise it returns true.

### Dialog Control Functions

#### df_radio_setting

```c
bool df_radio_setting(DBOX *db, int cmd)
```

This function returns true if the specified command on the specified dialog box is a pressed radio button.

#### df_dial_enable_button

```c
void df_dial_enable_button(DBOX *db, int cmd)
```

This function enables a command button on a dialog box. Command buttons are initially enabled when the dialog box is first opened.

#### df_dial_disable_button

```c
void df_dial_disable_button(DBOX *db, int cmd)
```

This function disables a command button on a dialog box. Command buttons are initially enabled when the dialog box is first opened. A disabled button is drawn dimmed, does not animate when pressed, cannot be activated by mouse or keyboard, and is skipped by dialog focus navigation (Tab/Shift-Tab) and cannot take focus by click. The change takes effect immediately.

#### df_dial_is_control_on

```c
bool df_dial_is_control_on(DBOX *db, int cmd, int Class)
```

Returns true if the specified control on the dialog box is on/enabled. Pass the control's class (`BUTTON`, `CHECKBOX`, etc.) as `Class`. For a `BUTTON` this reports the enabled state; for a `CHECKBOX` it reports the checked state. Returns false if the command does not identify a control of that class.

#### df_radio_push

```c
void df_radio_push(DBOX *db, int cmd)
```

This function presses the specified radio button command on the specified dialog box.

#### df_dial_put_text

```c
void df_dial_put_text(WINDOW wnd, int cmd, char *text)
```

This function appends a line of text to a TEXT, TEXTBOX, EDITBOX, VALUEBOX, LISTBOX, SPINBUTTON, or COMBOBOX control window in a dialog box.

- **wnd**: WINDOW handle of the dialog box
- **cmd**: Command associated with the control item
- **text**: Text to be added. The control window makes its own copy of the text, so the caller's copy can go out of scope. If the control window is a COMBOBOX, TEXTBOX, or EDITBOX window, you must send a PAINT message to the control window so that the new text will display.

You must call this function while the dialog box is active. That means that if the dialog box is modal, you must call this function from within a custom window processing function that you supply when you call DialogBox.

#### df_combobox_put_list_text

```c
void df_combobox_put_list_text(WINDOW wnd, int cmd, char *text)
```

This function appends a line of text to the LISTBOX of a COMBOBOX control window in a dialog box.

- **wnd**: WINDOW handle of the dialog box
- **cmd**: Command associated with the combo box
- **text**: Text to be added. The control window makes its own copy of the text, so the caller's copy can go out of scope.

You must call this function while the dialog box is active.

#### df_dial_get_text

```c
void df_dial_get_text(WINDOW wnd, int cmd, char *text, int length)
```

This function copies the text from a TEXT, TEXTBOX, COMBOBOX, EDITBOX, or VALUEBOX control window in a dialog box.

- **wnd**: WINDOW handle of the dialog box
- **cmd**: Command associated with the control item
- **text**: Caller's buffer where the text will be copied
- **length**: Maximum number of characters to copy

You must call this function while the dialog box is active.

#### df_dial_get_list_text

```c
void df_dial_get_list_text(WINDOW wnd, char *text, int cmd)
```

This function copies the text of the currently selected item in a LISTBOX control window in a dialog box.

- **wnd**: WINDOW handle of the dialog box
- **text**: Caller's buffer where the text will be copied
- **cmd**: Command associated with the list box

You must call this function while the dialog box is active.

#### df_valuebox_set_range

```c
void df_valuebox_set_range(WINDOW wnd, const VALUERANGE *range)
```

Sets the numeric constraints of a VALUEBOX window. The window keeps its own copy of the range; pass NULL to remove the constraints. With a range set, printable input is filtered to numeric characters, the Up/Down keys step by `Step`, PgUp/PgDn jump to `Max`/`Min`, and values are clamped to `[Min, Max]`.

- **wnd**: VALUEBOX window handle
- **range**: Pointer to a `VALUERANGE` (`Min`, `Max`, `Step`, `Integer`), or NULL

#### df_valuebox_get_range

```c
const VALUERANGE *df_valuebox_get_range(WINDOW wnd)
```

Returns the VALUEBOX window's constraints, or NULL if none are set.

#### df_valuebox_set_window_value

```c
void df_valuebox_set_window_value(WINDOW wnd, double value)
```

Displays `value` in a VALUEBOX window, clamped to its range if one is set.

#### df_valuebox_get_window_value

```c
bool df_valuebox_get_window_value(WINDOW wnd, double *out)
```

Parses the VALUEBOX window's text as a number into `*out`. Returns false if the text is not a well-formed number.

#### df_dial_put_range

```c
void df_dial_put_range(WINDOW wnd, int cmd, const VALUERANGE *range)
```

Sets the numeric constraints of a VALUEBOX control in a dialog box. See SetValueRange.

#### df_dial_get_range

```c
bool df_dial_get_range(WINDOW wnd, int cmd, VALUERANGE *range)
```

Copies the constraints of a VALUEBOX control into `*range`. Returns false if the control has no range.

#### df_dial_put_value

```c
bool df_dial_put_value(WINDOW wnd, int cmd, double value)
```

Sets the numeric value of a VALUEBOX control, clamped to its range if one is set. Returns false if the command does not identify a VALUEBOX control.

#### df_dial_get_value

```c
bool df_dial_get_value(WINDOW wnd, int cmd, double *out)
```

Reads the numeric value of a VALUEBOX control. Returns false if the control is missing or its text is not a well-formed number.

#### df_dial_check_value

```c
bool df_dial_check_value(WINDOW wnd, int cmd)
```

Validates a VALUEBOX control's text when the user accepts the dialog. Returns true only for a well-formed in-range value; bad input or an out-of-range value displays an error message, refocuses the control (clamping the display into range), and returns false.

#### df_dial_editbox_text

```c
char *df_dial_editbox_text(DBOX *db, int cmd)
```

This function returns a pointer to the text associated with an editbox control in a dialog box. You can call it after the dialog box has completed processing. The buffer is on the heap. Do not free it. The dialog owns the buffer — pass NULL text to `df_dial_set_text` to release it.

#### df_dial_get_text_string

```c
char *df_dial_get_text_string(DBOX *db, int cmd, CLASS Class)
```

This function returns a pointer to the text associated with a control in a dialog box. Pass the control's class (`EDITBOX`, `COMBOBOX`, `VALUEBOX`, `TEXT`, `TEXTBOX`, etc.) as `Class`. You can call it after the dialog box has completed processing. For non-TEXT controls the buffer is on the heap — do not free it; the dialog owns it. For TEXT controls the pointer is the caller-supplied string stored by `df_dial_set_text`, so it must remain valid while the dialog is in use.

For EDITBOX controls the `df_dial_editbox_text` convenience inline is equivalent to `df_dial_get_text_string(db, cmd, EDITBOX)`.

#### df_dial_set_text

```c
void df_dial_set_text(DBOX *db, int cmd, char *text, CLASS Class)
```

This function sets the text of a control in a dialog box. Pass the control's class as `Class`. You can call this function before or while the dialog box is open.

For TEXT controls the pointer is stored as-is — the text must remain valid while the dialog is in use. For all other classes the dialog makes its own heap copy, so your text can go out of scope. Pass NULL to clear the control's text.

#### df_dial_set_check_box

```c
void df_dial_set_check_box(DBOX *db, int cmd)
```

#### df_dial_clear_check_box

```c
void df_dial_clear_check_box(DBOX *db, int cmd)
```

#### df_checkbox_setting

```c
bool df_checkbox_setting(DBOX *db, int cmd)
```

These functions set, clear, and test the setting of a specified check box control item on a dialog box. Use `df_dial_is_control_on(db, cmd, CHECKBOX)` to test whether a check box is checked.

#### df_window_add_title

```c
void df_window_add_title(WINDOW wnd, const char *ttl)
```

This function changes a window's title. For a dialog box, pass the dialog's window handle.

### Help System Functions

#### df_help_load

```c
void df_help_load(char *apname)
```

This function loads the help file. The apname parameter points to the helpfile name without the .hlp extension. Call this function at the beginning of an application program or to change the help file midstream.

#### df_help_display

```c
bool df_help_display(WINDOW wnd, char *Help)
```

Display the help window identified by the Help parameter. See the comments in `examples/memopad/memopad.txt` for the format of a help database. You can get the same effect by sending the DISPLAY_HELP message with a pointer to the Help string as the first parameter after the message id.

#### df_help_comment

```c
char *df_help_comment(char*Help)
```

Retrieve a pointer to the comment text associated with the specified Help parameter.

#### df_help_unload

```c
void df_help_unload(void)
```

Call this function at the end of a D-Flat application to free the memory used by a help file.

### Search and Replace Functions

#### df_search_text

```c
void df_search_text(WINDOW wnd)
```

Opens a dialog box for the user to enter a search string. Searches the wnd TEXTBOX for a match on the string.

#### df_search_replace

```c
void df_search_replace(WINDOW wnd)
```

Opens a dialog box for the user to enter search and replacement strings. Searches the wnd TEXTBOX for a match on the string and replaces it if found. The dialog box includes an option to replace all matches.

#### df_search_next

```c
void df_search_next(WINDOW wnd)
```

Assumes that a previous SearchText call has found a match. Searches for the next match of the same string in the specified EDITBOX window.

### Utility Functions

#### df_textbox_write_line

```c
void df_textbox_write_line(WINDOW wnd, RECT *rcc, int y, bool reverse)
```

This function displays a text line from a TEXTBOX or derived window class. The text has already been added to the window with ADDTEXT, etc. The y parameter specifies which line (0, 1, ...) relative to the window's text buffer to display. If the specified line is not in view, the function does nothing. If the reverse parameter is true, the text is displayed in reverse video.

### Clipboard Functions

All text clipboard operations go through the native operating system clipboard (via the platform layer), so D-Flat applications exchange text seamlessly with other applications. There is no internal clipboard buffer and no limit on clipboard size. Text is converted between D-Flat's 8-bit CP437 representation and the clipboard's UTF-8 encoding automatically; characters with no CP437 equivalent appear as '?' when pasted. In headless builds (no platform window) all clipboard operations safely do nothing.

#### df_clipboard_copy_text

```c
void df_clipboard_copy_text(const char *text)
```

Copies a NUL-terminated CP437 string to the operating system clipboard, replacing its previous contents.

#### df_clipboard_copy

```c
void df_clipboard_copy(WINDOW wnd)
```

Copies the currently marked text block of an EDITBOX window (the block defined by BlkBegLine/BlkBegCol through BlkEndLine/BlkEndCol) to the operating system clipboard. Does nothing if no block is marked.

#### df_clipboard_paste

```c
bool df_clipboard_paste(WINDOW wnd)
```

Reads text from the operating system clipboard, converts it to CP437 (normalizing CRLF to LF), and inserts it into the window's text at the cursor position. Returns true if text was inserted, false if the clipboard is empty, unavailable, or the insertion failed.

#### df_clipboard_paste_text

```c
bool df_clipboard_paste_text(WINDOW wnd, char *SaveTo, unsigned len)
```

Inserts len bytes of SaveTo into the window's text at the cursor position, subject to the window's MaxTextLength limit. Also used internally for undo. Returns true on success.

#### df_clipboard_has_text

```c
bool df_clipboard_has_text(void)
```

Returns true if the operating system clipboard currently contains text, false otherwise (including in headless builds). Useful for enabling/disabling Paste menu items.

### Memory Management Functions

Library code must allocate through these functions rather than calling malloc/calloc/realloc directly. On out-of-memory they display the "Out of Memory" dialog and exit the process.

#### df_malloc

```c
void *df_malloc(size_t size)
```

Allocates size bytes, exiting on failure.

#### df_calloc

```c
void *df_calloc(size_t count, size_t size)
```

Allocates count*size zeroed bytes, exiting on failure.

#### df_realloc

```c
void *df_realloc(void*block, size_t size)
```

Resizes an allocation, exiting on failure.

#### df_grow_buf

```c
void *df_grow_buf(void **buf, size_t*cap, size_t need)
```

Grows a caller-owned scratch buffer to at least need bytes, doubling capacity geometrically. Also shrinks oversized buffers when demand drops below 1/8 of a capacity over 64KB, so one-off spikes do not pin memory. Returns the buffer pointer, or NULL on allocation failure (the old block remains valid).

### Display Zoom Functions

Integer display zoom scales the rendered cell size and resizes the OS window to match, keeping the visible cell count (`cols × rows`) constant — zoom 2 doubles the pixel framebuffer rather than showing fewer cells. The underlying text grid is unchanged; only rendering scale and window size are affected. Valid range is 1–16.

#### df_screen_get_zoom

```c
int df_screen_get_zoom(void)
```

Returns the current display zoom factor (1 when unset).

#### df_screen_set_zoom

```c
bool df_screen_set_zoom(int z)
```

Sets the display zoom to z (1–16). On success the window is resized so the same grid still fits and true is returned; false for out-of-range values or before the video layer is initialized.

### Palette Functions

The 16-entry VGA palette maps the color indices used by window attributes and text cells to RGB values. Entries 8–15 are the bright variants of 0–7.

#### df_screen_set_palette_color

```c
void df_screen_set_palette_color(int idx, uint8_t r, uint8_t g, uint8_t b)
```

Sets palette entry idx (0–15) to the RGB color (r, g, b), each 0–255. Out-of-range indices are ignored. Takes effect on the next rendered frame.

### Display Size Functions

The text grid dimensions (cols × rows) follow the OS window size; the framework persists them in the application config (`CellsX`/`CellsY`) and restores them on startup, clamped to the 80×25 minimum. The grid size — and all other saved options — is written automatically when the application window closes; Options → Save options still works for mid-session checkpoints. Apps that manage their own configuration opt out with `df_app_state()->save_config_on_exit = false` (or `dfApplication::SetConfigSaveOnExit(false)` in DFWrap).

#### df_screen_set_cell_size

```c
bool df_screen_set_cell_size(int cols, int rows)
```

Sets the text grid to cols × rows cells and resizes the OS window so the cells fit (at the current zoom). Values below 80×25 are clamped up; if the window manager grants less than requested, the resulting resize derives the final grid size. true on success; false for non-positive or out-of-range values or before the video layer is initialized. The current grid size is available via the `df_screen_get_width()`/`df_screen_get_height()`.

### Window Chrome Functions

The application window is framed by the native OS window, so its title bar, sizing border, caption buttons and taskbar presence are real OS decorations rather than D-Flat-drawn ones. The Options → Display dialog controls them:

- **~Title** — OS caption (title bar plus the minimize/maximize/close buttons, which live in the caption)
- **~Border** — OS sizing border / thick frame (edge-drag resizing)
- **~Resizable** — interactive window resizing at all (unchecking pins the OS window to its current pixel size and hides the sizing affordances the platform supports)

The settings persist in the `[Display]` ini section (`Title`, `Border`, `Resizable`). They only affect the OS-framed application window; document windows, dialogs and menus are internal D-Flat windows and are unaffected.

Platform granularity differs: Windows and macOS honor each element independently (a window can have a sizing border without a title bar, or vice versa); X11 expresses them as best-effort window-manager hints; Wayland compositors decide decorations themselves, so partial masks fall back to the default frame.

#### df_screen_set_window_chrome

```c
void df_screen_set_window_chrome(unsigned decor)
```

Applies the full native window chrome mask. `decor` is a combination of the `DF_DECOR_*` bits (`DF_DECOR_FRAME`, `DF_DECOR_TITLE`, `DF_DECOR_MINIMIZE`, `DF_DECOR_MAXIMIZE`, `DF_DECOR_CLOSE`, `DF_DECOR_TASKBAR`; `DF_DECOR_ALL` = all bits). No-op in headless builds or before `df_screen_init`. The Options → Display dialog drives this through `cfg`; call it directly only to override the dialog state.

#### df_screen_set_window_resizable

```c
void df_screen_set_window_resizable(bool resizable)
```

Locks (`false`) or unlocks (`true`) interactive OS window resizing by pinning the window's minimum and maximum size to its current pixel dimensions. Unlocking restores the minimum one-cell grid (zoom-aware) and clears the maximum. No-op headless or before `df_screen_init`.

#### df_screen_set_drop_callback

```c
void df_screen_set_drop_callback(void (*callback)(const char *path))
```

Registers a callback invoked once per file dropped onto the OS window via native drag-and-drop (XDnD on X11, `WM_DROPFILES` on Windows, `NSDragging` on macOS). The argument is the dropped file's absolute path; multiple files in one drop invoke it once per file. `df_screen_init` already creates the window with `DF_WINDOW_ALLOW_DND` and enables the drop/drag event flags, so only the callback needs registering. Pass `NULL` to disable. No-op headless or before `df_screen_init`.

## INI File Functions

D-Flat includes a small INI-file parser (`include/ini.h`, `src/ini.c`) used for application configuration. An `df_ini` document is an ordered list of sections, each an ordered list of `name=value` properties. Section and property names compare case-insensitively.

#### df_ini_create

```c
df_ini *df_ini_create(void)
```

Creates an empty document containing only the global (unnamed) section.

#### df_ini_load

```c
df_ini *df_ini_load(const char *data)
```

Parses a NUL-terminated INI document string and returns a new `df_ini`. `;` starts a comment. Returns an empty document for NULL or unparseable input.

#### df_ini_save

```c
int df_ini_save(const df_ini *ini, char *data, int size)
```

Serializes the document. With `data == NULL` returns the required buffer size including the NUL terminator; otherwise writes at most `size` bytes and returns the total length that would have been written.

#### df_ini_destroy

```c
void df_ini_destroy(df_ini *ini)
```

Frees the document and all strings it owns. Safe on NULL.

#### df_ini_section_count

```c
int df_ini_section_count(const df_ini *ini)
```

#### df_ini_section_name

```c
const char *df_ini_section_name(const df_ini *ini, int section)
```

Return the number of sections and a section's name. Section 0 is the global section (`DF_INI_GLOBAL_SECTION`).

#### df_ini_property_count

```c
int df_ini_property_count(const df_ini *ini, int section)
```

#### df_ini_property_name

```c
const char *df_ini_property_name(const df_ini *ini, int section, int property)
```

#### df_ini_property_value

```c
const char *df_ini_property_value(const df_ini *ini, int section, int property)
```

Return the number of properties in a section and a property's name/value by index.

#### df_ini_find_section

```c
int df_ini_find_section(const df_ini *ini, const char *name, int name_length)
```

#### df_ini_find_property

```c
int df_ini_find_property(const df_ini *ini, int section, const char *name, int name_length)
```

Find a section or property by name (case-insensitive). `name_length <= 0` means NUL-terminated. Return the index, or `DF_INI_NOT_FOUND`.

#### df_ini_section_add

```c
int df_ini_section_add(df_ini *ini, const char *name, int length)
```

#### df_ini_property_add

```c
void df_ini_property_add(df_ini *ini, int section, const char *name, int name_length, const char *value, int value_length)
```

Append a section or property. Length parameters `<= 0` mean NUL-terminated. `df_ini_section_add` returns the new section index.

#### df_ini_section_remove

```c
void df_ini_section_remove(df_ini *ini, int section)
```

#### df_ini_property_remove

```c
void df_ini_property_remove(df_ini *ini, int section, int property)
```

Remove a section (and its properties) or a single property. Indices of later entries shift down.

#### df_ini_section_name_set

```c
void df_ini_section_name_set(df_ini *ini, int section, const char *name, int length)
```

#### df_ini_property_name_set

```c
void df_ini_property_name_set(df_ini *ini, int section, int property, const char *name, int length)
```

#### df_ini_property_value_set

```c
void df_ini_property_value_set(df_ini *ini, int section, int property, const char *value, int length)
```

Rename a section/property or set a property's value.

## Creating Help Files

D-Flat uses compressed help files with Huffman compression. The help system uses an adaptation of the Huffman compression programs from the Dr. Dobb's Journal C Programming Column of early 1991.

### Help File Creation Process

To create a help file for your application:

1. Create a text file with your help content (e.g., `appname.txt`)
2. Compress the text file to a help file (the `huffc` and `fixhelp`
   tools build into `build/<platform>/`):

   ```bash
   ./build/linux/huffc appname.txt appname.hlp   # or build/windows/huffc.exe
   ./build/linux/fixhelp appname
   ```

3. Both programs must be run for the help system to work properly

### Important Notes

- The .txt source stays compatible — you can always rebuild the .hlp file with huffc and fixhelp
- The help file format is documented in `examples/memopad/memopad.txt`

### Loading Help Files

In your application, load the help file at startup:

```c
df_help_load("appname");  // Without .hlp extension
```

Display help:

```c
df_help_display(wnd, "HelpTopic");
```

Unload help file when done:

```c
df_help_unload();
```

## C++ Wrapper (DFWrap)

`include/dfwrap.h` provides object-oriented C++ wrappers around the C API. The wrapper objects (`wrap_*.o`) are compiled into `libdflat` itself, so C++ applications link the same library as C applications — just build with `g++`/`clang++`.

Every public C header carries its own `extern "C"` guard, so C++ code can include `dflat.h` (or any module header) directly and call the C API with correct linkage — no manual `extern "C"` declarations needed. The five DFWrap headers are C++-only and produce a clear `#error` if included from C.

| Header | Contents |
|---|---|
| `dfwrap.h` | Umbrella — includes all of the below |
| `dfrect.h` | `Rect` — rectangle value type with `Left()`/`Top()`/`Width()`/`Height()` etc. |
| `dfwnd.h` | `dfWindow` — base window class, `MAPDEF`/`MSGMAP`/`MSG`/`ENDMAP` and `CMDDEF`/`CMDMAP`/`CMD`/`ENDCMD` message/command-map macros |
| `dfappl.h` | `dfApplication` — application window with menu-bar toggle helpers |
| `dfdial.h` | `dfDialog` — modal/modeless dialogs over `DBOX` resources, plus `DialogConfig` geometry save/restore |

### Naming and coverage

DFWrap methods use **PascalCase with no `df_` prefix** — the prefix is the C namespace and is dropped inside classes (`df_window_width()` → `Width()`, `df_menu_get_toggle()` → `GetMenuToggle()`). Abbreviations are spelled out (`Wnd()` → `Handle()`, `ClWidth` → `ClientWidth()`, `LB` → `ListBox`). Read-only accessors that don't mutate are `const`.

The wrappers cover the object-level C API: window lifecycle/state/geometry, text and clipboard, help, search/replace, menu-bar commands and toggles (`dfApplication`), and dialog control accessors plus the standard-dialog factories (`dfDialog::SearchDialog()`, `MsgDialog()`, …). Procedural/platform APIs — `df_path_*`, `df_screen_*`, `df_ini_*`, `df_config()`, `df_msg_send()` to raw `WINDOW` handles, `df_window_first_child()` iteration — remain direct C calls; that's intentional, since they operate on global state or unwrapped windows rather than a `dfWindow` object. `dfWindow::Parent()` returns the wrapped parent window (or `nullptr`), which is how child windows reach their `dfApplication`.

### Subclassing dfWindow

Put `MAPDEF(Base)` in the class body, then define the dispatch override out-of-class with `MSGMAP`/`CMDMAP`. Handlers are `bool OnX(void)` members; the current message is in `m_Message`, parameters in `m_Param1`/`m_Param2`. Read-only accessors (`Top()`, `Width()`, `IsMinimized()`, `Handle()`, …) are `const`.

```cpp
#include "dfwrap.h"

class MyWnd : public dfWindow {
    MAPDEF(dfWindow)
    bool OnClose();
  public:
    MyWnd() : dfWindow(EDITBOX, "My Window") {}
};

MSGMAP(MyWnd)
MSG(CLOSE_WINDOW, OnClose)
ENDMAP

bool MyWnd::OnClose() {
    /* handle, then chain to the base dispatch if desired */
    return DispatchBaseDFMessage(CLOSE_WINDOW);
}
```

`examples/edit/edit.cpp` is a complete DFWrap application (`EditApp : dfApplication`, `EditDoc : dfWindow`); `tests/dfwrap_test.cpp` exercises the dispatch path.

## Building

The library version lives in `include/version.h` as strict SemVer macros: `DFLAT_VERSION_MAJOR`/`DFLAT_VERSION_MINOR`/`DFLAT_VERSION_PATCH` and the composed string `DFLAT_VERSION` (e.g. `"3.1.0"`). Include `version.h` directly wherever the version is needed (`dflat.h` also pulls it in). `DFLAT_VERSION` is the single official version string — it appears in window titles, usage text, and `CONFIG.version`.

The library, tools, and examples are built with a cross-platform GNU Make build. The core is gnu17 C; the DFWrap C++ wrappers in `src/` are first-class sources built into the same library.

```bash
make            # build library, tools, and examples into build/<platform>/
make test       # build and run the headless test suite (CI entry point)
make clean      # remove this platform's build directories
make release    # optimized build into build/<platform>-release/
```

All build categories share the `build/` root: `build/linux/`, `build/windows/`, `build/linux-headless/`, `build/asan/` (via `BUILD=build/asan`), and so on. On Windows use `mingw32-make PLATFORM=windows` (LLVM-MinGW UCRT toolchain).

### Platform Support

- **Linux**: X11
- **macOS**: Cocoa
- **Windows**: GDI

### VGA Emulation

The modern port uses VGA text mode emulation via the platform layer. The VGA emulation layer provides:

- 16 foreground + 16 background colors (VGA attribute byte; bit 7 is
  background intensity — there is no text blink mode)
- 16-color VGA palette
- 8x16 font rendering
- Cursor rendering
- Cross-platform windowing
- Integer display zoom via `df_screen_set_zoom`/`df_screen_get_zoom`

Rendering uses an OpenGL 3.3 core backend exclusively — the cell grid is uploaded as a texture and rasterized with a font atlas (see `doc/DESIGN.md`). There is no software rasterizer; if no GL context can be created, `df_screen_init` fails and the OS/driver's software OpenGL (e.g. Mesa llvmpipe) is expected to satisfy the request instead.

## Example Application

The memopad application serves as a demonstration of D-Flat usage. It is a multiple-document notepad program that showcases:

- Multiple document windows
- Menu system
- Text editing
- File operations
- Help system

## Credits and History

See [CREDITS.md](CREDITS.md) for the project's contributor history, including the original Dr. Dobb's Journal publication by Al Stevens.

## Additional Resources

- [DESIGN.md](DESIGN.md) — internal architecture notes
- [FUTURE_WORK.md](FUTURE_WORK.md) — deferred features and residual verification items
- Source code in `src/`, public headers in `include/`
