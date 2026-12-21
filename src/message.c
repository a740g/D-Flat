/* --------- message.c ---------- */

#include "dflat.h"
#include "df_screen.h"

static int px = -1, py = -1;
static int pmx = -1, pmy = -1;
static int mx, my;
static int handshaking = 0;
static volatile bool CriticalError;
bool AltDown = false;

/* ---------- event queue ---------- */
/* Growable ring buffers (capacity is always a power of two). The
   queues grow when full rather than dropping events/messages; the
   OS/memory is the only limit. Capacity is retained after draining. */
#define QUEUE_INIT_CAP 128

static struct events    {
    MESSAGE event;
    intptr_t mx;
    intptr_t my;
    int held;               /* nonzero: button still held (repeat/drag press) */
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
static void EventQueueGrow(void)
{
    int ncap = EventQueueCap * 2;
    struct events *nq = DFmalloc((size_t)ncap * sizeof(*nq));
    int i;
    for (i = 0; i < EventQueueCtr; i++)
        nq[i] = EventQueue[(EventQueueOffCtr + i) & (EventQueueCap - 1)];
    free(EventQueue);
    EventQueue = nq;
    EventQueueCap = ncap;
    EventQueueOffCtr = 0;
    EventQueueOnCtr = EventQueueCtr;
}

static void MsgQueueGrow(void)
{
    int ncap = MsgQueueCap * 2;
    struct msgs *nq = DFmalloc((size_t)ncap * sizeof(*nq));
    int i;
    for (i = 0; i < MsgQueueCtr; i++)
        nq[i] = MsgQueue[(MsgQueueOffCtr + i) & (MsgQueueCap - 1)];
    free(MsgQueue);
    MsgQueue = nq;
    MsgQueueCap = ncap;
    MsgQueueOffCtr = 0;
    MsgQueueOnCtr = MsgQueueCtr;
}

extern WINDOW ActiveModalDialog;    /* dialbox.c */

/* Set when an application close was requested while a modal dialog
   was active; the close is re-issued once the dialog has unwound */
static bool PendingAppClose;

/* Request that the application window be closed. If a modal dialog
   box is currently pumping messages, the dialog is closed first
   (which posts ENDDIALOG and unwinds its DialogBox loop); the
   application CLOSE_WINDOW is then posted on a later dispatch pass.
   Returns true if the request was accepted. */
bool RequestApplicationClose(void)
{
    if (ApplicationWindow == NULL)
        return false;
    if (ActiveModalDialog != NULL)    {
        PostMessage(ActiveModalDialog, CLOSE_WINDOW, 0, 0);
        PendingAppClose = true;
    } else
        PostMessage(ApplicationWindow, CLOSE_WINDOW, 0, 0);
    return true;
}

static int lagdelay = FIRSTDELAY;

/* Flag to prevent event processing during window creation */
bool initializing = false;

static uint64_t MenuHoverUntil;      /* smooth-menu hover deadline */

void set_initializing(bool value) {
    initializing = value;
}

/* Arm (msec > 0) or cancel (msec == 0) the smooth-menu hover
   deadline; when it expires a MENUTICK is posted to the window
   holding the clock (the active popdown menu). */
void SetMenuHoverDelay(unsigned msec) {
    MenuHoverUntil = msec ? df_screen_time_ms() + msec : 0;
}


WINDOW CaptureMouse;
WINDOW CaptureKeyboard;
static bool NoChildCaptureMouse;
static bool NoChildCaptureKeyboard;

static volatile int doubletimer = -1;
static volatile int delaytimer  = -1;
static volatile int clocktimer  = -1;
char time_string[] = "         ";

static WINDOW Cwnd;

/* Window that received the current unpaired LEFT_BUTTON press.
   When the matching BUTTON_RELEASED arrives, CLICK is sent to this
   window if the release position is still inside its visible rect.
   Armed only by fresh presses (not typematic/drag repeats) whose
   handler consumed the event. */
static WINDOW ClickWnd;
static bool leftdown;

static char ermsg[] = "Error accessing drive x";

/* -------- test for critical errors --------- */
int TestCriticalError(void)
{
    int rtn = 0;
    if (CriticalError)    {
        rtn = 1;
        CriticalError = false;
        if (TestErrorMessage(ermsg) == false)
            rtn = 2;
    }
    return rtn;
}

static void StopMsg(void)
{
	ClearDialogBoxes();
	df_screen_restore_cursor();
	df_screen_set_cursor_visible(true);
    hide_mousecursor();
}

/* ------------ initialize the message system --------- */
bool init_messages(void)
{
    resetmouse();
	set_mousetravel(0, SCREENWIDTH-1, 0, SCREENHEIGHT-1);
	df_screen_save_cursor();
	df_screen_set_cursor_visible(false);
    px = py = -1;
    pmx = pmy = -1;
    mx = my = 0;
    CaptureMouse = CaptureKeyboard = NULL;
    ClickWnd = NULL;
    leftdown = false;
    NoChildCaptureMouse = false;
    NoChildCaptureKeyboard = false;
    MsgQueueOnCtr = MsgQueueOffCtr = MsgQueueCtr = 0;
    EventQueueOnCtr = EventQueueOffCtr = EventQueueCtr = 0;
    EventQueueCap = QUEUE_INIT_CAP;
    MsgQueueCap = QUEUE_INIT_CAP;
    EventQueue = DFmalloc((size_t)EventQueueCap * sizeof(*EventQueue));
    MsgQueue = DFmalloc((size_t)MsgQueueCap * sizeof(*MsgQueue));
    PostMessage(NULL,START,0,0);
    lagdelay = FIRSTDELAY;
	return true;
}

/* ----- post an event and parameters to event queue ---- */
static void PostEvent(MESSAGE event, intptr_t p1, intptr_t p2, int held)
{
    if (EventQueueCtr == EventQueueCap)
        EventQueueGrow();
    EventQueue[EventQueueOnCtr].event = event;
    EventQueue[EventQueueOnCtr].mx = p1;
    EventQueue[EventQueueOnCtr].my = p2;
    EventQueue[EventQueueOnCtr].held = held;
    if (++EventQueueOnCtr == EventQueueCap)
        EventQueueOnCtr = 0;
    EventQueueCtr++;
}

/* ------ collect mouse, clock, and keyboard events ----- */
static void  collect_events(void)
{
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
        if (have_last)    {
            uint64_t dt = now_ms - last_ms;
            int ticks = (int)(dt * 182 / 10000);
            if (ticks > 0)    {
                last_ms += (uint64_t)ticks * 10000 / 182;
                if (doubletimer > 0) {
                    doubletimer -= ticks;
                    if (doubletimer < 0) doubletimer = 0;
                }
                if (delaytimer > 0) {
                    delaytimer -= ticks;
                    if (delaytimer < 0) delaytimer = 0;
                }
                if (clocktimer > 0) {
                    clocktimer -= ticks;
                    if (clocktimer < 0) clocktimer = 0;
                }
            }
        }
        else    {
            have_last = true;
            last_ms = now_ms;
        }
    }

    /* -------- test for a clock event (one/second) ------- */
    if (timed_out(clocktimer))    {
        /* ----- get the current time ----- */
        time_t t = time(NULL);
        now = localtime(&t);
        hr = now->tm_hour > 12 ?
             now->tm_hour - 12 :
             now->tm_hour;
        if (hr == 0)
            hr = 12;
        sprintf(time_string, "%2d:%02d", hr, now->tm_min);
        strcpy(time_string+5, now->tm_hour > 11 ? "pm " : "am ");
        /* ------- blink the : at one-second intervals ----- */
        if (flipflop)
            *(time_string+2) = ' ';
        flipflop ^= true;
        /* -------- reset the timer -------- */
        set_timer(clocktimer, 1);
        /* -------- post the clock event -------- */
        PostEvent(CLOCKTICK, (intptr_t)time_string, 0, 0);
    }

    /* -------- fire the menu-hover deadline, if armed -------- */
    if (MenuHoverUntil != 0 && df_screen_time_ms() >= MenuHoverUntil)    {
        MenuHoverUntil = 0;
        PostEvent(MENUTICK, 0, 0, 0);
    }

    /* --------- keyboard events ---------- */
    if ((sk = df_screen_get_mods()) != ShiftKeys)    {
        ShiftKeys = sk;
        /* ---- the shift status changed ---- */
        PostEvent(SHIFT_CHANGED, sk, 0, 0);
    	if (sk & ALTKEY)
			AltDown = true;
    }

    /* Alt/Ctrl key combinations (ALT_BS, ALT_DEL, CTRL_INS) arrive
       as ordinary KEYBOARD events: df_screen_emu maps them from the platform
       key + modifier state, replacing the old BIOS port-0x60 reads */
    /* ----------- test for keystroke ------- */
    if (df_screen_keyhit())    {
        static int cvt[] = {SHIFT_INS,END,DN,PGDN,BS,'5',
                        FWD,HOME,UP,PGUP};
        int c = df_screen_get_key();

		AltDown = false;
        /* -------- convert numeric pad keys ------- */
        if (sk & (LEFTSHIFT | RIGHTSHIFT))    {
            if (c >= '0' && c <= '9')
                c = cvt[c-'0'];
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
    get_mouseposition(&mx, &my);
    if (button_releases())    {
        /* ------- the button was released -------- */
		AltDown = false;
        doubletimer = DOUBLETICKS;
        PostEvent(BUTTON_RELEASED, mx, my, 0);
        disable_timer(delaytimer);
    }
    if (mx != px || my != py)  {
        px = mx;
        py = my;
        PostEvent(MOUSE_MOVED, mx, my, 0);
    }
    if (rightbutton())	{
		AltDown = false;
        PostEvent(RIGHT_BUTTON, mx, my, 0);
	}
    if (leftbutton())    {
		AltDown = false;
        if (!leftdown && mx == pmx && my == pmy &&
                timer_running(doubletimer))    {
            /* -- second press at the same spot before the
               double-click timeout -- */
            disable_timer(doubletimer);
            PostEvent(DOUBLE_CLICK, mx, my, 0);
        }
        else if (!leftdown)    {
            /* --------- new button press ------- */
            disable_timer(doubletimer);
            delaytimer = FIRSTDELAY;
            lagdelay = DELAYTICKS;
            PostEvent(LEFT_BUTTON, mx, my, 0);
            pmx = mx;
            pmy = my;
        }
        else if (mx == pmx && my == pmy &&
                !timer_running(delaytimer))    {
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
    }
    else
        lagdelay = FIRSTDELAY;
    leftdown = leftbutton() != 0;
}

/* ----- post a message and parameters to msg queue ---- */
void PostMessage(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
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
int SendMessage(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn = true;

	LogMessages(wnd, msg, p1, p2);
    if (wnd != NULL)
        switch (msg)    {
            case PAINT:
            case BORDER:
                /* ------- don't send these messages unless the
                    window is visible -------- */
                if (isVisible(wnd))
	                rtn = (*wnd->wndproc)(wnd, msg, p1, p2);
                break;
            case RIGHT_BUTTON:
            case LEFT_BUTTON:
            case DOUBLE_CLICK:
            case BUTTON_RELEASED:
            case CLICK:
                /* --- don't send these messages unless the
                    window is visible or has captured the mouse -- */
                if (isVisible(wnd) || wnd == CaptureMouse)
	                rtn = (*wnd->wndproc)(wnd, msg, p1, p2);
                break;
            case KEYBOARD:
            case SHIFT_CHANGED:
                /* ------- don't send these messages unless the
                    window is visible or has captured the keyboard -- */
                if (!(isVisible(wnd) || wnd == CaptureKeyboard))
	                break;
                /* fall through */
            default:
                rtn = (*wnd->wndproc)(wnd, msg, p1, p2);
                break;
        }
    /* If the click-tracked window is being closed, drop the
       pairing so a later release cannot send it CLICK (the window
       is freed during CLOSE_WINDOW dispatch) */
    if (msg == CLOSE_WINDOW && wnd == ClickWnd)
        ClickWnd = NULL;
    /* ----- window processor returned true or the message was sent
        to no window at all (NULL) ----- */
    if (rtn != false)    {
        /* --------- process messages that a window sends to the
            system itself ---------- */
        switch (msg)    {
            case STOP:
				StopMsg();
                break;
            /* ------- clock messages --------- */
            case CAPTURE_CLOCK:
				if (Cwnd == NULL)
	                set_timer(clocktimer, 0);
				wnd->PrevClock = Cwnd;
                Cwnd = wnd;
                break;
            case RELEASE_CLOCK:
                Cwnd = wnd->PrevClock;
				if (Cwnd == NULL)
	                disable_timer(clocktimer);
                break;
            /* -------- keyboard messages ------- */
            case KEYBOARD_CURSOR:
                if (wnd == NULL)
                    df_screen_set_cursor((uint16_t)(int)p2, (uint16_t)(int)p1);
                else if (wnd == inFocus)
                    df_screen_set_cursor((uint16_t)(GetClientTop(wnd)+(int)p2),
                                (uint16_t)(GetClientLeft(wnd)+(int)p1));
                break;
            case CAPTURE_KEYBOARD:
                if (p2)
                    ((WINDOW)p2)->PrevKeyboard=CaptureKeyboard;
                else
                    wnd->PrevKeyboard = CaptureKeyboard;
                CaptureKeyboard = wnd;
                NoChildCaptureKeyboard = (int)p1;
                break;
            case RELEASE_KEYBOARD:
				if (wnd != NULL)	{
					if (CaptureKeyboard == wnd || (int)p1)
	                	CaptureKeyboard = wnd->PrevKeyboard;
					else	{
						WINDOW twnd = CaptureKeyboard;
						while (twnd != NULL)	{
							if (twnd->PrevKeyboard == wnd)	{
								twnd->PrevKeyboard = wnd->PrevKeyboard;
								break;
							}
							twnd = twnd->PrevKeyboard;
						}
						if (twnd == NULL)
							CaptureKeyboard = NULL;
					}
                	wnd->PrevKeyboard = NULL;
				}
				else
					CaptureKeyboard = NULL;
                NoChildCaptureKeyboard = false;
                break;
            case CURRENT_KEYBOARD_CURSOR:
                {
                    uint16_t cr = 0, cc = 0;
                    df_screen_get_cursor(&cr, &cc);
                    *(int*)p1 = cc;
                    *(int*)p2 = cr;
                }
                break;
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
                df_screen_set_cursor_shape((int)p1 ?
                                     DF_CURSOR_LINE : DF_CURSOR_BLOCK);
                break;
            /* -------- mouse messages -------- */
			case RESET_MOUSE:
				resetmouse();
				set_mousetravel(0, SCREENWIDTH-1, 0, SCREENHEIGHT-1);
				break;
            case MOUSE_INSTALLED:
                rtn = mouse_installed();
                break;
			case MOUSE_TRAVEL:	{
				RECT rc;
				if (!p1)	{
        			rc.lf = rc.tp = 0;
        			rc.rt = SCREENWIDTH-1;
        			rc.bt = SCREENHEIGHT-1;
				}
				else 
					rc = *(RECT *)p1;
				set_mousetravel(rc.lf, rc.rt, rc.tp, rc.bt);
				break;
			}
            case SHOW_MOUSE:
                show_mousecursor();
                break;
            case HIDE_MOUSE:
                hide_mousecursor();
                break;
            case MOUSE_CURSOR:
                set_mouseposition((int)p1, (int)p2);
                break;
            case CURRENT_MOUSE_CURSOR:
                get_mouseposition((int*)p1,(int*)p2);
                break;
            case WAITMOUSE:
                waitformouse();
                break;
            case TESTMOUSE:
                rtn = mousebuttons();
                break;
            case CAPTURE_MOUSE:
                if (p2)
                    ((WINDOW)p2)->PrevMouse = CaptureMouse;
                else
                    wnd->PrevMouse = CaptureMouse;
                CaptureMouse = wnd;
                NoChildCaptureMouse = (int)p1;
                break;
            case RELEASE_MOUSE:
				if (wnd != NULL)	{
					if (CaptureMouse == wnd || (int)p1)
	                	CaptureMouse = wnd->PrevMouse;
					else	{
						WINDOW twnd = CaptureMouse;
						while (twnd != NULL)	{
							if (twnd->PrevMouse == wnd)	{
								twnd->PrevMouse = wnd->PrevMouse;
								break;
							}
							twnd = twnd->PrevMouse;
						}
						if (twnd == NULL)
							CaptureMouse = NULL;
					}
                	wnd->PrevMouse = NULL;
				}
				else
					CaptureMouse = NULL;
                NoChildCaptureMouse = false;
                break;
            default:
                break;
        }
    }
    return rtn;
}

static RECT VisibleRect(WINDOW wnd)
{
	RECT rc = WindowRect(wnd);
	if (!TestAttribute(wnd, NOCLIP))	{
		WINDOW pwnd = GetParent(wnd);
		RECT prc;
		prc = ClientRect(pwnd);
		while (pwnd != NULL)	{
			if (TestAttribute(pwnd, NOCLIP))
				break;
			rc = subRectangle(rc, prc);
			if (!ValidRect(rc))
				break;
			if ((pwnd = GetParent(pwnd)) != NULL)
				prc = ClientRect(pwnd);
		}
	}
	return rc;
}

/* ----- find window that mouse coordinates are in --- */
static WINDOW inWindow(WINDOW wnd, int x, int y)
{
	WINDOW Hit = NULL;
	while (wnd != NULL)	{
		if (isVisible(wnd))	{
			WINDOW wnd1;
			RECT rc = VisibleRect(wnd);
			if (InsideRect(x, y, rc))
				Hit = wnd;
			if ((wnd1 = inWindow(LastWindow(wnd), x, y)) != NULL)
				Hit = wnd1;
			if (Hit != NULL)
				break;
		}
		wnd = PrevWindow(wnd);
	}
	return Hit;
}

static WINDOW MouseWindow(int x, int y)
{
    /* ------ get the window in which a
                    mouse event occurred ------ */
    /* with no application window (e.g. a startup message box)
       hit-test from the active modal dialog instead */
    WINDOW Mwnd = inWindow(ApplicationWindow != NULL ?
            ApplicationWindow : ActiveModalDialog, x, y);
    /* ---- process mouse captures ----- */
    if (CaptureMouse != NULL)	{
        if (NoChildCaptureMouse ||
				Mwnd == NULL 	||
					!isAncestor(Mwnd, CaptureMouse))
            Mwnd = CaptureMouse;
	}
	return Mwnd;
}

void handshake(void)
{
	handshaking++;
	dispatch_message();
	--handshaking;
}

/* Milliseconds until the nearest software deadline, capped so the
   cursor blink (~530 ms half-period) is always caught. The tick
   timers count at the DOS rate of 18.2 Hz; they are decremented from
   wall-clock deltas in collect_events, so sleeping up to their
   remaining time lets them expire and fire on the next pass. A
   candidate of 0 means a deadline is already pending: don't sleep. */
static int idle_timeout_ms(void)
{
    uint64_t now = df_screen_time_ms();
    uint64_t best = 500;    /* hard cap: cursor blink + latency bound */
    int t;

    if (timer_running(clocktimer)) {
        t = (int)((uint64_t)clocktimer * 10000 / 182);
        if (t < (int)best) best = (uint64_t)t;
    }
    if (timer_running(doubletimer)) {
        t = (int)((uint64_t)doubletimer * 10000 / 182);
        if (t < (int)best) best = (uint64_t)t;
    }
    if (timer_running(delaytimer)) {
        t = (int)((uint64_t)delaytimer * 10000 / 182);
        if (t < (int)best) best = (uint64_t)t;
    }
    if (MenuHoverUntil != 0) {
        uint64_t d = MenuHoverUntil > now ? MenuHoverUntil - now : 0;
        if (d < best) best = d;
    }
    if (best == 0)
        return 0;
    if (best > 500)
        best = 500;
    return best > 0 ? (int)best : 1;
}

/* ---- dispatch messages to the message proc function ---- */
bool dispatch_message(void)
{
    WINDOW Mwnd, Kwnd;
    
    /* Skip event processing during window creation */
    if (initializing)
        return true;
    
    /* -------- process platform events for VGA emulation ------- */
    df_screen_process_events();

    /* -------- notify the application when the text grid
       changes size (window resize) ------- */
    {
        static uint16_t last_scr_w = 0, last_scr_h = 0;
        if (last_scr_w == 0) {
            last_scr_w = SCREENWIDTH;
            last_scr_h = SCREENHEIGHT;
        } else if (SCREENWIDTH != last_scr_w ||
                   SCREENHEIGHT != last_scr_h) {
            last_scr_w = SCREENWIDTH;
            last_scr_h = SCREENHEIGHT;
            if (ApplicationWindow != NULL)
                PostMessage(ApplicationWindow, SCREEN_RESIZED,
                            SCREENWIDTH, SCREENHEIGHT);
        }
    }

    /* -------- issue a deferred application close once any
       modal dialog has finished unwinding -------- */
    if (PendingAppClose)    {
        if (ApplicationWindow == NULL ||
                ActiveModalDialog == NULL)    {
            PendingAppClose = false;
            if (ApplicationWindow != NULL)
                PostMessage(ApplicationWindow, CLOSE_WINDOW, 0, 0);
        }
    }

    /* -------- render display using VGA palette and font ------- */
    df_screen_render_display();
    
    /* -------- collect mouse and keyboard events ------- */
    collect_events();
    
    /* --------- dequeue and process events -------- */
    while (EventQueueCtr > 0)  {
        struct events ev;
			
		ev = EventQueue[EventQueueOffCtr];
        if (++EventQueueOffCtr == EventQueueCap)
            EventQueueOffCtr = 0;
        --EventQueueCtr;

        /* ------ get the window in which a
                        keyboard event occurred ------ */
        Kwnd = inFocus;

        /* ---- process keyboard captures ----- */
        if (CaptureKeyboard != NULL)
            if (Kwnd == NULL ||
                    NoChildCaptureKeyboard ||
						!isAncestor(Kwnd, CaptureKeyboard))
                Kwnd = CaptureKeyboard;

        /* -------- send mouse and keyboard messages to the
            window that should get them -------- */
        switch (ev.event)    {
            case SHIFT_CHANGED:
            case KEYBOARD:
				if (!handshaking)
	                SendMessage(Kwnd, ev.event, ev.mx, ev.my);
                break;
            case LEFT_BUTTON:
				if (!handshaking)	{
		        	Mwnd = MouseWindow(ev.mx, ev.my);
                	if (!CaptureMouse ||
                        	(!NoChildCaptureMouse &&
								isAncestor(Mwnd, CaptureMouse)))
                    	if (Mwnd != inFocus)
                        	SendMessage(Mwnd, SETFOCUS, true, 0);
                	if (ev.held) {
                    	/* typematic/drag repeat: deliver but do not
                       	   (re)arm click tracking */
                    	SendMessage(Mwnd, LEFT_BUTTON, ev.mx, ev.my);
                	}
                	else {
                    	/* Arm before dispatch: if the window closes
                       	   itself the CLOSE_WINDOW hook in
                       	   SendMessage clears ClickWnd */
                    	ClickWnd = Mwnd;
                    	if (SendMessage(Mwnd, LEFT_BUTTON, ev.mx, ev.my)
                            == false || ClickWnd != Mwnd)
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
                            (!CaptureMouse ||
                             (!NoChildCaptureMouse &&
                              isAncestor(ClickWnd, CaptureMouse))))
                        rel = ClickWnd;
                    ClickWnd = NULL;
                    Mwnd = rel ? rel : MouseWindow(ev.mx, ev.my);
                    SendMessage(Mwnd, BUTTON_RELEASED, ev.mx, ev.my);
                    if (rel != NULL &&
                            InsideRect((int)ev.mx, (int)ev.my,
                                       VisibleRect(rel)))
                        SendMessage(rel, CLICK, ev.mx, ev.my);
                }
                break;
            case MOUSE_MOVED:
		        Mwnd = MouseWindow(ev.mx, ev.my);
                SendMessage(Mwnd, MOUSE_MOVED, ev.mx, ev.my);
                /* A window holding a pending press keeps tracking the
                   pointer even when it moves outside its rect, so press
                   visuals can follow the hover (e.g. a button returning
                   to its up position when dragged off) */
                if (ClickWnd != NULL && ClickWnd != Mwnd)
                    SendMessage(ClickWnd, MOUSE_MOVED, ev.mx, ev.my);
                break;
            case DOUBLE_CLICK:
            case RIGHT_BUTTON:
				if (handshaking)
					break;
                Mwnd = MouseWindow(ev.mx, ev.my);
                SendMessage(Mwnd, ev.event, ev.mx, ev.my);
                break;
            case CLOCKTICK:
            case MENUTICK:
                SendMessage(Cwnd, ev.event, ev.mx, 0);
				break;
            default:
                break;
        }
    }
    /* ------ dequeue and process messages ----- */
    while (MsgQueueCtr > 0)  {
        struct msgs mq;

		mq = MsgQueue[MsgQueueOffCtr];
        if (++MsgQueueOffCtr == MsgQueueCap)
            MsgQueueOffCtr = 0;
        --MsgQueueCtr;
        SendMessage(mq.wnd, mq.msg, mq.p1, mq.p2);
        if (mq.msg == ENDDIALOG)
			return false;
        if (mq.msg == STOP)	{
		    PostMessage(NULL, STOP, 0, 0);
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
