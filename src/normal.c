/* ------------- normal.c ------------ */

#include "dflat.h"

static void  PaintOverLappers(WINDOW wnd);
static void  PaintUnderLappers(WINDOW wnd);

static bool InsideWindow(WINDOW, int, int);
static RECT ClipRect(WINDOW);
static void TerminateMoveSize(void);
static void GetVideoBuffer(WINDOW);
static void PutVideoBuffer(WINDOW);
void InvalidateVideoSaves(RECT, WINDOW);
static RECT PositionIcon(WINDOW);
static void  initdrag(WINDOW);
static void  sizeborder(WINDOW, int, int);
static int px = -1, py = -1;
static int diff;
static RECT MoveOrigRC;
static struct window dwnd = { .Class = DUMMY, .title = NULL,
                                .wndproc = NormalProc,
                                .rc = {-1,-1,-1,-1} };
bool WindowMoving;
bool WindowSizing;
/* -------- array of class definitions -------- */
CLASSDEFS classdefs[] = {
    #undef ClassDef
    #define ClassDef(c,b,p,a) {b,p,a},
    #include "classes.h"
};
WINDOW HiddenWindow;

/* --------- CREATE_WINDOW Message ---------- */
static void CreateWindowMsg(WINDOW wnd)
{
    AppendWindow(wnd);
    if (!SendMessage(NULL, MOUSE_INSTALLED, 0, 0))
        ClearAttribute(wnd, VSCROLLBAR | HSCROLLBAR);
    if (TestAttribute(wnd, SAVESELF) && isVisible(wnd))
        GetVideoBuffer(wnd);
}

/* --------- SHOW_WINDOW Message ---------- */
static void ShowWindowMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if (GetParent(wnd) == NULL || isVisible(GetParent(wnd)))    {
		WINDOW cwnd;
        /* capture only on a hidden->visible transition: a window
           that is already visible has its own pixels on the screen,
           so "what is underneath" can no longer be read - capturing
           now would save the window itself and hide would restore
           a ghost of it (e.g. SHOW_WINDOW sent to an already-visible
           dialog when focus returns from a nested dialog) */
        if (TestAttribute(wnd, SAVESELF) &&
                        wnd->videosave == NULL && !isVisible(wnd))
            GetVideoBuffer(wnd);
        SetVisible(wnd);
        /* a shown window's pixels may have been overwritten by an
           ancestor's repaint (e.g. the application window clearing its
           client area on SIZE): force a full clear+repaint instead of
           the wasCleared/ PaintUnderLappers path, which preserves
           overlapping windows but does not redraw this window's own
           background */
        wnd->wasCleared = false;
        SendMessage(wnd, PAINT, 0, true);
        SendMessage(wnd, BORDER, 0, 0);
        /* this window now covers part of the screen: saved video
           buffers of overlapping SAVESELF windows are stale */
        InvalidateVideoSaves(ClipRect(wnd), wnd);
        /* --- show the children of this window --- */
		cwnd = FirstWindow(wnd);
		while (cwnd != NULL)	{
            if (cwnd->condition != ISCLOSING)
                SendMessage(cwnd, SHOW_WINDOW, p1, p2);
			cwnd = NextWindow(cwnd);
        }
    }
}

/* -- true when a window's saved video buffer still matches what
   is on the screen: the window must not have moved or been clipped
   differently, and the text grid must not have been resized since
   the buffer was captured. A stale buffer would restore pixels
   that no longer reflect the windows underneath (e.g. after an
   application window resize) */
static bool VideoSaveValid(WINDOW wnd)
{
    RECT rc;
    if (wnd->videosave == NULL ||
        wnd->videosave_w != SCREENWIDTH ||
        wnd->videosave_h != SCREENHEIGHT)
        return false;
    rc = ClipRect(wnd);
    return RectLeft(rc) == RectLeft(wnd->videosave_rc) &&
           RectTop(rc) == RectTop(wnd->videosave_rc) &&
           RectRight(rc) == RectRight(wnd->videosave_rc) &&
           RectBottom(rc) == RectBottom(wnd->videosave_rc);
}

/* -- free the saved video buffers of SAVESELF windows whose saved
   area intersects rc: the pixels they captured may no longer be what
   is underneath them because a window moved, resized, or was shown
   or hidden over the same screen area. The window that caused the
   change and its ancestors are skipped: its own buffer is managed
   by its hide/show, and ancestors sit below it in the stacking
   order so their saved areas are unaffected -- */
static void InvalidateVideoSaveIn(WINDOW wnd, RECT rc, WINDOW skip)
{
    WINDOW cwnd;
    if (wnd != skip && !isAncestor(skip, wnd) &&
            TestAttribute(wnd, SAVESELF) && wnd->videosave != NULL)    {
        RECT vrc = wnd->videosave_rc;
        if (RectLeft(rc) <= RectRight(vrc) &&
                RectRight(rc) >= RectLeft(vrc) &&
                RectTop(rc) <= RectBottom(vrc) &&
                RectBottom(rc) >= RectTop(vrc))    {
            free(wnd->videosave);
            wnd->videosave = NULL;
        }
    }
    cwnd = FirstWindow(wnd);
    while (cwnd != NULL)    {
        InvalidateVideoSaveIn(cwnd, rc, skip);
        cwnd = NextWindow(cwnd);
    }
}
void InvalidateVideoSaves(RECT rc, WINDOW skip)
{
    if (ApplicationWindow != NULL)
        InvalidateVideoSaveIn(ApplicationWindow, rc, skip);
}

/* --------- HIDE_WINDOW Message ---------- */
static void HideWindowMsg(WINDOW wnd)
{
    if (isVisible(wnd))    {
        ClearVisible(wnd);
        /* --- paint what this window covered --- */
	    if (TestAttribute(wnd, SAVESELF) &&
                VideoSaveValid(wnd))
            PutVideoBuffer(wnd);
        else    {
            if (wnd->videosave != NULL)    {
                free(wnd->videosave);
                wnd->videosave = NULL;
            }
            PaintOverLappers(wnd);
        }
        /* the repaint under this window may have changed the pixels
           saved by other SAVESELF windows */
        InvalidateVideoSaves(ClipRect(wnd), wnd);
		wnd->wasCleared = false;
    }
}

/* --------- KEYBOARD Message ---------- */
static bool KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if (WindowMoving || WindowSizing)    {
        /* -- move or size a window with keyboard -- */
        int x, y;
        x=WindowMoving?GetLeft(&dwnd):GetRight(&dwnd);
        y=WindowMoving?GetTop(&dwnd):GetBottom(&dwnd);
        switch ((int)p1)    {
            case ESC:
                if (WindowMoving)
                    SendMessage(wnd, MOVE,
                        MoveOrigRC.lf, MoveOrigRC.tp);
                else if (WindowSizing)
                    SendMessage(wnd, SIZE,
                        MoveOrigRC.rt, MoveOrigRC.bt);
                TerminateMoveSize();
                return true;
            case UP:
                --y;
                break;
            case DN:
                if (y < SCREENHEIGHT-1)
                    y++;
                break;
            case FWD:
                if (x < SCREENWIDTH-1)
                    x++;
                break;
            case BS:
                --x;
                break;
            case '\r':
                SendMessage(wnd,BUTTON_RELEASED,x,y);
                /* fall through */
            default:
                return true;
        }
        /* -- use the mouse functions to move/size - */
        SendMessage(wnd, MOUSE_CURSOR, x, y);
        SendMessage(wnd, MOUSE_MOVED, x, y);
        return true;
    }
    switch ((int)p1)    {
        case F1:
            SendMessage(wnd, COMMAND, ID_HELP, 0);
            return true;
        case ' ':
            if ((int)p2 & ALTKEY)
                if (TestAttribute(wnd, HASTITLEBAR))
                    if (TestAttribute(wnd, CONTROLBOX))
                        BuildSystemMenu(wnd);
            return true;
        case CTRL_F4:
            if (TestAttribute(wnd, CONTROLBOX))	{
            	SendMessage(wnd, CLOSE_WINDOW, 0, 0);
				SkipApplicationControls();
	            return true;
			}
			break;
        default:
            break;
    }
    return false;
}

/* --------- COMMAND Message ---------- */
static void CommandMsg(WINDOW wnd, PARAM p1)
{
    switch ((int)p1)    {
        case ID_HELP:
            DisplayHelp(wnd,ClassNames[GetClass(wnd)]);
            break;
        case ID_SYSRESTORE:
            SendMessage(wnd, RESTORE, 0, 0);
            break;
        case ID_SYSMOVE:
            SendMessage(wnd, CAPTURE_MOUSE, true,
                (PARAM) &dwnd);
            SendMessage(wnd, CAPTURE_KEYBOARD, true,
                (PARAM) &dwnd);
            SendMessage(wnd, MOUSE_CURSOR,
                GetLeft(wnd), GetTop(wnd));
            MoveOrigRC = wnd->rc;
            initdrag(wnd);
            WindowMoving = true;
            break;
        case ID_SYSSIZE:
            SendMessage(wnd, CAPTURE_MOUSE, true,
                (PARAM) &dwnd);
            SendMessage(wnd, CAPTURE_KEYBOARD, true,
                (PARAM) &dwnd);
            SendMessage(wnd, MOUSE_CURSOR,
                GetRight(wnd), GetBottom(wnd));
            MoveOrigRC = wnd->rc;
            initdrag(wnd);
            WindowSizing = true;
            break;
        case ID_SYSMINIMIZE:
            SendMessage(wnd, MINIMIZE, 0, 0);
            break;
        case ID_SYSMAXIMIZE:
            SendMessage(wnd, MAXIMIZE, 0, 0);
            break;
        case ID_SYSCLOSE:
            SendMessage(wnd, CLOSE_WINDOW, 0, 0);
			SkipApplicationControls();
            break;
        default:
            break;
    }
}

/* --------- SETFOCUS Message ---------- */
static void SetFocusMsg(WINDOW wnd, PARAM p1)
{
	RECT rc = {0,0,0,0};
    if (p1 && wnd != NULL && inFocus != wnd)    {
		WINDOW This, thispar;
		WINDOW that = NULL, thatpar = NULL;

		WINDOW cwnd = wnd, fwnd = GetParent(wnd);
		/* ---- post focus in ancestors ---- */
		while (fwnd != NULL)	{
			fwnd->childfocus = cwnd;
			cwnd = fwnd;
			fwnd = GetParent(fwnd);
		}
		/* ---- de-post focus in self and children ---- */
		fwnd = wnd;
		while (fwnd != NULL)	{
			cwnd = fwnd->childfocus;
			fwnd->childfocus = NULL;
			fwnd = cwnd;
		}

		This = wnd;
		that = thatpar = inFocus;

		/* ---- find common ancestor of prev focus and this window --- */
		while (thatpar != NULL)	{
			thispar = wnd;
			while (thispar != NULL)	{
				if (This == CaptureMouse || This == CaptureKeyboard)	{
					/* ---- don't repaint if this window has capture ---- */
					that = thatpar = NULL;
					break;
				}
				if (thispar == thatpar)	{
					/* ---- don't repaint if SAVESELF window had focus ---- */
					if (This != that && TestAttribute(that, SAVESELF))
						that = thatpar = NULL;
					break;
				}
				This = thispar;
				thispar = GetParent(thispar);
			}
			if (thispar != NULL)
				break;
			that = thatpar;
			thatpar = GetParent(thatpar);
		}
		if (inFocus != NULL)
	        SendMessage(inFocus, SETFOCUS, false, 0);
        inFocus = wnd;
		if (that != NULL && isVisible(wnd))	{
			rc = subRectangle(WindowRect(that), WindowRect(This));
			if (!ValidRect(rc))	{
				if (ApplicationWindow != NULL)	{
					WINDOW fwnd = FirstWindow(ApplicationWindow);
					while (fwnd != NULL)	{
						if (!isAncestor(wnd, fwnd))	{
							rc = subRectangle(WindowRect(wnd),WindowRect(fwnd));
							if (ValidRect(rc))
								break;
						}
						fwnd = NextWindow(fwnd);
					}
				}
			}
		}
		if (that != NULL && !ValidRect(rc) && isVisible(wnd))
			This = NULL;
		ReFocus(wnd);
		if (This != NULL &&
				(!isVisible(This) || !TestAttribute(This, SAVESELF)))	{
			wnd->wasCleared = false;
	        SendMessage(This, SHOW_WINDOW, 0, 0);
		}
		else if (!isVisible(wnd))
	        SendMessage(wnd, SHOW_WINDOW, 0, 0);
		else 
		    SendMessage(wnd, BORDER, 0, 0);
    }
    else if (!p1 && inFocus == wnd)    {
        /* -------- clearing focus --------- */
        inFocus = NULL;
        SendMessage(wnd, BORDER, 0, 0);
    }
}

/* --------- DOUBLE_CLICK Message ---------- */
static void DoubleClickMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int mx = (int) p1 - GetLeft(wnd);
    int my = (int) p2 - GetTop(wnd);
    if (!WindowSizing && !WindowMoving)	{
        if (HitControlBox(wnd, mx, my))	{
            PostMessage(wnd, CLOSE_WINDOW, 0, 0);
			SkipApplicationControls();
		}
	}
}

/* Pending titlebar-box action armed by LEFT_BUTTON and fired by
   CLICK (press + release inside the same window). ClickBoxWnd
   guards against a stale action leaking into another window's
   CLICK (e.g. a BOX control forwarding the press to its dialog). */
enum ClickBoxAction {
    CLICK_NONE,
    CLICK_SYSMENU,
    CLICK_RESTORE,
    CLICK_MAXIMIZE,
    CLICK_MINIMIZE
};
static WINDOW ClickBoxWnd;
static int ClickBox = CLICK_NONE;

/* --------- LEFT_BUTTON Message ---------- */
static void LeftButtonMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int mx = (int) p1 - GetLeft(wnd);
    int my = (int) p2 - GetTop(wnd);
    if (WindowSizing || WindowMoving)
        return;
    ClickBoxWnd = wnd;
    ClickBox = CLICK_NONE;
    if (HitControlBox(wnd, mx, my))    {
        ClickBox = CLICK_SYSMENU;
        return;
    }
    if (my == 0 && mx > -1 && mx < WindowWidth(wnd))  {
        /* ---------- hit the top border -------- */
        if (TestAttribute(wnd, MINMAXBOX) &&
                TestAttribute(wnd, HASTITLEBAR))  {
            if (mx == WindowWidth(wnd)-2)    {
                if (wnd->condition != ISRESTORED)
                    /* --- hit the restore box --- */
                    ClickBox = CLICK_RESTORE;
                else if (!TestAttribute(wnd, NOMAXIMIZE))
                    /* --- hit the maximize box --- */
                    ClickBox = CLICK_MAXIMIZE;
                return;
            }
            if (mx == WindowWidth(wnd)-3)    {
                /* --- hit the minimize box --- */
                if (wnd->condition != ISMINIMIZED &&
                        !TestAttribute(wnd, NOMINIMIZE))
                    ClickBox = CLICK_MINIMIZE;
                return;
            }
        }
        if (wnd->condition == ISMAXIMIZED)
            return;
        if (TestAttribute(wnd, MOVEABLE))    {
            WindowMoving = true;
            px = mx;
            py = my;
            diff = (int) mx;
            MoveOrigRC = wnd->rc;
            initdrag(wnd);
            SendMessage(wnd, CAPTURE_MOUSE, true,
                (PARAM) &dwnd);
        }
        return;
    }
    if (mx == WindowWidth(wnd)-1 &&
            my == WindowHeight(wnd)-1)    {
        /* ------- hit the resize corner ------- */
        if (wnd->condition == ISMINIMIZED)
            return;
        if (!TestAttribute(wnd, SIZEABLE))
            return;
        if (wnd->condition == ISMAXIMIZED)    {
            if (GetParent(wnd) == NULL)
                return;
            if (TestAttribute(GetParent(wnd),HASBORDER))
                return;
            /* ----- resizing a maximized window over a
                    borderless parent ----- */
            wnd = GetParent(wnd);
	        if (!TestAttribute(wnd, SIZEABLE))
    	        return;
        }
        WindowSizing = true;
        MoveOrigRC = wnd->rc;
        initdrag(wnd);
        SendMessage(wnd, CAPTURE_MOUSE,
            true, (PARAM) &dwnd);
    }
}

/* --------- CLICK Message ---------- */
static void ClickMsg(WINDOW wnd)
{
    if (wnd != ClickBoxWnd)
        return;
    switch (ClickBox)    {
        case CLICK_SYSMENU:
            BuildSystemMenu(wnd);
            break;
        case CLICK_RESTORE:
            SendMessage(wnd, RESTORE, 0, 0);
            break;
        case CLICK_MAXIMIZE:
            SendMessage(wnd, MAXIMIZE, 0, 0);
            break;
        case CLICK_MINIMIZE:
            SendMessage(wnd, MINIMIZE, 0, 0);
            break;
        default:
            break;
    }
    ClickBox = CLICK_NONE;
}

/* --------- MOUSE_MOVED Message ---------- */
static bool MouseMovedMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if (WindowMoving)    {
        int leftmost = 0, topmost = 0,
            bottommost = SCREENHEIGHT-2,
            rightmost = SCREENWIDTH-2;
        int x = (int) p1 - diff;
        int y = (int) p2;
        if (GetParent(wnd) != NULL &&
                !TestAttribute(wnd, NOCLIP))    {
            WINDOW wnd1 = GetParent(wnd);
            topmost    = GetClientTop(wnd1);
            leftmost   = GetClientLeft(wnd1);
            bottommost = GetClientBottom(wnd1);
            rightmost  = GetClientRight(wnd1);
        }
        /* windows may hang partially off the left edge, mirroring the
           right/bottom behavior; the top is a hard limit at the parent's
           client top (below the menu bar, or the screen top when there is
           none) so the titlebar always stays grabbable */
        leftmost -= WindowWidth(wnd)-2;
        if (x < leftmost || x > rightmost ||
                y < topmost || y > bottommost)    {
            x = max(x, leftmost);
            x = min(x, rightmost);
            y = max(y, topmost);
            y = min(y, bottommost);
            SendMessage(NULL,MOUSE_CURSOR,x+diff,y);
        }
        if (x != px || y != py)    {
            px = x;
            py = y;
            /* move the window itself so its contents are visible
               while dragging; dwnd.rc tracks the drag position for
               the keyboard and button-release paths */
            SendMessage(wnd, MOVE, x, y);
            dwnd.rc.lf = x;
            dwnd.rc.tp = y;
            dwnd.rc.rt = x+WindowWidth(wnd)-1;
            dwnd.rc.bt = y+WindowHeight(wnd)-1;
        }
        return true;
    }
    if (WindowSizing)    {
        sizeborder(wnd, (int) p1, (int) p2);
        return true;
    }
    return false;
}

/* --------- MAXIMIZE Message ---------- */
static void MaximizeMsg(WINDOW wnd)
{
    RECT rc = {0, 0, 0, 0};
    RECT holdrc;
    holdrc = wnd->RestoredRC;
    rc.rt = SCREENWIDTH-1;
    rc.bt = SCREENHEIGHT-1;
    if (GetParent(wnd))
        rc = ClientRect(GetParent(wnd));
    wnd->oldcondition = wnd->condition;
    wnd->condition = ISMAXIMIZED;
	wnd->wasCleared = false;
    SendMessage(wnd, HIDE_WINDOW, 0, 0);
    SendMessage(wnd, MOVE,
        RectLeft(rc), RectTop(rc));
    SendMessage(wnd, SIZE,
        RectRight(rc), RectBottom(rc));
    if (wnd->restored_attrib == 0)
        wnd->restored_attrib = wnd->attrib;
    ClearAttribute(wnd, SHADOW);
    SendMessage(wnd, SHOW_WINDOW, 0, 0);
    wnd->RestoredRC = holdrc;
}

/* --------- MINIMIZE Message ---------- */
static void MinimizeMsg(WINDOW wnd)
{
    RECT rc;
    RECT holdrc;

    holdrc = wnd->RestoredRC;
    rc = PositionIcon(wnd);
    wnd->oldcondition = wnd->condition;
    wnd->condition = ISMINIMIZED;
	wnd->wasCleared = false;
    SendMessage(wnd, HIDE_WINDOW, 0, 0);
    SendMessage(wnd, MOVE,
        RectLeft(rc), RectTop(rc));
    SendMessage(wnd, SIZE,
        RectRight(rc), RectBottom(rc));
	if (wnd == inFocus)
	    SetNextFocus();
    if (wnd->restored_attrib == 0)
        wnd->restored_attrib = wnd->attrib;
    ClearAttribute(wnd,
        SHADOW | SIZEABLE | HASMENUBAR |
        VSCROLLBAR | HSCROLLBAR);
    SendMessage(wnd, SHOW_WINDOW, 0, 0);
    wnd->RestoredRC = holdrc;
}

/* --------- RESTORE Message ---------- */
static void RestoreMsg(WINDOW wnd)
{
    RECT holdrc;
    holdrc = wnd->RestoredRC;
    wnd->oldcondition = wnd->condition;
    wnd->condition = ISRESTORED;
	wnd->wasCleared = false;
    SendMessage(wnd, HIDE_WINDOW, 0, 0);
    wnd->attrib = wnd->restored_attrib;
    wnd->restored_attrib = 0;
    SendMessage(wnd, MOVE, wnd->RestoredRC.lf,
        wnd->RestoredRC.tp);
    wnd->RestoredRC = holdrc;
    SendMessage(wnd, SIZE, wnd->RestoredRC.rt,
        wnd->RestoredRC.bt);
	if (wnd != inFocus)
	    SendMessage(wnd, SETFOCUS, true, 0);
	else
	    SendMessage(wnd, SHOW_WINDOW, 0, 0);
}

/* --------- MOVE Message ---------- */
static void MoveMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    WINDOW cwnd;
    bool wasVisible = isVisible(wnd);
    RECT oldrc = {0, 0, 0, 0};
    int xdif = (int) p1 - wnd->rc.lf;
    int ydif = (int) p2 - wnd->rc.tp;

    if (xdif == 0 && ydif == 0)
        return;
    if (wasVisible)
        oldrc = ClipRect(wnd);
    wnd->wasCleared = false;
    if (wasVisible)
        SendMessage(wnd, HIDE_WINDOW, 0, 0);
    wnd->rc.lf = (int) p1;
    wnd->rc.tp = (int) p2;
    wnd->rc.rt = GetLeft(wnd)+WindowWidth(wnd)-1;
    wnd->rc.bt = GetTop(wnd)+WindowHeight(wnd)-1;
    if (wnd->condition == ISRESTORED)
        wnd->RestoredRC = wnd->rc;

    cwnd = FirstWindow(wnd);
	while (cwnd != NULL)	{
        SendMessage(cwnd, MOVE, cwnd->rc.lf+xdif, cwnd->rc.tp+ydif);
		cwnd = NextWindow(cwnd);
    }
    if (wasVisible)    {
        RECT nrc;
        SendMessage(wnd, SHOW_WINDOW, 0, 0);
        /* both the vacated and the newly covered areas may have
           changed the pixels saved by overlapping SAVESELF windows */
        nrc = ClipRect(wnd);
        InvalidateVideoSaves(oldrc, wnd);
        InvalidateVideoSaves(nrc, wnd);
    }
}

/* --------- SIZE Message ---------- */
static void SizeMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    bool wasVisible = isVisible(wnd);
    WINDOW cwnd;
    RECT rc;
    RECT oldrc = {0, 0, 0, 0};
    int xdif = (int) p1 - wnd->rc.rt;
    int ydif = (int) p2 - wnd->rc.bt;

    if (xdif == 0 && ydif == 0)
        return;
    if (wasVisible)
        oldrc = ClipRect(wnd);
    wnd->wasCleared = false;
    if (wasVisible)
        SendMessage(wnd, HIDE_WINDOW, 0, 0);
    wnd->rc.rt = (int) p1;
    wnd->rc.bt = (int) p2;
    wnd->ht = GetBottom(wnd)-GetTop(wnd)+1;
    wnd->wd = GetRight(wnd)-GetLeft(wnd)+1;

    if (wnd->condition == ISRESTORED)
        wnd->RestoredRC = WindowRect(wnd);

    rc = ClientRect(wnd);

	cwnd = FirstWindow(wnd);
	while (cwnd != NULL)	{
        if (cwnd->condition == ISMAXIMIZED)
            SendMessage(cwnd, SIZE, RectRight(rc), RectBottom(rc));
		cwnd = NextWindow(cwnd);
    }

    if (wasVisible)    {
        RECT nrc;
        SendMessage(wnd, SHOW_WINDOW, 0, 0);
        /* both the vacated and the newly covered areas may have
           changed the pixels saved by overlapping SAVESELF windows */
        nrc = ClipRect(wnd);
        InvalidateVideoSaves(oldrc, wnd);
        InvalidateVideoSaves(nrc, wnd);
    }
}

/* --------- CLOSE_WINDOW Message ---------- */
static void CloseWindowMsg(WINDOW wnd)
{
    WINDOW cwnd;
    wnd->condition = ISCLOSING;
    /* ----------- hide this window ------------ */
    SendMessage(wnd, HIDE_WINDOW, 0, 0);

    /* --- close the children of this window --- */
	cwnd = LastWindow(wnd);
	while (cwnd != NULL)	{
        if (inFocus == cwnd)
            inFocus = wnd;
        SendMessage(cwnd,CLOSE_WINDOW,0,0);
		cwnd = LastWindow(wnd);
    }

	/* ----- release captured resources ------ */
    if (wnd->PrevClock != NULL)
        SendMessage(wnd, RELEASE_CLOCK, 0, 0);
    if (wnd->PrevMouse != NULL)
        SendMessage(wnd, RELEASE_MOUSE, 0, 0);
    if (wnd->PrevKeyboard != NULL)
        SendMessage(wnd, RELEASE_KEYBOARD, 0, 0);

    /* --- change focus if this window had it -- */
    if (wnd == inFocus)
	    SetPrevFocus();
    /* -- free memory allocated to this window - */
    if (wnd->title != NULL)
        free(wnd->title);
    if (wnd->videosave != NULL)
        free(wnd->videosave);
    /* -- remove window from parent's list of children -- */
    RemoveWindow(wnd);
    if (wnd == inFocus)
        inFocus = NULL;
    free(wnd);
}

/* ---- Window-processing module for NORMAL window class ---- */
int NormalProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            CreateWindowMsg(wnd);
            break;
        case SHOW_WINDOW:
            ShowWindowMsg(wnd, p1, p2);
            break;
        case HIDE_WINDOW:
            HideWindowMsg(wnd);
            break;
        case DISPLAY_HELP:
            return DisplayHelp(wnd, (char *)p1);
        case INSIDE_WINDOW:
            return InsideWindow(wnd, (int) p1, (int) p2);
        case KEYBOARD:
            if (KeyboardMsg(wnd, p1, p2))
                return true;
            /* fall through */
        case ADDSTATUS:
        case SHIFT_CHANGED:
            if (GetParent(wnd) != NULL)
                PostMessage(GetParent(wnd), msg, p1, p2);
            break;
        case PAINT:
            if (isVisible(wnd))	{
				if (wnd->wasCleared)
					PaintUnderLappers(wnd);
				else
				{
					wnd->wasCleared = true;
	                ClearWindow(wnd, (RECT *)p1, ' ');
				}
			}
            break;
        case BORDER:
            if (isVisible(wnd))    {
                if (TestAttribute(wnd, HASBORDER))
                    RepaintBorder(wnd, (RECT *)p1);
                else if (TestAttribute(wnd, HASTITLEBAR))
                    DisplayTitle(wnd, (RECT *)p1);
            }
            break;
        case COMMAND:
            CommandMsg(wnd, p1);
            break;
        case SETFOCUS:
            SetFocusMsg(wnd, p1);
            break;
        case DOUBLE_CLICK:
            DoubleClickMsg(wnd, p1, p2);
            break;
        case LEFT_BUTTON:
            LeftButtonMsg(wnd, p1, p2);
            break;
        case CLICK:
            ClickMsg(wnd);
            break;
        case MOUSE_MOVED:
            if (MouseMovedMsg(wnd, p1, p2))
                return true;
            break;
        case BUTTON_RELEASED:
            if (WindowMoving || WindowSizing)    {
                if (WindowMoving)
                    PostMessage(wnd,MOVE,dwnd.rc.lf,dwnd.rc.tp);
                else
                    PostMessage(wnd,SIZE,dwnd.rc.rt,dwnd.rc.bt);
                TerminateMoveSize();
            }
            break;
        case MAXIMIZE:
            if (!TestAttribute(wnd, NOMAXIMIZE) &&
                    wnd->condition != ISMAXIMIZED)
                MaximizeMsg(wnd);
            break;
        case MINIMIZE:
            if (!TestAttribute(wnd, NOMINIMIZE) &&
                    wnd->condition != ISMINIMIZED)
                MinimizeMsg(wnd);
            break;
        case RESTORE:
            if (wnd->condition != ISRESTORED)    {
                if (wnd->oldcondition == ISMAXIMIZED)
                    SendMessage(wnd, MAXIMIZE, 0, 0);
                else
                    RestoreMsg(wnd);
            }
            break;
        case MOVE:
            MoveMsg(wnd, p1, p2);
            break;
        case SIZE:    {
            SizeMsg(wnd, p1, p2);
            break;
        }
        case CLOSE_WINDOW:
            CloseWindowMsg(wnd);
            break;
        case SCREEN_RESIZED:
            /* keep the window inside the new screen bounds */
            if (GetRight(wnd) >= SCREENWIDTH ||
                GetBottom(wnd) >= SCREENHEIGHT ||
                GetLeft(wnd) < 0 || GetTop(wnd) < 0)    {
                int cl = GetLeft(wnd), ct = GetTop(wnd);
                int rt = GetRight(wnd), bt = GetBottom(wnd);
                if (cl < 0) cl = 0;
                if (ct < 0) ct = 0;
                if (rt >= SCREENWIDTH) rt = SCREENWIDTH-1;
                if (bt >= SCREENHEIGHT) bt = SCREENHEIGHT-1;
                if (cl != GetLeft(wnd) || ct != GetTop(wnd))
                    SendMessage(wnd, MOVE, (PARAM)cl, (PARAM)ct);
                if (rt != GetRight(wnd) || bt != GetBottom(wnd))
                    SendMessage(wnd, SIZE, (PARAM)rt, (PARAM)bt);
            }
            break;
        default:
            break;
    }
    return true;
}
/* ---- compute lower right icon space in a rectangle ---- */
static RECT LowerRight(RECT prc)
{
    RECT rc;
    RectLeft(rc) = RectRight(prc) - ICONWIDTH;
    RectTop(rc) = RectBottom(prc) - ICONHEIGHT;
    RectRight(rc) = RectLeft(rc)+ICONWIDTH-1;
    RectBottom(rc) = RectTop(rc)+ICONHEIGHT-1;
    return rc;
}
/* ----- compute a position for a minimized window icon ---- */
static RECT PositionIcon(WINDOW wnd)
{
	WINDOW pwnd = GetParent(wnd);
    RECT rc;
    RectLeft(rc) = SCREENWIDTH-ICONWIDTH;
    RectTop(rc) = SCREENHEIGHT-ICONHEIGHT;
    RectRight(rc) = SCREENWIDTH-1;
    RectBottom(rc) = SCREENHEIGHT-1;
    if (pwnd != NULL)    {
        RECT prc = WindowRect(pwnd);
		WINDOW cwnd = FirstWindow(pwnd);
        rc = LowerRight(prc);
        /* - search for icon available location - */
		while (cwnd != NULL)	{
            if (cwnd->condition == ISMINIMIZED)    {
                RECT rc1;
                rc1 = WindowRect(cwnd);
                if (RectLeft(rc1) == RectLeft(rc) &&
                        RectTop(rc1) == RectTop(rc))    {
                    RectLeft(rc) -= ICONWIDTH;
                    RectRight(rc) -= ICONWIDTH;
                    if (RectLeft(rc) < RectLeft(prc)+1)   {
                        RectLeft(rc) =
                            RectRight(prc)-ICONWIDTH;
                        RectRight(rc) =
                            RectLeft(rc)+ICONWIDTH-1;
                        RectTop(rc) -= ICONHEIGHT;
                        RectBottom(rc) -= ICONHEIGHT;
                        if (RectTop(rc) < RectTop(prc)+1)
                            return LowerRight(prc);
                    }
                    break;
                }
            }
			cwnd = NextWindow(cwnd);
        }
    }
    return rc;
}
/* ----- terminate the move or size operation ----- */
static void TerminateMoveSize(void)
{
    px = py = -1;
    diff = 0;
    SendMessage(&dwnd, RELEASE_MOUSE, true, 0);
    SendMessage(&dwnd, RELEASE_KEYBOARD, true, 0);
    WindowMoving = WindowSizing = false;
}
/* ---- initialize the drag-tracking dummy window without drawing
       a ghost: window moves are applied to the real window live so
       its contents remain visible while dragging ---- */
static void  initdrag(WINDOW wnd)
{
    dwnd.rc = wnd->rc;
    dwnd.wd = WindowWidth(wnd);
    dwnd.ht = WindowHeight(wnd);
    dwnd.parent = GetParent(wnd);
}
/* ---- write the dummy window border for sizing ---- */
static void  sizeborder(WINDOW wnd, int rt, int bt)
{
    int leftmost = GetLeft(wnd)+10;
    int topmost = GetTop(wnd)+3;
    int bottommost = SCREENHEIGHT-1;
    int rightmost  = SCREENWIDTH-1;
    if (GetParent(wnd))    {
        bottommost = min(bottommost,
            GetClientBottom(GetParent(wnd)));
        rightmost  = min(rightmost,
            GetClientRight(GetParent(wnd)));
    }
    rt = min(rt, rightmost);
    bt = min(bt, bottommost);
    rt = max(rt, leftmost);
    bt = max(bt, topmost);
    SendMessage(NULL, MOUSE_CURSOR, rt, bt);

    if (rt != px || bt != py)    {
        px = rt;
        py = bt;
        /* resize the window itself so its contents adjust live;
           dwnd.rc tracks the drag size for the keyboard and
           button-release paths */
        SendMessage(wnd, SIZE, rt, bt);
        dwnd.rc.rt = rt;
        dwnd.rc.bt = bt;
        dwnd.wd = rt-dwnd.rc.lf+1;
        dwnd.ht = bt-dwnd.rc.tp+1;
    }
}
/* ----- adjust a rectangle to include the shadow ----- */
static RECT adjShadow(WINDOW wnd)
{
    RECT rc;
    rc = wnd->rc;
    if (TestAttribute(wnd, SHADOW))    {
        /* the shadow reaches two columns past the right edge and
           one row below (over-covering the stepped L's empty
           bottom-left cells is harmless) */
        RectRight(rc) = min(RectRight(rc)+2, SCREENWIDTH-1);
        if (RectBottom(rc) < SCREENHEIGHT-1)
            RectBottom(rc)++;
    }
    return rc;
}
/* --- repaint a rectangular subsection of a window --- */
static void  PaintOverLap(WINDOW wnd, RECT rc)
{
    if (isVisible(wnd))    {
        int isBorder, isTitle, isData;
        isBorder = isTitle = false;
        isData = true;
        if (TestAttribute(wnd, HASBORDER))    {
            isBorder =  RectLeft(rc) == 0 &&
                        RectTop(rc) < WindowHeight(wnd);
            isBorder |= RectLeft(rc) < WindowWidth(wnd) &&
                        RectRight(rc) >= WindowWidth(wnd)-1 &&
                        RectTop(rc) < WindowHeight(wnd);
            isBorder |= RectTop(rc) == 0 &&
                        RectLeft(rc) < WindowWidth(wnd);
            isBorder |= RectTop(rc) < WindowHeight(wnd) &&
                        RectBottom(rc) >= WindowHeight(wnd)-1 &&
                        RectLeft(rc) < WindowWidth(wnd);
        }
        else if (TestAttribute(wnd, HASTITLEBAR))
            isTitle = RectTop(rc) == 0 &&
                      RectRight(rc) > 0 &&
                      RectLeft(rc)<WindowWidth(wnd)-BorderAdj(wnd);

        if (RectLeft(rc) >= WindowWidth(wnd)-BorderAdj(wnd))
            isData = false;
        if (RectTop(rc) >= WindowHeight(wnd)-BottomBorderAdj(wnd))
            isData = false;
        if (TestAttribute(wnd, HASBORDER))    {
            if (RectRight(rc) == 0)
                isData = false;
            if (RectBottom(rc) == 0)
                isData = false;
        }
        if (TestAttribute(wnd, SHADOW))
            /* shadow columns reach WindowWidth+1 in window-relative
               coords: treat both as border zone */
            isBorder |= RectRight(rc) >= WindowWidth(wnd) ||
                        RectBottom(rc) == WindowHeight(wnd);
        if (isData)	{
			wnd->wasCleared = false;
            SendMessage(wnd, PAINT, (PARAM) &rc, true);
		}
        if (isBorder)
            SendMessage(wnd, BORDER, (PARAM) &rc, 0);
        else if (isTitle)
            DisplayTitle(wnd, &rc);
    }
}
/* ------ paint the part of a window that is overlapped
            by another window that is being hidden ------- */
static void PaintOver(WINDOW wnd)
{
    RECT wrc, rc;
    wrc = adjShadow(HiddenWindow);
    rc = adjShadow(wnd);
    rc = subRectangle(rc, wrc);
    if (ValidRect(rc))
        PaintOverLap(wnd, RelativeWindowRect(wnd, rc));
}
/* --- paint the overlapped parts of all children --- */
static void PaintOverChildren(WINDOW pwnd)
{
    WINDOW cwnd = FirstWindow(pwnd);
    while (cwnd != NULL)    {
        if (cwnd != HiddenWindow)    {
            PaintOver(cwnd);
            PaintOverChildren(cwnd);
        }
        cwnd = NextWindow(cwnd);
    }
}
/* -- recursive overlapping paint of parents -- */
static void PaintOverParents(WINDOW wnd)
{
    WINDOW pwnd = GetParent(wnd);
    if (pwnd != NULL)    {
        PaintOverParents(pwnd);
        PaintOver(pwnd);
        PaintOverChildren(pwnd);
    }
}
/* - paint the parts of all windows that a window is over - */
static void  PaintOverLappers(WINDOW wnd)
{
    HiddenWindow = wnd;
    PaintOverParents(wnd);
}
/* --- paint those parts of a window that are overlapped --- */
static void  PaintUnderLappers(WINDOW wnd)
{
    WINDOW hwnd = NextWindow(wnd);
    while (hwnd != NULL)    {
        /* ------- test only at document window level ------ */
        WINDOW pwnd = GetParent(hwnd);
/*        if (pwnd == NULL || GetClass(pwnd) == APPLICATION)  */  {
            /* ---- don't bother testing self ----- */
            if (isVisible(hwnd) && hwnd != wnd)    {
                /* --- see if other window is descendent --- */
                while (pwnd != NULL)    {
                    if (pwnd == wnd)
                        break;
                    pwnd = GetParent(pwnd);
                }
                /* ----- don't test descendent overlaps ----- */
                if (pwnd == NULL)    {
                    /* -- see if other window is ancestor --- */
                    pwnd = GetParent(wnd);
                    while (pwnd != NULL)    {
                        if (pwnd == hwnd)
                            break;
                        pwnd = GetParent(pwnd);
                    }
                    /* --- don't test ancestor overlaps --- */
                    if (pwnd == NULL)    {
                        HiddenWindow = GetAncestor(hwnd);
                        ClearVisible(HiddenWindow);
                        PaintOver(wnd);
                        SetVisible(HiddenWindow);
                    }
                }
            }
        }
        hwnd = NextWindow(hwnd);
    }
    /* --------- repaint all children of this window
        the same way ----------- */
    hwnd = FirstWindow(wnd);
    while (hwnd != NULL)    {
        PaintUnderLappers(hwnd);
        hwnd = NextWindow(hwnd);
    }
}

/* ----- test if screen coordinates are in a window ---- */
static bool InsideWindow(WINDOW wnd, int x, int y)
{
    RECT rc;
    rc = WindowRect(wnd);
    if (!TestAttribute(wnd, NOCLIP))    {
        WINDOW pwnd = GetParent(wnd);
        while (pwnd != NULL)    {
            rc = subRectangle(rc, ClientRect(pwnd));
            pwnd = GetParent(pwnd);
        }
    }
    return InsideRect(x, y, rc);
}

bool isDerivedFrom(WINDOW wnd, CLASS Class)
{
    CLASS tclass = GetClass(wnd);
    while ((int)tclass != -1)    {
        if (tclass == Class)
            return true;
        tclass = (classdefs[tclass].base);
    }
    return false;
}

/* -- find the oldest document window ancestor of a window -- */
WINDOW GetAncestor(WINDOW wnd)
{
    if (wnd != NULL)    {
        while (GetParent(wnd) != NULL)    {
            if (GetClass(GetParent(wnd)) == APPLICATION)
                break;
            wnd = GetParent(wnd);
        }
    }
    return wnd;
}

bool isVisible(WINDOW wnd)
{
    while (wnd != NULL)    {
        if (isHidden(wnd))
            return false;
        wnd = GetParent(wnd);
    }
    return true;
}

/* -- adjust a window's rectangle to clip it to its parent - */
static RECT  ClipRect(WINDOW wnd)
{
    RECT rc;
    rc = WindowRect(wnd);
    if (TestAttribute(wnd, SHADOW))    {
        RectBottom(rc)++;
        RectRight(rc) = min(RectRight(rc)+2, SCREENWIDTH-1);
    }
	return ClipRectangle(wnd, rc);
}

/* -- get the video memory that is to be used by a window -- */
static void GetVideoBuffer(WINDOW wnd)
{
    RECT rc;
    int ht;
    int wd;

    rc = ClipRect(wnd);
    ht = RectBottom(rc) - RectTop(rc) + 1;
    wd = RectRight(rc) - RectLeft(rc) + 1;
    wnd->videosave = DFrealloc(wnd->videosave, (ht * wd * 2));
    getvideo(rc, wnd->videosave);
    wnd->videosave_rc = rc;
    wnd->videosave_w = SCREENWIDTH;
    wnd->videosave_h = SCREENHEIGHT;
}

/* -- put the video memory that is used by a window -- */
static void PutVideoBuffer(WINDOW wnd)
{
    if (wnd->videosave != NULL)    {
    	RECT rc;
    	rc = ClipRect(wnd);
    	storevideo(rc, wnd->videosave);
    	free(wnd->videosave);
    	wnd->videosave = NULL;
	}
}

/* ------- return true if awnd is an ancestor of wnd ------- */
bool isAncestor(WINDOW wnd, WINDOW awnd)
{
	while (wnd != NULL)	{
		if (wnd == awnd)
			return true;
		wnd = GetParent(wnd);
	}
	return false;
}
