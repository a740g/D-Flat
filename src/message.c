/* --------- message.c ---------- */

#include "df_screen.h"
#include "dflat.h"

static int px = -1, py = -1;
static int pmx = -1, pmy = -1;
static int mx, my;
static int handshaking = 0;

/* ---------- event queue ---------- */
/* Growable ring buffers (capacity is always a power of two). The
   queues grow when full rather than dropping events/messages; the
   OS/memory is the only limit. Capacity is retained after draining. */
#define QUEUE_INIT_CAP 128

static struct events {
    MESSAGE event;
    intptr_t mx;
    intptr_t my;
    int held;    /* nonzero: button still held (repeat/drag press) */
    intptr_t dv; /* MOUSE_SCROLL: vertical line delta (+down) */
    intptr_t dh; /* MOUSE_SCROLL: horizontal line delta (+right) */
} *EventQueue;

static int EventQueueCap;

/* ---------- message queue --------- */
static struct msgs {
    WINDOW wnd;
    MESSAGE msg;
    PARAM p1;
    PARAM p2;
} *MsgQueue;

static int MsgQueueCap;

static int EventQueueOnCtr;
static int EventQueueOffCtr;
static int EventQueueCtr;

static int MsgQueueOnCtr;
static int MsgQueueOffCtr;
static int MsgQueueCtr;

/* Realloc a full ring into a buffer twice as large, linearizing the
   elements into FIFO order so the head/tail indices restart at 0. */
static void EventQueueGrow(void) {
    int ncap = EventQueueCap * 2;
    struct events *nq = df_malloc((size_t)ncap * sizeof(*nq));
    int i;
    for (i = 0; i < EventQueueCtr; i++)
        nq[i] = EventQueue[(EventQueueOffCtr + i) & (EventQueueCap - 1)];
    free(EventQueue);
    EventQueue = nq;
    EventQueueCap = ncap;
    EventQueueOffCtr = 0;
    EventQueueOnCtr = EventQueueCtr;
}

static void MsgQueueGrow(void) {
    int ncap = MsgQueueCap * 2;
    struct msgs *nq = df_malloc((size_t)ncap * sizeof(*nq));
    int i;
    for (i = 0; i < MsgQueueCtr; i++)
        nq[i] = MsgQueue[(MsgQueueOffCtr + i) & (MsgQueueCap - 1)];
    free(MsgQueue);
    MsgQueue = nq;
    MsgQueueCap = ncap;
    MsgQueueOffCtr = 0;
    MsgQueueOnCtr = MsgQueueCtr;
}

/* Set when an application close was requested while a modal dialog
   was active; the close is re-issued once the dialog has unwound */
static bool PendingAppClose;

/* Request that the application window be closed. If a modal dialog
   box is currently pumping messages, the dialog is closed first
   (which posts ENDDIALOG and unwinds its df_dial_dialog loop); the
   application CLOSE_WINDOW is then posted on a later dispatch pass.
   Returns true if the request was accepted. */
bool df_msg_request_close(void) {
    if (df_app_state()->window == NULL)
        return false;
    if (df_dial_state()->modal != NULL) {
        df_msg_post(df_dial_state()->modal, CLOSE_WINDOW, 0, 0);
        PendingAppClose = true;
    } else
        df_msg_post(df_app_state()->window, CLOSE_WINDOW, 0, 0);
    return true;
}

static int lagdelay = FIRSTDELAY;

/* Flag to prevent event processing during window creation */

static uint64_t MenuHoverUntil; /* smooth-menu hover deadline */

void df_msg_set_initializing(bool value) {
    df_msg_state()->initializing = value;
}

/* Arm (msec > 0) or cancel (msec == 0) the smooth-menu hover
   deadline; when it expires a MENUTICK is posted to the window
   holding the clock (the active popdown menu). */
void df_msg_set_hover_delay(unsigned msec) {
    MenuHoverUntil = msec ? df_screen_time_ms() + msec : 0;
}

static DF_MsgState msg_state;
static bool NoChildCaptureMouse;
static bool NoChildCaptureKeyboard;

static volatile int doubletimer = -1;
static volatile int delaytimer = -1;
static volatile int clocktimer = -1;

static WINDOW Cwnd;

/* Window that received the current unpaired LEFT_BUTTON press.
   When the matching BUTTON_RELEASED arrives, CLICK is sent to this
   window if the release position is still inside its visible rect.
   Armed only by fresh presses (not typematic/drag repeats) whose
   handler consumed the event. */
static WINDOW ClickWnd;
static bool leftdown;

static void StopMsg(void) {
    df_dial_clear();
    df_screen_restore_cursor();
    df_screen_set_cursor_visible(true);
    df_mouse_hide_cursor();
}

/* ------------ initialize the message system --------- */
bool df_msg_init(void) {
    df_mouse_reset();
    df_mouse_set_travel(0, df_screen_get_width() - 1, 0, df_screen_get_height() - 1);
    df_screen_save_cursor();
    df_screen_set_cursor_visible(false);
    px = py = -1;
    pmx = pmy = -1;
    mx = my = 0;
    df_msg_state()->capture_mouse = df_msg_state()->capture_keyboard = NULL;
    ClickWnd = NULL;
    leftdown = false;
    NoChildCaptureMouse = false;
    NoChildCaptureKeyboard = false;
    MsgQueueOnCtr = MsgQueueOffCtr = MsgQueueCtr = 0;
    EventQueueOnCtr = EventQueueOffCtr = EventQueueCtr = 0;
    EventQueueCap = QUEUE_INIT_CAP;
    MsgQueueCap = QUEUE_INIT_CAP;
    EventQueue = df_malloc((size_t)EventQueueCap * sizeof(*EventQueue));
    MsgQueue = df_malloc((size_t)MsgQueueCap * sizeof(*MsgQueue));
    df_msg_post(NULL, START, 0, 0);
    lagdelay = FIRSTDELAY;
    return true;
}

/* ----- post an event and parameters to event queue ---- */
static void PostEventFull(MESSAGE event, intptr_t p1, intptr_t p2, int held, intptr_t dv, intptr_t dh) {
    if (EventQueueCtr == EventQueueCap)
        EventQueueGrow();
    EventQueue[EventQueueOnCtr].event = event;
    EventQueue[EventQueueOnCtr].mx = p1;
    EventQueue[EventQueueOnCtr].my = p2;
    EventQueue[EventQueueOnCtr].held = held;
    EventQueue[EventQueueOnCtr].dv = dv;
    EventQueue[EventQueueOnCtr].dh = dh;
    if (++EventQueueOnCtr == EventQueueCap)
        EventQueueOnCtr = 0;
    EventQueueCtr++;
}

static void PostEvent(MESSAGE event, intptr_t p1, intptr_t p2, int held) {
    PostEventFull(event, p1, p2, held, 0, 0);
}

/* ------ collect mouse, clock, and keyboard events ----- */
static void collect_events(void) {
    static int ShiftKeys = 0;
    int sk;
    struct tm *now;
    static bool flipflop = false;
    int hr;

    /* ---- drive the tick timers from the real clock ----
       (the DOS timer ISR ran at 18.2 Hz; with no ISR to hook,
       tick them once per event-collection pass) ---- */
    {
        static uint64_t last_ms;
        static bool have_last = false;
        uint64_t now_ms = df_screen_time_ms();
        if (have_last) {
            uint64_t dt = now_ms - last_ms;
            int ticks = (int)(dt * 182 / 10000);
            if (ticks > 0) {
                last_ms += (uint64_t)ticks * 10000 / 182;
                if (doubletimer > 0) {
                    doubletimer -= ticks;
                    if (doubletimer < 0)
                        doubletimer = 0;
                }
                if (delaytimer > 0) {
                    delaytimer -= ticks;
                    if (delaytimer < 0)
                        delaytimer = 0;
                }
                if (clocktimer > 0) {
                    clocktimer -= ticks;
                    if (clocktimer < 0)
                        clocktimer = 0;
                }
            }
        } else {
            have_last = true;
            last_ms = now_ms;
        }
    }

    /* -------- test for a clock event (one/second) ------- */
    if (df_timer_timed_out(clocktimer)) {
        /* ----- get the current time ----- */
        time_t t = time(NULL);
        now = localtime(&t);
        hr = now->tm_hour > 12 ? now->tm_hour - 12 : now->tm_hour;
        if (hr == 0)
            hr = 12;
        sprintf(df_msg_state()->time_string, "%2d:%02d", hr, now->tm_min);
        strcpy(df_msg_state()->time_string + 5, now->tm_hour > 11 ? "pm " : "am ");
        /* ------- blink the : at one-second intervals ----- */
        if (flipflop)
            *(df_msg_state()->time_string + 2) = ' ';
        flipflop ^= true;
        /* -------- reset the timer -------- */
        df_timer_set(&clocktimer, 1);
        /* -------- post the clock event -------- */
        PostEvent(CLOCKTICK, (intptr_t)df_msg_state()->time_string, 0, 0);
    }

    /* -------- fire the menu-hover deadline, if armed -------- */
    if (MenuHoverUntil != 0 && df_screen_time_ms() >= MenuHoverUntil) {
        MenuHoverUntil = 0;
        PostEvent(MENUTICK, 0, 0, 0);
    }

    /* --------- keyboard events ---------- */
    if ((sk = df_screen_get_mods()) != ShiftKeys) {
        ShiftKeys = sk;
        /* ---- the shift status changed ---- */
        PostEvent(SHIFT_CHANGED, sk, 0, 0);
        if (sk & ALTKEY)
            df_msg_state()->alt_down = true;
    }

    /* Alt/Ctrl key combinations (ALT_BS, ALT_DEL, CTRL_INS) arrive
       as ordinary KEYBOARD events: df_screen_emu maps them from the platform
       key + modifier state, replacing the old BIOS port-0x60 reads */
    /* ----------- test for keystroke ------- */
    if (df_screen_keyhit()) {
        static int cvt[] = {SHIFT_INS, END, DN, PGDN, BS, '5', FWD, HOME, UP, PGUP};
        int c = df_screen_get_key();

        df_msg_state()->alt_down = false;
        /* -------- convert numeric pad keys ------- */
        if (sk & (LEFTSHIFT | RIGHTSHIFT)) {
            if (c >= '0' && c <= '9')
                c = cvt[c - '0'];
            else if (c == '.' || c == DEL)
                c = SHIFT_DEL;
            else if (c == INS)
                c = SHIFT_INS;
        }
        /* ------ post the keyboard event ------ */
        PostEvent(KEYBOARD, c, sk, 0);
    }

    /* ------------ test for mouse events --------- */
    /* refresh the position first: BUTTON_RELEASED must carry the
       release coordinates, not the previous pass's position */
    df_mouse_get_position(&mx, &my);
    if (df_mouse_button_releases()) {
        /* ------- the button was released -------- */
        df_msg_state()->alt_down = false;
        doubletimer = DOUBLETICKS;
        PostEvent(BUTTON_RELEASED, mx, my, 0);
        df_timer_disable(&delaytimer);
    }
    if (mx != px || my != py) {
        px = mx;
        py = my;
        PostEvent(MOUSE_MOVED, mx, my, 0);
    }
    if (df_mouse_right_button()) {
        df_msg_state()->alt_down = false;
        PostEvent(RIGHT_BUTTON, mx, my, 0);
    }
    if (df_mouse_left_button()) {
        df_msg_state()->alt_down = false;
        if (!leftdown && mx == pmx && my == pmy && df_timer_running(doubletimer)) {
            /* -- second press at the same spot before the
               double-click timeout -- */
            df_timer_disable(&doubletimer);
            PostEvent(DOUBLE_CLICK, mx, my, 0);
        } else if (!leftdown) {
            /* --------- new button press ------- */
            df_timer_disable(&doubletimer);
            delaytimer = FIRSTDELAY;
            lagdelay = DELAYTICKS;
            PostEvent(LEFT_BUTTON, mx, my, 0);
            pmx = mx;
            pmy = my;
        } else if (mx == pmx && my == pmy && !df_timer_running(delaytimer)) {
            /* ---- button held down a while at the press
               position: typematic-like repeat. Flagged "held" so
               dispatch delivers it without re-arming click
               tracking ---- */
            delaytimer = lagdelay;
            lagdelay = DELAYTICKS;
            PostEvent(LEFT_BUTTON, mx, my, 1);
        }
        /* else: the pointer moved while the button is held --
           that is drag motion, already reported by MOUSE_MOVED.
           Generating LEFT_BUTTON here made every window the drag
           crossed look "pressed" (e.g. dragging off a button
           onto a titlebar started a window move) */
    } else
        lagdelay = FIRSTDELAY;
    leftdown = df_mouse_left_button() != 0;

    /* ------- mouse wheel: drain accumulated line deltas ------- */
    {
        int dv, dh;
        df_screen_get_scroll_delta(&dv, &dh);
        if (dv || dh)
            PostEventFull(MOUSE_SCROLL, mx, my, 0, dv, dh);
    }
}

/* ----- post a message and parameters to msg queue ---- */
void df_msg_post(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    if (MsgQueueCtr == MsgQueueCap)
        MsgQueueGrow();
    MsgQueue[MsgQueueOnCtr].wnd = wnd;
    MsgQueue[MsgQueueOnCtr].msg = msg;
    MsgQueue[MsgQueueOnCtr].p1 = p1;
    MsgQueue[MsgQueueOnCtr].p2 = p2;
    if (++MsgQueueOnCtr == MsgQueueCap)
        MsgQueueOnCtr = 0;
    MsgQueueCtr++;
}

/* --------- send a message to a window ----------- */
int df_msg_send(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    int rtn = true;

    df_log_messages(wnd, msg, p1, p2);
    if (wnd != NULL)
        switch (msg) {
        case PAINT:
        case BORDER:
            /* ------- don't send these messages unless the
                window is visible -------- */
            if (df_window_is_visible(wnd))
                rtn = (*wnd->wndproc)(wnd, msg, p1, p2);
            break;
        case RIGHT_BUTTON:
        case LEFT_BUTTON:
        case DOUBLE_CLICK:
        case BUTTON_RELEASED:
        case CLICK:
            /* --- don't send these messages unless the
                window is visible or has captured the mouse -- */
            if (df_window_is_visible(wnd) || wnd == df_msg_state()->capture_mouse)
                rtn = (*wnd->wndproc)(wnd, msg, p1, p2);
            break;
        case KEYBOARD:
        case SHIFT_CHANGED:
            /* ------- don't send these messages unless the
                window is visible or has captured the keyboard -- */
            if (!(df_window_is_visible(wnd) || wnd == df_msg_state()->capture_keyboard))
                break;
            /* fall through */
        default:
            rtn = (*wnd->wndproc)(wnd, msg, p1, p2);
            break;
        }
    /* ------- unhandled wheel scrolls bubble up the window
        hierarchy so scrollable ancestors (dialogs, app clients)
        can consume what the window under the pointer could not -- */
    if (msg == MOUSE_SCROLL && wnd != NULL && rtn == false) {
        WINDOW pwnd = df_window_parent(wnd);
        while (pwnd != NULL && rtn == false) {
            rtn = (*pwnd->wndproc)(pwnd, msg, p1, p2);
            if (rtn == false)
                pwnd = df_window_parent(pwnd);
        }
    }
    /* If the click-tracked window is being closed, drop the
       pairing so a later release cannot send it CLICK (the window
       is freed during CLOSE_WINDOW dispatch) */
    if (msg == CLOSE_WINDOW && wnd == ClickWnd)
        ClickWnd = NULL;
    /* ----- window processor returned true or the message was sent
        to no window at all (NULL) ----- */
    if (rtn != false) {
        /* --------- process messages that a window sends to the
            system itself ---------- */
        switch (msg) {
        case STOP:
            StopMsg();
            break;
        /* ------- clock messages --------- */
        case CAPTURE_CLOCK:
            if (Cwnd == NULL)
                df_timer_set(&clocktimer, 0);
            wnd->PrevClock = Cwnd;
            Cwnd = wnd;
            break;
        case RELEASE_CLOCK:
            Cwnd = wnd->PrevClock;
            if (Cwnd == NULL)
                df_timer_disable(&clocktimer);
            break;
        /* -------- keyboard messages ------- */
        case KEYBOARD_CURSOR: {
            int col, row;
            if (wnd == NULL) {
                col = (int)p1;
                row = (int)p2;
            } else if (wnd == df_window_state()->focus) {
                col = df_window_client_left(wnd) + (int)p1;
                row = df_window_client_top(wnd) + (int)p2;
            } else
                break;
            /* the cursor is a screen-level primitive and is not
               clipped by window geometry: keep its true position
               and suppress it while the cell is not drawable (off
               screen, over a bar, or covered by another window) */
            df_screen_set_cursor((uint16_t)row, (uint16_t)col);
            df_screen_set_cursor_blocked(!df_video_cursor_in_view(wnd, col, row));
            break;
        }
        case CAPTURE_KEYBOARD:
            if (p2)
                ((WINDOW)p2)->PrevKeyboard = df_msg_state()->capture_keyboard;
            else
                wnd->PrevKeyboard = df_msg_state()->capture_keyboard;
            df_msg_state()->capture_keyboard = wnd;
            NoChildCaptureKeyboard = (int)p1;
            break;
        case RELEASE_KEYBOARD:
            if (wnd != NULL) {
                if (df_msg_state()->capture_keyboard == wnd || (int)p1)
                    df_msg_state()->capture_keyboard = wnd->PrevKeyboard;
                else {
                    WINDOW twnd = df_msg_state()->capture_keyboard;
                    while (twnd != NULL) {
                        if (twnd->PrevKeyboard == wnd) {
                            twnd->PrevKeyboard = wnd->PrevKeyboard;
                            break;
                        }
                        twnd = twnd->PrevKeyboard;
                    }
                    if (twnd == NULL)
                        df_msg_state()->capture_keyboard = NULL;
                }
                wnd->PrevKeyboard = NULL;
            } else
                df_msg_state()->capture_keyboard = NULL;
            NoChildCaptureKeyboard = false;
            break;
        case CURRENT_KEYBOARD_CURSOR: {
            uint16_t cr = 0, cc = 0;
            df_screen_get_cursor(&cr, &cc);
            *(int *)p1 = cc;
            *(int *)p2 = cr;
        } break;
        case SAVE_CURSOR:
            df_screen_save_cursor();
            break;
        case RESTORE_CURSOR:
            df_screen_restore_cursor();
            break;
        case HIDE_CURSOR:
            df_screen_set_cursor_visible(false);
            break;
        case SHOW_CURSOR:
            df_screen_set_cursor_visible(true);
            /* p1 carries the insert-mode flag (editbox sends
               wnd->InsertMode): nonzero shows the insert bar,
               zero the overwrite block */
            df_screen_set_cursor_shape((int)p1 ? DF_CURSOR_LINE : DF_CURSOR_BLOCK);
            break;
            /* -------- mouse messages -------- */
        case RESET_MOUSE:
            df_mouse_reset();
            df_mouse_set_travel(0, df_screen_get_width() - 1, 0, df_screen_get_height() - 1);
            break;
        case MOUSE_INSTALLED:
            rtn = df_mouse_installed();
            break;
        case MOUSE_TRAVEL: {
            RECT rc;
            if (!p1) {
                rc.lf = rc.tp = 0;
                rc.rt = df_screen_get_width() - 1;
                rc.bt = df_screen_get_height() - 1;
            } else
                rc = *(RECT *)p1;
            df_mouse_set_travel(rc.lf, rc.rt, rc.tp, rc.bt);
            break;
        }
        case SHOW_MOUSE:
            df_mouse_show_cursor();
            break;
        case HIDE_MOUSE:
            df_mouse_hide_cursor();
            break;
        case MOUSE_CURSOR:
            df_mouse_set_position((int)p1, (int)p2);
            break;
        case CURRENT_MOUSE_CURSOR:
            df_mouse_get_position((int *)p1, (int *)p2);
            break;
        case WAITMOUSE:
            df_mouse_wait();
            break;
        case TESTMOUSE:
            rtn = df_mouse_buttons();
            break;
        case CAPTURE_MOUSE:
            if (p2)
                ((WINDOW)p2)->PrevMouse = df_msg_state()->capture_mouse;
            else
                wnd->PrevMouse = df_msg_state()->capture_mouse;
            df_msg_state()->capture_mouse = wnd;
            NoChildCaptureMouse = (int)p1;
            break;
        case RELEASE_MOUSE:
            if (wnd != NULL) {
                if (df_msg_state()->capture_mouse == wnd || (int)p1)
                    df_msg_state()->capture_mouse = wnd->PrevMouse;
                else {
                    WINDOW twnd = df_msg_state()->capture_mouse;
                    while (twnd != NULL) {
                        if (twnd->PrevMouse == wnd) {
                            twnd->PrevMouse = wnd->PrevMouse;
                            break;
                        }
                        twnd = twnd->PrevMouse;
                    }
                    if (twnd == NULL)
                        df_msg_state()->capture_mouse = NULL;
                }
                wnd->PrevMouse = NULL;
            } else
                df_msg_state()->capture_mouse = NULL;
            NoChildCaptureMouse = false;
            break;
        default:
            break;
        }
    }
    return rtn;
}

static RECT VisibleRect(WINDOW wnd) {
    RECT rc = df_window_rect(wnd);
    if (!df_window_test_attrib(wnd, NOCLIP)) {
        WINDOW pwnd = df_window_parent(wnd);
        RECT prc;
        prc = df_rect_client(pwnd);
        while (pwnd != NULL) {
            if (df_window_test_attrib(pwnd, NOCLIP))
                break;
            rc = df_rect_sub(rc, prc);
            if (!df_rect_valid(rc))
                break;
            if ((pwnd = df_window_parent(pwnd)) != NULL)
                prc = df_rect_client(pwnd);
        }
    }
    return rc;
}

/* ----- find window that mouse coordinates are in --- */
static WINDOW inWindow(WINDOW wnd, int x, int y) {
    WINDOW Hit = NULL;
    while (wnd != NULL) {
        if (df_window_is_visible(wnd)) {
            WINDOW wnd1;
            RECT rc = VisibleRect(wnd);
            if (df_rect_inside(x, y, rc))
                Hit = wnd;
            if ((wnd1 = inWindow(df_window_last_child(wnd), x, y)) != NULL)
                Hit = wnd1;
            if (Hit != NULL)
                break;
        }
        wnd = df_window_prev_sibling(wnd);
    }
    return Hit;
}

static WINDOW MouseWindow(int x, int y) {
    /* ------ get the window in which a
                    mouse event occurred ------ */
    /* with no application window (e.g. a startup message box)
       hit-test from the active modal dialog instead */
    WINDOW Mwnd = inWindow(df_app_state()->window != NULL ? df_app_state()->window : df_dial_state()->modal, x, y);
    /* ---- process mouse captures ----- */
    if (df_msg_state()->capture_mouse != NULL) {
        if (NoChildCaptureMouse || Mwnd == NULL || !df_window_is_ancestor(Mwnd, df_msg_state()->capture_mouse))
            Mwnd = df_msg_state()->capture_mouse;
    }
    return Mwnd;
}

void df_msg_handshake(void) {
    handshaking++;
    df_msg_dispatch();
    --handshaking;
}

/* Milliseconds until the nearest software deadline, capped so the
   cursor blink (~530 ms half-period) is always caught. The tick
   timers count at the DOS rate of 18.2 Hz; they are decremented from
   wall-clock deltas in collect_events, so sleeping up to their
   remaining time lets them expire and fire on the next pass. A
   candidate of 0 means a deadline is already pending: don't sleep. */
static int idle_timeout_ms(void) {
    uint64_t now = df_screen_time_ms();
    uint64_t best = 500; /* hard cap: cursor blink + latency bound */
    int t;

    if (df_timer_running(clocktimer)) {
        t = (int)((uint64_t)clocktimer * 10000 / 182);
        if (t < (int)best)
            best = (uint64_t)t;
    }
    if (df_timer_running(doubletimer)) {
        t = (int)((uint64_t)doubletimer * 10000 / 182);
        if (t < (int)best)
            best = (uint64_t)t;
    }
    if (df_timer_running(delaytimer)) {
        t = (int)((uint64_t)delaytimer * 10000 / 182);
        if (t < (int)best)
            best = (uint64_t)t;
    }
    if (MenuHoverUntil != 0) {
        uint64_t d = MenuHoverUntil > now ? MenuHoverUntil - now : 0;
        if (d < best)
            best = d;
    }
    if (best == 0)
        return 0;
    if (best > 500)
        best = 500;
    return best > 0 ? (int)best : 1;
}

/* ---- dispatch messages to the message proc function ---- */
bool df_msg_dispatch(void) {
    WINDOW Mwnd, Kwnd;

    /* Skip event processing during window creation */
    if (df_msg_state()->initializing)
        return true;

    /* -------- process platform events for VGA emulation ------- */
    df_screen_process_events();

    /* -------- notify the application when the text grid
       changes size (window resize) ------- */
    {
        static uint16_t last_scr_w = 0, last_scr_h = 0;
        if (last_scr_w == 0) {
            last_scr_w = df_screen_get_width();
            last_scr_h = df_screen_get_height();
        } else if (df_screen_get_width() != last_scr_w || df_screen_get_height() != last_scr_h) {
            last_scr_w = df_screen_get_width();
            last_scr_h = df_screen_get_height();
            if (df_app_state()->window != NULL)
                df_msg_post(df_app_state()->window, SCREEN_RESIZED, df_screen_get_width(), df_screen_get_height());
        }
    }

    /* -------- issue a deferred application close once any
       modal dialog has finished unwinding -------- */
    if (PendingAppClose) {
        if (df_app_state()->window == NULL || df_dial_state()->modal == NULL) {
            PendingAppClose = false;
            if (df_app_state()->window != NULL)
                df_msg_post(df_app_state()->window, CLOSE_WINDOW, 0, 0);
        }
    }

    /* -------- render display using VGA palette and font ------- */
    df_screen_render_display();

    /* -------- collect mouse and keyboard events ------- */
    collect_events();

    /* --------- dequeue and process events -------- */
    while (EventQueueCtr > 0) {
        struct events ev;

        ev = EventQueue[EventQueueOffCtr];
        if (++EventQueueOffCtr == EventQueueCap)
            EventQueueOffCtr = 0;
        --EventQueueCtr;

        /* ------ get the window in which a
                        keyboard event occurred ------ */
        Kwnd = df_window_state()->focus;

        /* ---- process keyboard captures ----- */
        if (df_msg_state()->capture_keyboard != NULL)
            if (Kwnd == NULL || NoChildCaptureKeyboard || !df_window_is_ancestor(Kwnd, df_msg_state()->capture_keyboard))
                Kwnd = df_msg_state()->capture_keyboard;

        /* -------- send mouse and keyboard messages to the
            window that should get them -------- */
        switch (ev.event) {
        case SHIFT_CHANGED:
        case KEYBOARD:
            if (!handshaking)
                df_msg_send(Kwnd, ev.event, ev.mx, ev.my);
            break;
        case LEFT_BUTTON:
            if (!handshaking) {
                Mwnd = MouseWindow(ev.mx, ev.my);
                if (!df_msg_state()->capture_mouse || (!NoChildCaptureMouse && df_window_is_ancestor(Mwnd, df_msg_state()->capture_mouse)))
                    if (Mwnd != df_window_state()->focus)
                        df_msg_send(Mwnd, SETFOCUS, true, 0);
                if (ev.held) {
                    /* typematic/drag repeat: deliver but do not
                       (re)arm click tracking */
                    df_msg_send(Mwnd, LEFT_BUTTON, ev.mx, ev.my);
                } else {
                    /* Arm before dispatch: if the window closes
                       itself the CLOSE_WINDOW hook in
                       df_msg_send clears ClickWnd */
                    ClickWnd = Mwnd;
                    if (df_msg_send(Mwnd, LEFT_BUTTON, ev.mx, ev.my) == false || ClickWnd != Mwnd)
                        ClickWnd = NULL;
                }
            }
            break;
        case BUTTON_RELEASED:
            if (handshaking)
                break;
            {
                /* Pair the release with the window that took the
                   press; CLICK is synthesized when the release
                   lands inside that window's visible rect */
                WINDOW rel = NULL;
                if (ClickWnd != NULL &&
                    (!df_msg_state()->capture_mouse || (!NoChildCaptureMouse && df_window_is_ancestor(ClickWnd, df_msg_state()->capture_mouse))))
                    rel = ClickWnd;
                ClickWnd = NULL;
                Mwnd = rel ? rel : MouseWindow(ev.mx, ev.my);
                df_msg_send(Mwnd, BUTTON_RELEASED, ev.mx, ev.my);
                if (rel != NULL && df_rect_inside((int)ev.mx, (int)ev.my, VisibleRect(rel)))
                    df_msg_send(rel, CLICK, ev.mx, ev.my);
            }
            break;
        case MOUSE_MOVED:
            Mwnd = MouseWindow(ev.mx, ev.my);
            df_msg_send(Mwnd, MOUSE_MOVED, ev.mx, ev.my);
            /* A window holding a pending press keeps tracking the
               pointer even when it moves outside its rect, so press
               visuals can follow the hover (e.g. a button returning
               to its up position when dragged off) */
            if (ClickWnd != NULL && ClickWnd != Mwnd)
                df_msg_send(ClickWnd, MOUSE_MOVED, ev.mx, ev.my);
            break;
        case DOUBLE_CLICK:
        case RIGHT_BUTTON:
            if (handshaking)
                break;
            Mwnd = MouseWindow(ev.mx, ev.my);
            df_msg_send(Mwnd, ev.event, ev.mx, ev.my);
            break;
        case MOUSE_SCROLL:
            /* wheel lines ride in p1/p2 of the posted event; the
               MouseWindow hit-test owns the routing, parent
               propagation lives in df_msg_send */
            if (!handshaking) {
                Mwnd = MouseWindow(ev.mx, ev.my);
                df_msg_send(Mwnd, MOUSE_SCROLL, ev.dv, ev.dh);
            }
            break;
        case CLOCKTICK:
        case MENUTICK:
            df_msg_send(Cwnd, ev.event, ev.mx, 0);
            break;
        default:
            break;
        }
    }
    /* ------ dequeue and process messages ----- */
    while (MsgQueueCtr > 0) {
        struct msgs mq;

        mq = MsgQueue[MsgQueueOffCtr];
        if (++MsgQueueOffCtr == MsgQueueCap)
            MsgQueueOffCtr = 0;
        --MsgQueueCtr;
        df_msg_send(mq.wnd, mq.msg, mq.p1, mq.p2);
        if (mq.msg == ENDDIALOG)
            return false;
        if (mq.msg == STOP) {
            df_msg_post(NULL, STOP, 0, 0);
            return false;
        }
    }

    /* -------- idle: nothing queued, so sleep on OS input until the
       nearest software deadline instead of spinning. Skipped while
       handshaking (window creation must stay prompt); headless
       builds no-op inside df_screen_idle_wait. -------- */
    if (EventQueueCtr == 0 && MsgQueueCtr == 0 && !handshaking)
        df_screen_idle_wait(idle_timeout_ms());

    return true;
}

DF_MsgState *df_msg_state(void) {
    return &msg_state;
}
