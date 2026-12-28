/* ------------- normal.c ------------ */

#include "dflat.h"

static WINDOW df_window_get_ancestor(WINDOW);
static void PaintOverLappers(WINDOW wnd);
static void PaintUnderLappers(WINDOW wnd);

static bool InsideWindow(WINDOW, int, int);
static RECT ClipRect(WINDOW);
static void TerminateMoveSize(void);
static void GetVideoBuffer(WINDOW);
static void PutVideoBuffer(WINDOW);
void df_window_invalidate_video_saves(RECT, WINDOW);
static RECT PositionIcon(WINDOW);
static void initdrag(WINDOW);
static void sizeborder(WINDOW, int, int);
static int px = -1, py = -1;
static int diff;
static RECT MoveOrigRC;
static struct window dwnd = {.Class = DUMMY, .title = NULL, .wndproc = df_normal_wndproc, .rc = {-1, -1, -1, -1}};
/* -------- array of class definitions -------- */
static CLASSDEFS classdefs[] = {
#undef ClassDef
#define ClassDef(c, b, p, a) {b, p, a},
#include "classes.h"
};
static WINDOW HiddenWindow;

/* --------- CREATE_WINDOW Message ---------- */
static void CreateWindowMsg(WINDOW wnd) {
    df_list_append_window(wnd);
    if (!df_msg_send(NULL, MOUSE_INSTALLED, 0, 0))
        df_window_clear_attrib(wnd, VSCROLLBAR | HSCROLLBAR);
    if (df_window_test_attrib(wnd, SAVESELF) && df_window_is_visible(wnd))
        GetVideoBuffer(wnd);
}

/* --------- SHOW_WINDOW Message ---------- */
static void ShowWindowMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    if (df_window_parent(wnd) == NULL || df_window_is_visible(df_window_parent(wnd))) {
        WINDOW cwnd;
        /* capture only on a hidden->visible transition: a window
           that is already visible has its own pixels on the screen,
           so "what is underneath" can no longer be read - capturing
           now would save the window itself and hide would restore
           a ghost of it (e.g. SHOW_WINDOW sent to an already-visible
           dialog when focus returns from a nested dialog) */
        if (df_window_test_attrib(wnd, SAVESELF) && wnd->videosave == NULL && !df_window_is_visible(wnd))
            GetVideoBuffer(wnd);
        df_window_set_visible(wnd);
        /* a shown window's pixels may have been overwritten by an
           ancestor's repaint (e.g. the application window clearing its
           client area on SIZE): force a full clear+repaint instead of
           the wasCleared/ PaintUnderLappers path, which preserves
           overlapping windows but does not redraw this window's own
           df_video_state()->background */
        wnd->wasCleared = false;
        df_msg_send(wnd, PAINT, 0, true);
        df_msg_send(wnd, BORDER, 0, 0);
        /* this window now covers part of the screen: saved video
           buffers of overlapping SAVESELF windows are stale */
        df_window_invalidate_video_saves(ClipRect(wnd), wnd);
        /* --- show the children of this window --- */
        cwnd = df_window_first_child(wnd);
        while (cwnd != NULL) {
            if (cwnd->condition != ISCLOSING)
                df_msg_send(cwnd, SHOW_WINDOW, p1, p2);
            cwnd = df_window_next_sibling(cwnd);
        }
    }
}

/* -- true when a window's saved video buffer still matches what
   is on the screen: the window must not have moved or been clipped
   differently, and the text grid must not have been resized since
   the buffer was captured. A stale buffer would restore pixels
   that no longer reflect the windows underneath (e.g. after an
   application window resize) */
static bool VideoSaveValid(WINDOW wnd) {
    RECT rc;
    if (wnd->videosave == NULL || wnd->videosave_w != df_screen_get_width() || wnd->videosave_h != df_screen_get_height())
        return false;
    rc = ClipRect(wnd);
    return df_rect_left(rc) == df_rect_left(wnd->videosave_rc) && df_rect_top(rc) == df_rect_top(wnd->videosave_rc) &&
           df_rect_right(rc) == df_rect_right(wnd->videosave_rc) && df_rect_bottom(rc) == df_rect_bottom(wnd->videosave_rc);
}

/* -- free the saved video buffers of SAVESELF windows whose saved
   area intersects rc: the pixels they captured may no longer be what
   is underneath them because a window moved, resized, or was shown
   or hidden over the same screen area. The window that caused the
   change and its ancestors are skipped: its own buffer is managed
   by its hide/show, and ancestors sit below it in the stacking
   order so their saved areas are unaffected -- */
static void InvalidateVideoSaveIn(WINDOW wnd, RECT rc, WINDOW skip) {
    WINDOW cwnd;
    if (wnd != skip && !df_window_is_ancestor(skip, wnd) && df_window_test_attrib(wnd, SAVESELF) && wnd->videosave != NULL) {
        RECT vrc = wnd->videosave_rc;
        if (df_rect_left(rc) <= df_rect_right(vrc) && df_rect_right(rc) >= df_rect_left(vrc) && df_rect_top(rc) <= df_rect_bottom(vrc) &&
            df_rect_bottom(rc) >= df_rect_top(vrc)) {
            free(wnd->videosave);
            wnd->videosave = NULL;
        }
    }
    cwnd = df_window_first_child(wnd);
    while (cwnd != NULL) {
        InvalidateVideoSaveIn(cwnd, rc, skip);
        cwnd = df_window_next_sibling(cwnd);
    }
}

void df_window_invalidate_video_saves(RECT rc, WINDOW skip) {
    if (df_app_state()->window != NULL)
        InvalidateVideoSaveIn(df_app_state()->window, rc, skip);
}

/* --------- HIDE_WINDOW Message ---------- */
static void HideWindowMsg(WINDOW wnd) {
    if (df_window_is_visible(wnd)) {
        df_window_clear_visible(wnd);
        /* --- paint what this window covered --- */
        if (df_window_test_attrib(wnd, SAVESELF) && VideoSaveValid(wnd))
            PutVideoBuffer(wnd);
        else {
            if (wnd->videosave != NULL) {
                free(wnd->videosave);
                wnd->videosave = NULL;
            }
            PaintOverLappers(wnd);
        }
        /* the repaint under this window may have changed the pixels
           saved by other SAVESELF windows */
        df_window_invalidate_video_saves(ClipRect(wnd), wnd);
        wnd->wasCleared = false;
    }
}

/* --------- KEYBOARD Message ---------- */
static bool KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    if (df_window_state()->moving || df_window_state()->sizing) {
        /* -- move or size a window with keyboard -- */
        int x, y;
        x = df_window_state()->moving ? df_window_left(&dwnd) : df_window_right(&dwnd);
        y = df_window_state()->moving ? df_window_top(&dwnd) : df_window_bottom(&dwnd);
        switch ((int)p1) {
        case ESC:
            if (df_window_state()->moving)
                df_msg_send(wnd, MOVE, MoveOrigRC.lf, MoveOrigRC.tp);
            else if (df_window_state()->sizing)
                df_msg_send(wnd, SIZE, MoveOrigRC.rt, MoveOrigRC.bt);
            TerminateMoveSize();
            return true;
        case UP:
            --y;
            break;
        case DN:
            if (y < df_screen_get_height() - 1)
                y++;
            break;
        case FWD:
            if (x < df_screen_get_width() - 1)
                x++;
            break;
        case BS:
            --x;
            break;
        case '\r':
            df_msg_send(wnd, BUTTON_RELEASED, x, y);
            /* fall through */
        default:
            return true;
        }
        /* -- use the mouse functions to move/size - */
        df_msg_send(wnd, MOUSE_CURSOR, x, y);
        df_msg_send(wnd, MOUSE_MOVED, x, y);
        return true;
    }
    switch ((int)p1) {
    case F1:
        df_msg_send(wnd, COMMAND, ID_HELP, 0);
        return true;
    case ' ':
        if ((int)p2 & ALTKEY)
            if (df_window_test_attrib(wnd, HASTITLEBAR))
                if (df_window_test_attrib(wnd, CONTROLBOX))
                    df_menu_build_system(wnd);
        return true;
    case CTRL_F4:
        if (df_window_test_attrib(wnd, CONTROLBOX)) {
            df_msg_send(wnd, CLOSE_WINDOW, 0, 0);
            df_list_skip_app_controls();
            return true;
        }
        break;
    default:
        break;
    }
    return false;
}

/* --------- COMMAND Message ---------- */
static void CommandMsg(WINDOW wnd, PARAM p1) {
    switch ((int)p1) {
    case ID_HELP:
        df_help_display(wnd, df_class_names()[df_window_class(wnd)]);
        break;
    case ID_SYSRESTORE:
        df_msg_send(wnd, RESTORE, 0, 0);
        break;
    case ID_SYSMOVE:
        df_msg_send(wnd, CAPTURE_MOUSE, true, (PARAM)&dwnd);
        df_msg_send(wnd, CAPTURE_KEYBOARD, true, (PARAM)&dwnd);
        df_msg_send(wnd, MOUSE_CURSOR, df_window_left(wnd), df_window_top(wnd));
        MoveOrigRC = wnd->rc;
        initdrag(wnd);
        df_window_state()->moving = true;
        break;
    case ID_SYSSIZE:
        df_msg_send(wnd, CAPTURE_MOUSE, true, (PARAM)&dwnd);
        df_msg_send(wnd, CAPTURE_KEYBOARD, true, (PARAM)&dwnd);
        df_msg_send(wnd, MOUSE_CURSOR, df_window_right(wnd), df_window_bottom(wnd));
        MoveOrigRC = wnd->rc;
        initdrag(wnd);
        df_window_state()->sizing = true;
        break;
    case ID_SYSMINIMIZE:
        df_msg_send(wnd, MINIMIZE, 0, 0);
        break;
    case ID_SYSMAXIMIZE:
        df_msg_send(wnd, MAXIMIZE, 0, 0);
        break;
    case ID_SYSCLOSE:
        df_msg_send(wnd, CLOSE_WINDOW, 0, 0);
        df_list_skip_app_controls();
        break;
    default:
        break;
    }
}

/* --------- SETFOCUS Message ---------- */
static void SetFocusMsg(WINDOW wnd, PARAM p1) {
    RECT rc = {0, 0, 0, 0};
    if (p1 && wnd != NULL && df_window_state()->focus != wnd) {
        WINDOW This, thispar;
        WINDOW that = NULL, thatpar = NULL;

        WINDOW cwnd = wnd, fwnd = df_window_parent(wnd);
        /* ---- post focus in ancestors ---- */
        while (fwnd != NULL) {
            fwnd->childfocus = cwnd;
            cwnd = fwnd;
            fwnd = df_window_parent(fwnd);
        }
        /* ---- de-post focus in self and children ---- */
        fwnd = wnd;
        while (fwnd != NULL) {
            cwnd = fwnd->childfocus;
            fwnd->childfocus = NULL;
            fwnd = cwnd;
        }

        This = wnd;
        that = thatpar = df_window_state()->focus;

        /* ---- find common ancestor of prev focus and this window --- */
        while (thatpar != NULL) {
            thispar = wnd;
            while (thispar != NULL) {
                if (This == df_msg_state()->capture_mouse || This == df_msg_state()->capture_keyboard) {
                    /* ---- don't repaint if this window has capture ---- */
                    that = thatpar = NULL;
                    break;
                }
                if (thispar == thatpar) {
                    /* ---- don't repaint if SAVESELF window had focus ---- */
                    if (This != that && df_window_test_attrib(that, SAVESELF))
                        that = thatpar = NULL;
                    break;
                }
                This = thispar;
                thispar = df_window_parent(thispar);
            }
            if (thispar != NULL)
                break;
            that = thatpar;
            thatpar = df_window_parent(thatpar);
        }
        if (df_window_state()->focus != NULL)
            df_msg_send(df_window_state()->focus, SETFOCUS, false, 0);
        df_window_state()->focus = wnd;
        if (that != NULL && df_window_is_visible(wnd)) {
            rc = df_rect_sub(df_window_rect(that), df_window_rect(This));
            if (!df_rect_valid(rc)) {
                if (df_app_state()->window != NULL) {
                    WINDOW fwnd = df_window_first_child(df_app_state()->window);
                    while (fwnd != NULL) {
                        if (!df_window_is_ancestor(wnd, fwnd)) {
                            rc = df_rect_sub(df_window_rect(wnd), df_window_rect(fwnd));
                            if (df_rect_valid(rc))
                                break;
                        }
                        fwnd = df_window_next_sibling(fwnd);
                    }
                }
            }
        }
        if (that != NULL && !df_rect_valid(rc) && df_window_is_visible(wnd))
            This = NULL;
        df_list_refocus(wnd);
        if (This != NULL && (!df_window_is_visible(This) || !df_window_test_attrib(This, SAVESELF))) {
            wnd->wasCleared = false;
            df_msg_send(This, SHOW_WINDOW, 0, 0);
        } else if (!df_window_is_visible(wnd))
            df_msg_send(wnd, SHOW_WINDOW, 0, 0);
        else
            df_msg_send(wnd, BORDER, 0, 0);
    } else if (!p1 && df_window_state()->focus == wnd) {
        /* -------- clearing focus --------- */
        df_window_state()->focus = NULL;
        df_msg_send(wnd, BORDER, 0, 0);
    }
}

/* --------- DOUBLE_CLICK Message ---------- */
static void DoubleClickMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    int mx = (int)p1 - df_window_left(wnd);
    int my = (int)p2 - df_window_top(wnd);
    if (!df_window_state()->sizing && !df_window_state()->moving) {
        if (df_window_hit_control_box(wnd, mx, my)) {
            df_msg_post(wnd, CLOSE_WINDOW, 0, 0);
            df_list_skip_app_controls();
        }
    }
}

/* Pending titlebar-box action armed by LEFT_BUTTON and fired by
   CLICK (press + release inside the same window). ClickBoxWnd
   guards against a stale action leaking into another window's
   CLICK (e.g. a BOX control forwarding the press to its dialog). */
enum ClickBoxAction { CLICK_NONE, CLICK_SYSMENU, CLICK_RESTORE, CLICK_MAXIMIZE, CLICK_MINIMIZE };

static WINDOW ClickBoxWnd;
static int ClickBox = CLICK_NONE;

/* --------- LEFT_BUTTON Message ---------- */
static void LeftButtonMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    int mx = (int)p1 - df_window_left(wnd);
    int my = (int)p2 - df_window_top(wnd);
    if (df_window_state()->sizing || df_window_state()->moving)
        return;
    ClickBoxWnd = wnd;
    ClickBox = CLICK_NONE;
    if (df_window_hit_control_box(wnd, mx, my)) {
        ClickBox = CLICK_SYSMENU;
        return;
    }
    if (my == 0 && mx > -1 && mx < df_window_width(wnd)) {
        /* ---------- hit the top border -------- */
        if (df_window_test_attrib(wnd, MINMAXBOX) && df_window_test_attrib(wnd, HASTITLEBAR)) {
            if (mx == df_window_width(wnd) - 2) {
                if (wnd->condition != ISRESTORED)
                    /* --- hit the restore box --- */
                    ClickBox = CLICK_RESTORE;
                else if (!df_window_test_attrib(wnd, NOMAXIMIZE))
                    /* --- hit the maximize box --- */
                    ClickBox = CLICK_MAXIMIZE;
                return;
            }
            if (mx == df_window_width(wnd) - 3) {
                /* --- hit the minimize box --- */
                if (wnd->condition != ISMINIMIZED && !df_window_test_attrib(wnd, NOMINIMIZE))
                    ClickBox = CLICK_MINIMIZE;
                return;
            }
        }
        if (wnd->condition == ISMAXIMIZED)
            return;
        if (df_window_test_attrib(wnd, MOVEABLE)) {
            df_window_state()->moving = true;
            px = mx;
            py = my;
            diff = (int)mx;
            MoveOrigRC = wnd->rc;
            initdrag(wnd);
            df_msg_send(wnd, CAPTURE_MOUSE, true, (PARAM)&dwnd);
        }
        return;
    }
    if (mx == df_window_width(wnd) - 1 && my == df_window_height(wnd) - 1) {
        /* ------- hit the resize corner ------- */
        if (wnd->condition == ISMINIMIZED)
            return;
        if (!df_window_test_attrib(wnd, SIZEABLE))
            return;
        if (wnd->condition == ISMAXIMIZED) {
            if (df_window_parent(wnd) == NULL)
                return;
            if (df_window_test_attrib(df_window_parent(wnd), HASBORDER))
                return;
            /* ----- resizing a maximized window over a
                    borderless parent ----- */
            wnd = df_window_parent(wnd);
            if (!df_window_test_attrib(wnd, SIZEABLE))
                return;
        }
        df_window_state()->sizing = true;
        MoveOrigRC = wnd->rc;
        initdrag(wnd);
        df_msg_send(wnd, CAPTURE_MOUSE, true, (PARAM)&dwnd);
    }
}

/* --------- CLICK Message ---------- */
static void ClickMsg(WINDOW wnd) {
    if (wnd != ClickBoxWnd)
        return;
    switch (ClickBox) {
    case CLICK_SYSMENU:
        df_menu_build_system(wnd);
        break;
    case CLICK_RESTORE:
        df_msg_send(wnd, RESTORE, 0, 0);
        break;
    case CLICK_MAXIMIZE:
        df_msg_send(wnd, MAXIMIZE, 0, 0);
        break;
    case CLICK_MINIMIZE:
        df_msg_send(wnd, MINIMIZE, 0, 0);
        break;
    default:
        break;
    }
    ClickBox = CLICK_NONE;
}

/* --------- MOUSE_MOVED Message ---------- */
static bool MouseMovedMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    if (df_window_state()->moving) {
        int leftmost = 0, topmost = 0, bottommost = df_screen_get_height() - 2, rightmost = df_screen_get_width() - 2;
        int x = (int)p1 - diff;
        int y = (int)p2;
        if (df_window_parent(wnd) != NULL) {
            WINDOW wnd1 = df_window_parent(wnd);
            /* the top is a hard limit at the parent's client top
               (below the menu bar, or the screen top when there is
               none) for every window, NOCLIP included, so the title
               bar always stays grabbable and no window can be dragged
               onto the menu bar */
            topmost = df_window_client_top(wnd1);
            if (!df_window_test_attrib(wnd, NOCLIP)) {
                leftmost = df_window_client_left(wnd1);
                bottommost = df_window_client_bottom(wnd1);
                rightmost = df_window_client_right(wnd1);
            }
        }
        /* windows may hang partially off the left edge, mirroring the
           right/bottom behavior */
        leftmost -= df_window_width(wnd) - 2;
        if (x < leftmost || x > rightmost || y < topmost || y > bottommost) {
            x = df_max(x, leftmost);
            x = df_min(x, rightmost);
            y = df_max(y, topmost);
            y = df_min(y, bottommost);
            df_msg_send(NULL, MOUSE_CURSOR, x + diff, y);
        }
        if (x != px || y != py) {
            px = x;
            py = y;
            /* move the window itself so its contents are visible
               while dragging; dwnd.rc tracks the drag position for
               the keyboard and button-release paths */
            df_msg_send(wnd, MOVE, x, y);
            dwnd.rc.lf = x;
            dwnd.rc.tp = y;
            dwnd.rc.rt = x + df_window_width(wnd) - 1;
            dwnd.rc.bt = y + df_window_height(wnd) - 1;
        }
        return true;
    }
    if (df_window_state()->sizing) {
        sizeborder(wnd, (int)p1, (int)p2);
        return true;
    }
    return false;
}

/* --------- MAXIMIZE Message ---------- */
static void MaximizeMsg(WINDOW wnd) {
    RECT rc = {0, 0, 0, 0};
    RECT holdrc;
    holdrc = wnd->RestoredRC;
    rc.rt = df_screen_get_width() - 1;
    rc.bt = df_screen_get_height() - 1;
    if (df_window_parent(wnd))
        rc = df_rect_client(df_window_parent(wnd));
    wnd->oldcondition = wnd->condition;
    wnd->condition = ISMAXIMIZED;
    wnd->wasCleared = false;
    df_msg_send(wnd, HIDE_WINDOW, 0, 0);
    df_msg_send(wnd, MOVE, df_rect_left(rc), df_rect_top(rc));
    df_msg_send(wnd, SIZE, df_rect_right(rc), df_rect_bottom(rc));
    if (wnd->restored_attrib == 0)
        wnd->restored_attrib = wnd->attrib;
    df_window_clear_attrib(wnd, SHADOW);
    df_msg_send(wnd, SHOW_WINDOW, 0, 0);
    wnd->RestoredRC = holdrc;
}

/* --------- MINIMIZE Message ---------- */
static void MinimizeMsg(WINDOW wnd) {
    RECT rc;
    RECT holdrc;

    holdrc = wnd->RestoredRC;
    rc = PositionIcon(wnd);
    wnd->oldcondition = wnd->condition;
    wnd->condition = ISMINIMIZED;
    wnd->wasCleared = false;
    df_msg_send(wnd, HIDE_WINDOW, 0, 0);
    df_msg_send(wnd, MOVE, df_rect_left(rc), df_rect_top(rc));
    df_msg_send(wnd, SIZE, df_rect_right(rc), df_rect_bottom(rc));
    if (wnd == df_window_state()->focus)
        df_list_set_next_focus();
    if (wnd->restored_attrib == 0)
        wnd->restored_attrib = wnd->attrib;
    df_window_clear_attrib(wnd, SHADOW | SIZEABLE | HASMENUBAR | VSCROLLBAR | HSCROLLBAR);
    df_msg_send(wnd, SHOW_WINDOW, 0, 0);
    wnd->RestoredRC = holdrc;
}

/* --------- RESTORE Message ---------- */
static void RestoreMsg(WINDOW wnd) {
    RECT holdrc;
    holdrc = wnd->RestoredRC;
    wnd->oldcondition = wnd->condition;
    wnd->condition = ISRESTORED;
    wnd->wasCleared = false;
    df_msg_send(wnd, HIDE_WINDOW, 0, 0);
    wnd->attrib = wnd->restored_attrib;
    wnd->restored_attrib = 0;
    df_msg_send(wnd, MOVE, wnd->RestoredRC.lf, wnd->RestoredRC.tp);
    wnd->RestoredRC = holdrc;
    df_msg_send(wnd, SIZE, wnd->RestoredRC.rt, wnd->RestoredRC.bt);
    if (wnd != df_window_state()->focus)
        df_msg_send(wnd, SETFOCUS, true, 0);
    else
        df_msg_send(wnd, SHOW_WINDOW, 0, 0);
}

/* --------- MOVE Message ---------- */
static void MoveMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    WINDOW cwnd;
    WINDOW app = df_app_state()->window;
    bool wasVisible = df_window_is_visible(wnd);
    RECT oldrc = {0, 0, 0, 0};
    int xdif, ydif;

    /* app-level windows may not be moved onto or above the menu
       bar: keep the top edge inside the client area. Child windows
       and the bar windows themselves are exempt -- children move
       with their parent. Without a menu bar there is no top limit
       and windows may hang partially off the top edge. */
    if (app != NULL && df_window_parent(wnd) == app && df_window_class(wnd) != MENUBAR && df_window_class(wnd) != STATUSBAR &&
        df_window_test_attrib(app, HASMENUBAR) && (int)p2 < df_window_client_top(app))
        p2 = df_window_client_top(app);

    xdif = (int)p1 - wnd->rc.lf;
    ydif = (int)p2 - wnd->rc.tp;

    if (xdif == 0 && ydif == 0)
        return;
    if (wasVisible)
        oldrc = ClipRect(wnd);
    wnd->wasCleared = false;
    if (wasVisible)
        df_msg_send(wnd, HIDE_WINDOW, 0, 0);
    wnd->rc.lf = (int)p1;
    wnd->rc.tp = (int)p2;
    wnd->rc.rt = df_window_left(wnd) + df_window_width(wnd) - 1;
    wnd->rc.bt = df_window_top(wnd) + df_window_height(wnd) - 1;
    if (wnd->condition == ISRESTORED)
        wnd->RestoredRC = wnd->rc;

    cwnd = df_window_first_child(wnd);
    while (cwnd != NULL) {
        df_msg_send(cwnd, MOVE, cwnd->rc.lf + xdif, cwnd->rc.tp + ydif);
        cwnd = df_window_next_sibling(cwnd);
    }
    if (wasVisible) {
        RECT nrc;
        df_msg_send(wnd, SHOW_WINDOW, 0, 0);
        /* both the vacated and the newly covered areas may have
           changed the pixels saved by overlapping SAVESELF windows */
        nrc = ClipRect(wnd);
        df_window_invalidate_video_saves(oldrc, wnd);
        df_window_invalidate_video_saves(nrc, wnd);
    }
}

/* --------- SIZE Message ---------- */
static void SizeMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    bool wasVisible = df_window_is_visible(wnd);
    WINDOW cwnd;
    RECT rc;
    RECT oldrc = {0, 0, 0, 0};
    int xdif = (int)p1 - wnd->rc.rt;
    int ydif = (int)p2 - wnd->rc.bt;

    if (xdif == 0 && ydif == 0)
        return;
    if (wasVisible)
        oldrc = ClipRect(wnd);
    wnd->wasCleared = false;
    if (wasVisible)
        df_msg_send(wnd, HIDE_WINDOW, 0, 0);
    wnd->rc.rt = (int)p1;
    wnd->rc.bt = (int)p2;
    wnd->ht = df_window_bottom(wnd) - df_window_top(wnd) + 1;
    wnd->wd = df_window_right(wnd) - df_window_left(wnd) + 1;

    if (wnd->condition == ISRESTORED)
        wnd->RestoredRC = df_window_rect(wnd);

    rc = df_rect_client(wnd);

    cwnd = df_window_first_child(wnd);
    while (cwnd != NULL) {
        if (cwnd->condition == ISMAXIMIZED)
            df_msg_send(cwnd, SIZE, df_rect_right(rc), df_rect_bottom(rc));
        cwnd = df_window_next_sibling(cwnd);
    }

    if (wasVisible) {
        RECT nrc;
        df_msg_send(wnd, SHOW_WINDOW, 0, 0);
        /* both the vacated and the newly covered areas may have
           changed the pixels saved by overlapping SAVESELF windows */
        nrc = ClipRect(wnd);
        df_window_invalidate_video_saves(oldrc, wnd);
        df_window_invalidate_video_saves(nrc, wnd);
    }
}

/* --------- CLOSE_WINDOW Message ---------- */
static void CloseWindowMsg(WINDOW wnd) {
    WINDOW cwnd;
    wnd->condition = ISCLOSING;
    /* ----------- hide this window ------------ */
    df_msg_send(wnd, HIDE_WINDOW, 0, 0);

    /* --- close the children of this window --- */
    cwnd = df_window_last_child(wnd);
    while (cwnd != NULL) {
        if (df_window_state()->focus == cwnd)
            df_window_state()->focus = wnd;
        df_msg_send(cwnd, CLOSE_WINDOW, 0, 0);
        cwnd = df_window_last_child(wnd);
    }

    /* ----- release captured resources ------ */
    if (wnd->PrevClock != NULL)
        df_msg_send(wnd, RELEASE_CLOCK, 0, 0);
    if (wnd->PrevMouse != NULL)
        df_msg_send(wnd, RELEASE_MOUSE, 0, 0);
    if (wnd->PrevKeyboard != NULL)
        df_msg_send(wnd, RELEASE_KEYBOARD, 0, 0);

    /* --- change focus if this window had it -- */
    if (wnd == df_window_state()->focus)
        df_list_set_prev_focus();
    /* -- free memory allocated to this window - */
    if (wnd->title != NULL)
        free(wnd->title);
    if (wnd->videosave != NULL)
        free(wnd->videosave);
    /* -- remove window from parent's list of children -- */
    df_list_remove_window(wnd);
    if (wnd == df_window_state()->focus)
        df_window_state()->focus = NULL;
    free(wnd);
}

/* ---- Window-processing module for NORMAL window class ---- */
int df_normal_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    switch (msg) {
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
        return df_help_display(wnd, (char *)p1);
    case INSIDE_WINDOW:
        return InsideWindow(wnd, (int)p1, (int)p2);
    case KEYBOARD:
        if (KeyboardMsg(wnd, p1, p2))
            return true;
        /* fall through */
    case ADDSTATUS:
    case SHIFT_CHANGED:
        if (df_window_parent(wnd) != NULL)
            df_msg_post(df_window_parent(wnd), msg, p1, p2);
        break;
    case PAINT:
        if (df_window_is_visible(wnd)) {
            if (wnd->wasCleared)
                PaintUnderLappers(wnd);
            else {
                wnd->wasCleared = true;
                df_window_clear(wnd, (RECT *)p1, ' ');
            }
        }
        break;
    case BORDER:
        if (df_window_is_visible(wnd)) {
            if (df_window_test_attrib(wnd, HASBORDER))
                df_window_repaint_border(wnd, (RECT *)p1);
            else if (df_window_test_attrib(wnd, HASTITLEBAR))
                df_window_display_title(wnd, (RECT *)p1);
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
        if (df_window_state()->moving || df_window_state()->sizing) {
            if (df_window_state()->moving)
                df_msg_post(wnd, MOVE, dwnd.rc.lf, dwnd.rc.tp);
            else
                df_msg_post(wnd, SIZE, dwnd.rc.rt, dwnd.rc.bt);
            TerminateMoveSize();
        }
        break;
    case MAXIMIZE:
        if (!df_window_test_attrib(wnd, NOMAXIMIZE) && wnd->condition != ISMAXIMIZED)
            MaximizeMsg(wnd);
        break;
    case MINIMIZE:
        if (!df_window_test_attrib(wnd, NOMINIMIZE) && wnd->condition != ISMINIMIZED)
            MinimizeMsg(wnd);
        break;
    case RESTORE:
        if (wnd->condition != ISRESTORED) {
            if (wnd->oldcondition == ISMAXIMIZED)
                df_msg_send(wnd, MAXIMIZE, 0, 0);
            else
                RestoreMsg(wnd);
        }
        break;
    case MOVE:
        MoveMsg(wnd, p1, p2);
        break;
    case SIZE: {
        SizeMsg(wnd, p1, p2);
        break;
    }
    case MOUSE_SCROLL:
        /* normal windows don't scroll: decline so df_msg_send can
           bubble the wheel event up to a scrollable ancestor */
        return false;
    case CLOSE_WINDOW:
        CloseWindowMsg(wnd);
        break;
    case SCREEN_RESIZED:
        /* keep the window inside the new screen bounds */
        if (df_window_right(wnd) >= df_screen_get_width() || df_window_bottom(wnd) >= df_screen_get_height() || df_window_left(wnd) < 0 ||
            df_window_top(wnd) < 0) {
            int cl = df_window_left(wnd), ct = df_window_top(wnd);
            int rt = df_window_right(wnd), bt = df_window_bottom(wnd);
            if (cl < 0)
                cl = 0;
            if (ct < 0)
                ct = 0;
            if (rt >= df_screen_get_width())
                rt = df_screen_get_width() - 1;
            if (bt >= df_screen_get_height())
                bt = df_screen_get_height() - 1;
            if (cl != df_window_left(wnd) || ct != df_window_top(wnd))
                df_msg_send(wnd, MOVE, (PARAM)cl, (PARAM)ct);
            if (rt != df_window_right(wnd) || bt != df_window_bottom(wnd))
                df_msg_send(wnd, SIZE, (PARAM)rt, (PARAM)bt);
        }
        break;
    default:
        break;
    }
    return true;
}

/* ---- compute lower right icon space in a rectangle ---- */
static RECT LowerRight(RECT prc) {
    RECT rc;
    rc.lf = df_rect_right(prc) - ICONWIDTH;
    rc.tp = df_rect_bottom(prc) - ICONHEIGHT;
    rc.rt = df_rect_left(rc) + ICONWIDTH - 1;
    rc.bt = df_rect_top(rc) + ICONHEIGHT - 1;
    return rc;
}

/* ----- compute a position for a minimized window icon ---- */
static RECT PositionIcon(WINDOW wnd) {
    WINDOW pwnd = df_window_parent(wnd);
    RECT rc;
    rc.lf = df_screen_get_width() - ICONWIDTH;
    rc.tp = df_screen_get_height() - ICONHEIGHT;
    rc.rt = df_screen_get_width() - 1;
    rc.bt = df_screen_get_height() - 1;
    if (pwnd != NULL) {
        RECT prc = df_window_rect(pwnd);
        WINDOW cwnd = df_window_first_child(pwnd);
        rc = LowerRight(prc);
        /* - search for icon available location - */
        while (cwnd != NULL) {
            if (cwnd->condition == ISMINIMIZED) {
                RECT rc1;
                rc1 = df_window_rect(cwnd);
                if (df_rect_left(rc1) == df_rect_left(rc) && df_rect_top(rc1) == df_rect_top(rc)) {
                    rc.lf -= ICONWIDTH;
                    rc.rt -= ICONWIDTH;
                    if (df_rect_left(rc) < df_rect_left(prc) + 1) {
                        rc.lf = df_rect_right(prc) - ICONWIDTH;
                        rc.rt = df_rect_left(rc) + ICONWIDTH - 1;
                        rc.tp -= ICONHEIGHT;
                        rc.bt -= ICONHEIGHT;
                        if (df_rect_top(rc) < df_rect_top(prc) + 1)
                            return LowerRight(prc);
                    }
                    break;
                }
            }
            cwnd = df_window_next_sibling(cwnd);
        }
    }
    return rc;
}

/* ----- terminate the move or size operation ----- */
static void TerminateMoveSize(void) {
    px = py = -1;
    diff = 0;
    df_msg_send(&dwnd, RELEASE_MOUSE, true, 0);
    df_msg_send(&dwnd, RELEASE_KEYBOARD, true, 0);
    df_window_state()->moving = df_window_state()->sizing = false;
}

/* ---- initialize the drag-tracking dummy window without drawing
       a ghost: window moves are applied to the real window live so
       its contents remain visible while dragging ---- */
static void initdrag(WINDOW wnd) {
    dwnd.rc = wnd->rc;
    dwnd.wd = df_window_width(wnd);
    dwnd.ht = df_window_height(wnd);
    dwnd.parent = df_window_parent(wnd);
}

/* ---- write the dummy window border for sizing ---- */
static void sizeborder(WINDOW wnd, int rt, int bt) {
    int leftmost = df_window_left(wnd) + 10;
    int topmost = df_window_top(wnd) + 3;
    int bottommost = df_screen_get_height() - 1;
    int rightmost = df_screen_get_width() - 1;
    if (df_window_parent(wnd)) {
        bottommost = df_min(bottommost, df_window_client_bottom(df_window_parent(wnd)));
        rightmost = df_min(rightmost, df_window_client_right(df_window_parent(wnd)));
    }
    rt = df_min(rt, rightmost);
    bt = df_min(bt, bottommost);
    rt = df_max(rt, leftmost);
    bt = df_max(bt, topmost);
    df_msg_send(NULL, MOUSE_CURSOR, rt, bt);

    if (rt != px || bt != py) {
        px = rt;
        py = bt;
        /* resize the window itself so its contents adjust live;
           dwnd.rc tracks the drag size for the keyboard and
           button-release paths */
        df_msg_send(wnd, SIZE, rt, bt);
        dwnd.rc.rt = rt;
        dwnd.rc.bt = bt;
        dwnd.wd = rt - dwnd.rc.lf + 1;
        dwnd.ht = bt - dwnd.rc.tp + 1;
    }
}

/* ----- adjust a rectangle to include the shadow ----- */
static RECT adjShadow(WINDOW wnd) {
    RECT rc;
    rc = wnd->rc;
    if (df_window_test_attrib(wnd, SHADOW)) {
        /* the shadow reaches two columns past the right edge and
           one row below (over-covering the stepped L's empty
           bottom-left cells is harmless) */
        rc.rt = df_min(df_rect_right(rc) + 2, df_screen_get_width() - 1);
        if (df_rect_bottom(rc) < df_screen_get_height() - 1)
            rc.bt++;
    }
    return rc;
}

/* --- repaint a rectangular subsection of a window --- */
static void PaintOverLap(WINDOW wnd, RECT rc) {
    if (df_window_is_visible(wnd)) {
        int isBorder, isTitle, isData;
        isBorder = isTitle = false;
        isData = true;
        if (df_window_test_attrib(wnd, HASBORDER)) {
            isBorder = df_rect_left(rc) == 0 && df_rect_top(rc) < df_window_height(wnd);
            isBorder |= df_rect_left(rc) < df_window_width(wnd) && df_rect_right(rc) >= df_window_width(wnd) - 1 && df_rect_top(rc) < df_window_height(wnd);
            isBorder |= df_rect_top(rc) == 0 && df_rect_left(rc) < df_window_width(wnd);
            isBorder |= df_rect_top(rc) < df_window_height(wnd) && df_rect_bottom(rc) >= df_window_height(wnd) - 1 && df_rect_left(rc) < df_window_width(wnd);
        } else if (df_window_test_attrib(wnd, HASTITLEBAR))
            isTitle = df_rect_top(rc) == 0 && df_rect_right(rc) > 0 && df_rect_left(rc) < df_window_width(wnd) - df_window_border_adj(wnd);

        if (df_rect_left(rc) >= df_window_width(wnd) - df_window_border_adj(wnd))
            isData = false;
        if (df_rect_top(rc) >= df_window_height(wnd) - df_window_bottom_border_adj(wnd))
            isData = false;
        if (df_window_test_attrib(wnd, HASBORDER)) {
            if (df_rect_right(rc) == 0)
                isData = false;
            if (df_rect_bottom(rc) == 0)
                isData = false;
        }
        if (df_window_test_attrib(wnd, SHADOW))
            /* shadow columns reach WindowWidth+1 in window-relative
               coords: treat both as border zone */
            isBorder |= df_rect_right(rc) >= df_window_width(wnd) || df_rect_bottom(rc) == df_window_height(wnd);
        if (isData) {
            wnd->wasCleared = false;
            df_msg_send(wnd, PAINT, (PARAM)&rc, true);
        }
        if (isBorder)
            df_msg_send(wnd, BORDER, (PARAM)&rc, 0);
        else if (isTitle)
            df_window_display_title(wnd, &rc);
    }
}

/* ------ paint the part of a window that is overlapped
            by another window that is being hidden ------- */
static void PaintOver(WINDOW wnd) {
    RECT wrc, rc;
    wrc = adjShadow(HiddenWindow);
    rc = adjShadow(wnd);
    rc = df_rect_sub(rc, wrc);
    if (df_rect_valid(rc))
        PaintOverLap(wnd, df_rect_relative(wnd, rc));
}

/* --- paint the overlapped parts of all children --- */
static void PaintOverChildren(WINDOW pwnd) {
    WINDOW cwnd = df_window_first_child(pwnd);
    while (cwnd != NULL) {
        if (cwnd != HiddenWindow) {
            PaintOver(cwnd);
            PaintOverChildren(cwnd);
        }
        cwnd = df_window_next_sibling(cwnd);
    }
}

/* -- recursive overlapping paint of parents -- */
static void PaintOverParents(WINDOW wnd) {
    WINDOW pwnd = df_window_parent(wnd);
    if (pwnd != NULL) {
        PaintOverParents(pwnd);
        PaintOver(pwnd);
        PaintOverChildren(pwnd);
    }
}

/* - paint the parts of all windows that a window is over - */
static void PaintOverLappers(WINDOW wnd) {
    HiddenWindow = wnd;
    PaintOverParents(wnd);
}

/* --- paint those parts of a window that are overlapped --- */
static void PaintUnderLappers(WINDOW wnd) {
    WINDOW hwnd = df_window_next_sibling(wnd);
    while (hwnd != NULL) {
        /* ------- test only at document window level ------ */
        WINDOW pwnd = df_window_parent(hwnd);
        /*        if (pwnd == NULL || df_window_class(pwnd) == APPLICATION)  */ {
            /* ---- don't bother testing self ----- */
            if (df_window_is_visible(hwnd) && hwnd != wnd) {
                /* --- see if other window is descendent --- */
                while (pwnd != NULL) {
                    if (pwnd == wnd)
                        break;
                    pwnd = df_window_parent(pwnd);
                }
                /* ----- don't test descendent overlaps ----- */
                if (pwnd == NULL) {
                    /* -- see if other window is ancestor --- */
                    pwnd = df_window_parent(wnd);
                    while (pwnd != NULL) {
                        if (pwnd == hwnd)
                            break;
                        pwnd = df_window_parent(pwnd);
                    }
                    /* --- don't test ancestor overlaps --- */
                    if (pwnd == NULL) {
                        HiddenWindow = df_window_get_ancestor(hwnd);
                        df_window_clear_visible(HiddenWindow);
                        PaintOver(wnd);
                        df_window_set_visible(HiddenWindow);
                    }
                }
            }
        }
        hwnd = df_window_next_sibling(hwnd);
    }
    /* --------- repaint all children of this window
        the same way ----------- */
    hwnd = df_window_first_child(wnd);
    while (hwnd != NULL) {
        PaintUnderLappers(hwnd);
        hwnd = df_window_next_sibling(hwnd);
    }
}

/* ----- test if screen coordinates are in a window ---- */
static bool InsideWindow(WINDOW wnd, int x, int y) {
    RECT rc;
    rc = df_window_rect(wnd);
    if (!df_window_test_attrib(wnd, NOCLIP)) {
        WINDOW pwnd = df_window_parent(wnd);
        while (pwnd != NULL) {
            rc = df_rect_sub(rc, df_rect_client(pwnd));
            pwnd = df_window_parent(pwnd);
        }
    }
    return df_rect_inside(x, y, rc);
}

bool df_window_is_derived_from(WINDOW wnd, CLASS Class) {
    CLASS tclass = df_window_class(wnd);
    while ((int)tclass != -1) {
        if (tclass == Class)
            return true;
        tclass = (df_class_defs()[tclass].base);
    }
    return false;
}

/* -- find the oldest document window ancestor of a window -- */
static WINDOW df_window_get_ancestor(WINDOW wnd) {
    if (wnd != NULL) {
        while (df_window_parent(wnd) != NULL) {
            if (df_window_class(df_window_parent(wnd)) == APPLICATION)
                break;
            wnd = df_window_parent(wnd);
        }
    }
    return wnd;
}

bool df_window_is_visible(WINDOW wnd) {
    while (wnd != NULL) {
        if (df_window_is_hidden(wnd))
            return false;
        wnd = df_window_parent(wnd);
    }
    return true;
}

/* -- adjust a window's rectangle to clip it to its parent - */
static RECT ClipRect(WINDOW wnd) {
    RECT rc;
    rc = df_window_rect(wnd);
    if (df_window_test_attrib(wnd, SHADOW)) {
        rc.bt++;
        rc.rt = df_min(df_rect_right(rc) + 2, df_screen_get_width() - 1);
    }
    return df_rect_clip(wnd, rc);
}

/* -- get the video memory that is to be used by a window -- */
static void GetVideoBuffer(WINDOW wnd) {
    RECT rc;
    int ht;
    int wd;

    rc = ClipRect(wnd);
    ht = df_rect_bottom(rc) - df_rect_top(rc) + 1;
    wd = df_rect_right(rc) - df_rect_left(rc) + 1;
    wnd->videosave = df_realloc(wnd->videosave, (ht * wd * 2));
    df_video_read_rect(rc, wnd->videosave);
    wnd->videosave_rc = rc;
    wnd->videosave_w = df_screen_get_width();
    wnd->videosave_h = df_screen_get_height();
}

/* -- put the video memory that is used by a window -- */
static void PutVideoBuffer(WINDOW wnd) {
    if (wnd->videosave != NULL) {
        RECT rc;
        rc = ClipRect(wnd);
        df_video_store_rect(rc, wnd->videosave);
        free(wnd->videosave);
        wnd->videosave = NULL;
    }
}

/* ------- return true if awnd is an ancestor of wnd ------- */
bool df_window_is_ancestor(WINDOW wnd, WINDOW awnd) {
    while (wnd != NULL) {
        if (wnd == awnd)
            return true;
        wnd = df_window_parent(wnd);
    }
    return false;
}

CLASSDEFS *df_class_defs(void) {
    return classdefs;
}
