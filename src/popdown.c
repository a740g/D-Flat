/* ------------- popdown.c ----------- */

#include "dflat.h"

static int SelectionWidth(struct PopDown *);

#define MenuHoverMsec 500    /* cascaded submenu auto-open delay */


/* ------------ CREATE_WINDOW Message ------------- */
static int CreateWindowMsg(WINDOW wnd)
{
    int rtn, adj;
    df_window_clear_attrib(wnd, HASTITLEBAR     |
                        VSCROLLBAR     |
                        MOVEABLE     |
                        SIZEABLE     |
                        HSCROLLBAR);
	/* ------ adjust to keep popdown on screen ----- */
	adj = df_screen_get_height()-1-wnd->rc.bt;
	if (adj < 0)	{
		wnd->rc.tp += adj;
		wnd->rc.bt += adj;
	}
	adj = df_screen_get_width()-1-wnd->rc.rt;
	if (adj < 0)	{
		wnd->rc.lf += adj;
		wnd->rc.rt += adj;
	}
    rtn = df_window_base_wndproc(POPDOWNMENU, wnd, CREATE_WINDOW, 0, 0);
    df_msg_send(wnd, CAPTURE_MOUSE, 0, 0);
    df_msg_send(wnd, CAPTURE_KEYBOARD, 0, 0);
    df_msg_send(wnd, CAPTURE_CLOCK, 0, 0);
    df_msg_send(NULL, SAVE_CURSOR, 0, 0);
    df_msg_send(NULL, HIDE_CURSOR, 0, 0);
	wnd->oldFocus = df_window_state()->focus;
	df_window_state()->focus = wnd;
    return rtn;
}

/* -------- BUTTON_RELEASED Message -------- */
static bool ButtonReleasedMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if (df_rect_inside((int)p1, (int)p2, df_rect_client(wnd)))    {
        int sel = (int)p2 - df_window_client_top(wnd);
        /* inactive selections neither highlight nor choose */
        if ((unsigned char)*df_window_text_line(wnd, sel) != LINE &&
                (wnd->mnu == NULL ||
                 !(wnd->mnu->Selections[sel].Attrib & INACTIVE)))    {
            if (df_window_child_focus(wnd) != NULL)
                df_msg_send(df_window_child_focus(wnd), CLOSE_WINDOW, 0, 0);
            df_msg_send(wnd, LB_SELECTION, sel, 0);
            df_msg_send(wnd, LB_CHOOSE, wnd->selection, 0);
        }
    }
    else    {
        WINDOW pwnd = df_window_parent(wnd);
        df_msg_post(pwnd, BUTTON_RELEASED, p1, p2);
        /* a release over the parent's control box is the tail of
           the click that opened a system menu - do not dismiss */
        if (pwnd != NULL &&
                df_window_hit_control_box(pwnd, (int)p1 - df_window_left(pwnd),
                                   (int)p2 - df_window_top(pwnd)))
            return false;
        if (pwnd == NULL ||
                ((df_window_class(pwnd) != MENUBAR) &&
                 (df_window_class(pwnd) != POPDOWNMENU)))
            df_msg_send(wnd, CLOSE_POPDOWN, true, 0);
    }
    return false;
}

/* Line-formatting scratch buffers; grow to fit the widest menu
   selection actually displayed (no fixed cap). */
static char *sep, *sel;
static size_t sep_cap, sel_cap;

/* --------- PAINT Message -------- */
static void PaintMsg(WINDOW wnd)
{
    int wd;
    size_t sel_len;
    char *cp;
    struct PopDown *ActivePopDown;
    struct PopDown *pd1;

    ActivePopDown = pd1 = wnd->mnu->Selections;
    wd = df_window_client_width(wnd);
    sep = df_grow_buf((void **)&sep, &sep_cap, (size_t)wd + 1);
    cp = sep;
    while (wd--)
        *cp++ = LINE;
    *cp = '\0';
    sel_len = (size_t)df_menu_width(ActivePopDown) + 160;
    sel = df_grow_buf((void **)&sel, &sel_cap, sel_len);
    df_msg_send(wnd, CLEARTEXT, 0, 0);
    wnd->selection = wnd->mnu->Selection;
    while (pd1->SelectionTitle != NULL)    {
        if ((unsigned char)*pd1->SelectionTitle == LINE)
            df_msg_send(wnd, ADDTEXT, (PARAM) sep, 0);
        else    {
            int len;
            memset(sel, '\0', sel_len);
            if (pd1->Attrib & INACTIVE)
                /* ------ inactive menu selection ----- */
                sprintf(sel, "%c%c%c",
                    CHANGECOLOR,
                    wnd->WindowColors [HILITE_COLOR] [FG]|0x80,
                    wnd->WindowColors [STD_COLOR] [BG]|0x80);
            strcat(sel, " ");
            if (pd1->Attrib & CHECKED)
                /* ---- paint the toggle checkmark ---- */
                sel[strlen(sel)-1] = CHECKMARK;
            len=df_menu_copy_command(sel+strlen(sel),pd1->SelectionTitle,
                    pd1->Attrib & INACTIVE,
                    wnd->WindowColors [STD_COLOR] [BG]);
            if (pd1->Accelerator)    {
                /* ---- paint accelerator key ---- */
                int i;
                int wd1 = 2+SelectionWidth(ActivePopDown) -
                                    strlen(pd1->SelectionTitle);
				int key = pd1->Accelerator;
				if (key > 0 && key < 27)	{
					/* --- CTRL+ key --- */
                    while (wd1--)
                        strcat(sel, " ");
                    sprintf(sel+strlen(sel), "[Ctrl+%c]", key-1+'A');
				}
				else	{
                	for (i = 0; df_keys()[i].keylabel; i++)    {
                    	if (df_keys()[i].keycode == key)   {
                        	while (wd1--)
                            	strcat(sel, " ");
                        	sprintf(sel+strlen(sel), "[%s]",
                            	df_keys()[i].keylabel);
                        	break;
                    	}
					}
                }
            }
            if (pd1->Attrib & CASCADED)    {
                /* ---- paint cascaded menu token ---- */
                if (!pd1->Accelerator)    {
                    /* df_menu_width includes the two INSETFRAME margin
                       columns, which are outside the client area */
                    wd = df_menu_width(ActivePopDown)-2-len+1;
                    while (wd--)
                        strcat(sel, " ");
                }
                sel[strlen(sel)-1] = CASCADEPOINTER;
            }
            else
                strcat(sel, " ");
            strcat(sel, " ");
            sel[strlen(sel)-1] = RESETCOLOR;
            df_msg_send(wnd, ADDTEXT, (PARAM) sel, 0);
        }
        pd1++;
    }
}

/* Draw the popdown frame inset one column inside the window
   bounds (INSETFRAME): plain margin columns out to the edges,
   then the border rect, then the Turbo Vision style shadow. */
static void PopDownBorder(WINDOW wnd)
{
    int x, y;
    int w = df_window_width(wnd);
    int h = df_window_height(wnd);

    /* margin columns carry the standard df_video_state()->background */
    df_config_set_standard(wnd);
    for (y = 0; y < h; y++)    {
        df_video_putch(wnd, ' ', 0, y);
        df_video_putch(wnd, ' ', w-1, y);
    }
    /* frame rect occupies cols 1..w-2, rows 0..h-1 */
    df_video_state()->foreground = df_window_frame_fg(wnd);
    df_video_state()->background = df_window_frame_bg(wnd);
    df_video_putch(wnd, NW, 1, 0);
    df_video_putch(wnd, NE, w-2, 0);
    df_video_putch(wnd, SW, 1, h-1);
    df_video_putch(wnd, SE, w-2, h-1);
    for (x = 2; x < w-2; x++)    {
        df_video_putch(wnd, LINE, x, 0);
        df_video_putch(wnd, LINE, x, h-1);
    }
    for (y = 1; y < h-1; y++)    {
        df_video_putch(wnd, SIDE, 1, y);
        df_video_putch(wnd, SIDE, w-2, y);
    }
    df_window_paint_shadow(wnd);
}

/* ---------- BORDER Message ----------- */
static int BorderMsg(WINDOW wnd)
{
    int i;
    WINDOW currFocus;
    if (wnd->mnu != NULL)    {
        currFocus = df_window_state()->focus;
        df_window_state()->focus = NULL;
        PopDownBorder(wnd);
        df_window_state()->focus = currFocus;
        for (i = 0; i < df_window_client_height(wnd); i++)    {
            if ((unsigned char)*df_window_text_line(wnd, i) == LINE)    {
                df_video_putch(wnd, LEDGE, 1, i+1);
                df_video_putch(wnd, REDGE, df_window_width(wnd)-2, i+1);
            }
        }
    }
    return true;
}

/* Arm or cancel the smooth-menu hover deadline for the item at
   selection index sel of this popdown's menu. */
static void ArmHover(WINDOW wnd, int sel)
{
    struct PopDown *pd;
    if (wnd->mnu == NULL)
        return;
    pd = wnd->mnu->Selections + sel;
    df_msg_set_hover_delay((pd->Attrib & CASCADED) ? MenuHoverMsec : 0);
}

/* Is the currently selected item a cascaded submenu entry? */
static bool SelectionIsCascaded(WINDOW wnd)
{
    return wnd->mnu != NULL && wnd->mnu->Selections != NULL &&
        wnd->selection >= 0 &&
        df_menu_is_cascaded2(wnd->mnu,
            (wnd->mnu->Selections + wnd->selection)->ActionId);
}

/* -------------- LB_CHOOSE Message -------------- */
/* did the user left-click one of the items in the current popdown? */
static void LBChooseMsg(WINDOW wnd, PARAM p1)
{
    struct PopDown *ActivePopDown = wnd->mnu->Selections;

    if (ActivePopDown != NULL)    {
        int *attr = &(ActivePopDown+(int)p1)->Attrib;

        wnd->mnu->Selection = (int)p1;
        if (*attr & INACTIVE)
            return;     /* inactive item: ignore the click, keep menu open */
        if (*attr & TOGGLE)
            *attr ^= CHECKED;
        if (df_window_parent(wnd) != NULL)    {
            df_menu_state()->current_selection = (int)p1;

            if (df_menu_is_cascaded2(wnd->mnu,
                    (ActivePopDown+(int)p1)->ActionId))    {
                /* find the cascaded menu based on command id */
                MENU *mnu = df_menu_state()->active->PullDown + df_menu_state()->title_count;

                while (mnu->Title != (void *)-1)    {
                    if (mnu->CascadeId ==
                            (int)(ActivePopDown+(int)p1)->ActionId)    {
                        WINDOW mwnd;

                        if (mnu->PrepMenu != NULL)
                            (*(mnu->PrepMenu))(df_menu_get_doc_focus(), mnu);

                        mwnd = df_window_create(POPDOWNMENU, NULL,
                                    df_window_left(wnd) + df_window_width(wnd) - 1,
                                    df_window_top(wnd) + wnd->selection,
                                    df_menu_height(mnu->Selections),
                                    df_menu_width(mnu->Selections),
                                    NULL,
                                    wnd,
                                    NULL,
                                    SHADOW);

                        df_window_set_child_focus(wnd, mwnd);  /* register child */

                        df_msg_send(mwnd, BUILD_SELECTIONS,
                            (PARAM) mnu, 0);
                        df_msg_send(mwnd, SETFOCUS, true, 0);
                        df_msg_send(mwnd, SHOW_WINDOW, 0, 0);
                        break;
                    }
                    mnu++;
                }
            }
            else
                df_msg_post(wnd, COMMAND,
                    (ActivePopDown+(int)p1)->ActionId, 0);
        }
    }
}

/* ---------- KEYBOARD Message --------- */
/* did the user hit the highlighted key for an item in the current popdown? */
static bool KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    WINDOW pwnd = df_window_parent(wnd);
    struct PopDown *ActivePopDown =
        wnd->mnu != NULL ? wnd->mnu->Selections : NULL;

    if (wnd->mnu != NULL)    {
        if (ActivePopDown != NULL)    {
            int c = (int)p1;
            int sel = 0;
            int a;
            struct PopDown *pd = ActivePopDown;

            if ((c & OFFSET) == 0)
                c = tolower(c);
            a = df_screen_alt_convert(c);

            while (pd->SelectionTitle != NULL)    {
                char *cp = strchr(pd->SelectionTitle,
                                SHORTCUTCHAR);
                if (cp) {
                    int sc = tolower(*(cp+1));
                    if ((sc == c) ||
                            (a && sc == a) ||
                                pd->Accelerator == c)    {
                        df_msg_post(wnd, LB_SELECTION, sel, 0);
                        df_msg_post(wnd, LB_CHOOSE, sel, true);
                        return true;
                    }
                }
                pd++, sel++;
            }
        }
    }

    switch ((int)p1)    {
        case F1: /* (possibly context sensitive) help */
            if (ActivePopDown == NULL)
                df_msg_send(pwnd, KEYBOARD, p1, p2);
            else
                df_help_display(wnd,
                    (ActivePopDown+wnd->selection)->help);
            return true;
        case ESC:
            df_msg_post(wnd, CLOSE_POPDOWN, false, 0);
            return true;
        case BS: /* left arrow: back to parent menu */
            if (pwnd != NULL && df_window_class(pwnd) == MENUBAR)
                df_msg_post(pwnd, KEYBOARD, p1, p2);
            else if (pwnd != NULL && df_window_class(pwnd) == POPDOWNMENU)
                df_msg_post(wnd, CLOSE_WINDOW, 0, 0);
            break;
        case FWD: /* right arrow: into a cascaded submenu */
            if (df_window_child_focus(wnd) == NULL && SelectionIsCascaded(wnd))
                df_msg_post(wnd, LB_CHOOSE, wnd->selection, 0);
            else if (pwnd != NULL && df_window_class(pwnd) == MENUBAR)
                df_msg_post(pwnd, KEYBOARD, p1, p2);
            break;
        case UP:
            if (wnd->selection == 0)    {
                if (wnd->wlines == df_window_client_height(wnd))    {
                    df_msg_post(wnd, LB_SELECTION,
                                    wnd->wlines-1, false);
                    return true;
                }
            }
            break;
        case DN:
            if (wnd->selection == wnd->wlines-1)    {
                if (wnd->wlines == df_window_client_height(wnd))    {
                    df_msg_post(wnd, LB_SELECTION, 0, false);
                    return true;
                }
            }
            break;
        case HOME:
        case END:
        case '\r':
            break;
        default:
            return true;
    }
    return false;
}

/* ----------- CLOSE_WINDOW Message ---------- */
static int CloseWindowMsg(WINDOW wnd)
{
    if (df_window_child_focus(wnd) != NULL)
        df_msg_send(df_window_child_focus(wnd), CLOSE_WINDOW, 0, 0);
    df_msg_send(df_window_parent(wnd), DEADCHILD, 0, 0);
    df_msg_set_hover_delay(0);

    df_msg_send(wnd, RELEASE_CLOCK, 0, 0);
    df_msg_send(wnd, RELEASE_MOUSE, 0, 0);
    df_msg_send(wnd, RELEASE_KEYBOARD, 0, 0);
    df_msg_send(NULL, RESTORE_CURSOR, 0, 0);

	df_window_state()->focus = wnd->oldFocus;

    return df_window_base_wndproc(POPDOWNMENU, wnd, CLOSE_WINDOW, 0, 0);
}

/* - Window processing module for POPDOWNMENU window class - */
int df_popdown_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    WINDOW pwnd = df_window_parent(wnd);

    switch (msg)    {
        case CREATE_WINDOW:
            return CreateWindowMsg(wnd);
        case CLOCKTICK:
            /* keep the chain alive so the status-bar clock keeps
               running while a menu holds the clock */
            df_msg_send(wnd->PrevClock, msg, p1, p2);
            return true;
        case MENUTICK:
            /* smooth menus: auto-open a cascaded submenu after a
               short hover on its parent item */
            df_msg_set_hover_delay(0);
            if (df_window_child_focus(wnd) == NULL && SelectionIsCascaded(wnd))
                df_msg_send(wnd, LB_CHOOSE, wnd->selection, 0);
            return true;
        case DOUBLE_CLICK:
            return true;
        case LB_SELECTION:
            if ((unsigned char)*df_window_text_line(wnd, (int)p1) == LINE)
                return true;
            wnd->mnu->Selection = (int)p1;
            ArmHover(wnd, (int)p1);
            break;
        case BUTTON_RELEASED:
            if (ButtonReleasedMsg(wnd, p1, p2))
                return true;
            break;
        case MOUSE_MOVED:
            if (df_rect_inside((int)p1, (int)p2, df_rect_client(wnd)))    {
                int sel = (int)p2 - df_window_rect(wnd).tp - 1;
                /* inactive selections do not highlight on hover */
                if (sel != wnd->selection &&
                        (wnd->mnu == NULL ||
                         !(wnd->mnu->Selections[sel].Attrib &
                           INACTIVE)))    {
                    if (df_window_child_focus(wnd) != NULL)
                        df_msg_send(df_window_child_focus(wnd),
                            CLOSE_WINDOW, 0, 0);
                    df_msg_post(wnd, LB_SELECTION, sel, false);
                }
            }
            else
                df_msg_post(pwnd, MOUSE_MOVED, p1, p2);
            break;
        case BUILD_SELECTIONS:
            wnd->mnu = (void *) p1;
            wnd->selection = wnd->mnu->Selection;
            break;
        case PAINT:
            if (wnd->mnu == NULL)
                return true;
            PaintMsg(wnd);
            break;
        case BORDER:
            return BorderMsg(wnd);
        case LB_CHOOSE:
            LBChooseMsg(wnd, p1);
            return true;
        case DEADCHILD:
            df_window_set_child_focus(wnd, NULL);
            break;
        case SETFOCUS:
            if (df_window_child_focus(wnd) != NULL)
                return df_msg_send(df_window_child_focus(wnd), SETFOCUS, 0, 0);
            wnd->oldFocus = df_window_state()->focus;
            df_window_state()->focus = wnd;
            break;
        case KEYBOARD:
            if (KeyboardMsg(wnd, p1, p2))
                return true;
            break;
        case CLOSE_WINDOW:
            return CloseWindowMsg(wnd);
        case CLOSE_POPDOWN:
            if (pwnd != NULL &&
                    ((df_window_class(pwnd) == MENUBAR) ||
                     (df_window_class(pwnd) == POPDOWNMENU)))
                df_msg_post(pwnd, msg, p1, p2);
            else
                df_msg_post(wnd, CLOSE_WINDOW, 0, 0);
            return true;
        case COMMAND:
            df_msg_post(pwnd, msg, p1, p2);
            return true;
        default:
            break;
    }

    return df_window_base_wndproc(POPDOWNMENU, wnd, msg, p1, p2);
}

/* --------- compute menu height -------- */
int df_menu_height(struct PopDown *pd)
{
    int ht = 0;
    while (pd[ht].SelectionTitle != NULL)
        ht++;
    return ht+2;
}

/* --------- compute menu width -------- */
int df_menu_width(struct PopDown *pd)
{
    int wd = 0, i;
    int len = 0;

    wd = SelectionWidth(pd);
    while (pd->SelectionTitle != NULL)    {
        if (pd->Accelerator)    {
            for (i = 0; df_keys()[i].keylabel; i++)
                if (df_keys()[i].keycode == pd->Accelerator)    {
                    len = df_max(len, 2+(int)strlen(df_keys()[i].keylabel));
                    break;
                }
        }
        if (pd->Attrib & CASCADED)
            len = df_max(len, 2);
        pd++;
    }
    /* +7: two border cells, two pad cells, one slack cell, and
       two INSETFRAME margin columns outside the side borders */
    return wd+7+len;
}

/* ---- compute the maximum selection width in a menu ---- */
static int SelectionWidth(struct PopDown *pd)
{
    int wd = 0;
    while (pd->SelectionTitle != NULL)    {
        int len = strlen(pd->SelectionTitle)-1;
        wd = df_max(wd, len);
        pd++;
    }
    return wd;
}

/* ----- copy a menu command to a display buffer ----- */
int df_menu_copy_command(char *dest, char *src,
                                        int skipcolor, int bg)
{
    char *d = dest;
    while (*src && *src != '\n')    {
        if (*src == SHORTCUTCHAR)    {
            src++;
            if (!skipcolor)    {
                *dest++ = CHANGECOLOR;
                *dest++ = df_config()->clr[POPDOWNMENU]
                            [HILITE_COLOR] [BG] | 0x80;
                *dest++ = bg | 0x80;
                *dest++ = *src++;
                *dest++ = RESETCOLOR;
            }
        }
        else
            *dest++ = *src++;
    }
    return (int) (dest - d);
}
