/* ------------- popdown.c ----------- */

#include "dflat.h"

static int SelectionWidth(struct PopDown *);
int CurrentMenuSelection;

#define MenuHoverMsec 500    /* cascaded submenu auto-open delay */

extern int mctr;

/* ------------ CREATE_WINDOW Message ------------- */
static int CreateWindowMsg(WINDOW wnd)
{
    int rtn, adj;
    ClearAttribute(wnd, HASTITLEBAR     |
                        VSCROLLBAR     |
                        MOVEABLE     |
                        SIZEABLE     |
                        HSCROLLBAR);
	/* ------ adjust to keep popdown on screen ----- */
	adj = SCREENHEIGHT-1-wnd->rc.bt;
	if (adj < 0)	{
		wnd->rc.tp += adj;
		wnd->rc.bt += adj;
	}
	adj = SCREENWIDTH-1-wnd->rc.rt;
	if (adj < 0)	{
		wnd->rc.lf += adj;
		wnd->rc.rt += adj;
	}
    rtn = BaseWndProc(POPDOWNMENU, wnd, CREATE_WINDOW, 0, 0);
    SendMessage(wnd, CAPTURE_MOUSE, 0, 0);
    SendMessage(wnd, CAPTURE_KEYBOARD, 0, 0);
    SendMessage(wnd, CAPTURE_CLOCK, 0, 0);
    SendMessage(NULL, SAVE_CURSOR, 0, 0);
    SendMessage(NULL, HIDE_CURSOR, 0, 0);
	wnd->oldFocus = inFocus;
	inFocus = wnd;
    return rtn;
}

/* -------- BUTTON_RELEASED Message -------- */
static BOOL ButtonReleasedMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if (InsideRect((int)p1, (int)p2, ClientRect(wnd)))    {
        int sel = (int)p2 - GetClientTop(wnd);
        /* inactive selections neither highlight nor choose */
        if ((unsigned char)*TextLine(wnd, sel) != LINE &&
                (wnd->mnu == NULL ||
                 !(wnd->mnu->Selections[sel].Attrib & INACTIVE)))    {
            if (FocusedWindow(wnd) != NULL)
                SendMessage(FocusedWindow(wnd), CLOSE_WINDOW, 0, 0);
            SendMessage(wnd, LB_SELECTION, sel, 0);
            SendMessage(wnd, LB_CHOOSE, wnd->selection, 0);
        }
    }
    else    {
        WINDOW pwnd = GetParent(wnd);
        PostMessage(pwnd, BUTTON_RELEASED, p1, p2);
        /* a release over the parent's control box is the tail of
           the click that opened a system menu - do not dismiss */
        if (pwnd != NULL &&
                HitControlBox(pwnd, (int)p1 - GetLeft(pwnd),
                                   (int)p2 - GetTop(pwnd)))
            return FALSE;
        if (pwnd == NULL ||
                ((GetClass(pwnd) != MENUBAR) &&
                 (GetClass(pwnd) != POPDOWNMENU)))
            SendMessage(wnd, CLOSE_POPDOWN, TRUE, 0);
    }
    return FALSE;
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
    wd = ClientWidth(wnd);
    sep = DFGrowBuf((void **)&sep, &sep_cap, (size_t)wd + 1);
    cp = sep;
    while (wd--)
        *cp++ = LINE;
    *cp = '\0';
    sel_len = (size_t)MenuWidth(ActivePopDown) + 160;
    sel = DFGrowBuf((void **)&sel, &sel_cap, sel_len);
    SendMessage(wnd, CLEARTEXT, 0, 0);
    wnd->selection = wnd->mnu->Selection;
    while (pd1->SelectionTitle != NULL)    {
        if ((unsigned char)*pd1->SelectionTitle == LINE)
            SendMessage(wnd, ADDTEXT, (PARAM) sep, 0);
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
            len=CopyCommand(sel+strlen(sel),pd1->SelectionTitle,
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
                	for (i = 0; keys[i].keylabel; i++)    {
                    	if (keys[i].keycode == key)   {
                        	while (wd1--)
                            	strcat(sel, " ");
                        	sprintf(sel+strlen(sel), "[%s]",
                            	keys[i].keylabel);
                        	break;
                    	}
					}
                }
            }
            if (pd1->Attrib & CASCADED)    {
                /* ---- paint cascaded menu token ---- */
                if (!pd1->Accelerator)    {
                    /* MenuWidth includes the two INSETFRAME margin
                       columns, which are outside the client area */
                    wd = MenuWidth(ActivePopDown)-2-len+1;
                    while (wd--)
                        strcat(sel, " ");
                }
                sel[strlen(sel)-1] = CASCADEPOINTER;
            }
            else
                strcat(sel, " ");
            strcat(sel, " ");
            sel[strlen(sel)-1] = RESETCOLOR;
            SendMessage(wnd, ADDTEXT, (PARAM) sel, 0);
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
    int w = WindowWidth(wnd);
    int h = WindowHeight(wnd);

    /* margin columns carry the standard background */
    SetStandardColor(wnd);
    for (y = 0; y < h; y++)    {
        wputch(wnd, ' ', 0, y);
        wputch(wnd, ' ', w-1, y);
    }
    /* frame rect occupies cols 1..w-2, rows 0..h-1 */
    foreground = FrameForeground(wnd);
    background = FrameBackground(wnd);
    wputch(wnd, NW, 1, 0);
    wputch(wnd, NE, w-2, 0);
    wputch(wnd, SW, 1, h-1);
    wputch(wnd, SE, w-2, h-1);
    for (x = 2; x < w-2; x++)    {
        wputch(wnd, LINE, x, 0);
        wputch(wnd, LINE, x, h-1);
    }
    for (y = 1; y < h-1; y++)    {
        wputch(wnd, SIDE, 1, y);
        wputch(wnd, SIDE, w-2, y);
    }
    PaintShadow(wnd);
}

/* ---------- BORDER Message ----------- */
static int BorderMsg(WINDOW wnd)
{
    int i;
    WINDOW currFocus;
    if (wnd->mnu != NULL)    {
        currFocus = inFocus;
        inFocus = NULL;
        PopDownBorder(wnd);
        inFocus = currFocus;
        for (i = 0; i < ClientHeight(wnd); i++)    {
            if ((unsigned char)*TextLine(wnd, i) == LINE)    {
                wputch(wnd, LEDGE, 1, i+1);
                wputch(wnd, REDGE, WindowWidth(wnd)-2, i+1);
            }
        }
    }
    return TRUE;
}

/* Arm or cancel the smooth-menu hover deadline for the item at
   selection index sel of this popdown's menu. */
static void ArmHover(WINDOW wnd, int sel)
{
    struct PopDown *pd;
    if (wnd->mnu == NULL)
        return;
    pd = wnd->mnu->Selections + sel;
    SetMenuHoverDelay((pd->Attrib & CASCADED) ? MenuHoverMsec : 0);
}

/* Is the currently selected item a cascaded submenu entry? */
static BOOL SelectionIsCascaded(WINDOW wnd)
{
    return wnd->mnu != NULL && wnd->mnu->Selections != NULL &&
        wnd->selection >= 0 &&
        isCascadedCommand2(wnd->mnu,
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
        if (GetParent(wnd) != NULL)    {
            CurrentMenuSelection = (int)p1;

            if (isCascadedCommand2(wnd->mnu,
                    (ActivePopDown+(int)p1)->ActionId))    {
                /* find the cascaded menu based on command id */
                MENU *mnu = ActiveMenuBar->PullDown + mctr;

                while (mnu->Title != (void *)-1)    {
                    if (mnu->CascadeId ==
                            (int)(ActivePopDown+(int)p1)->ActionId)    {
                        WINDOW mwnd;

                        if (mnu->PrepMenu != NULL)
                            (*(mnu->PrepMenu))(GetDocFocus(), mnu);

                        mwnd = CreateWindow(POPDOWNMENU, NULL,
                                    GetLeft(wnd) + WindowWidth(wnd) - 1,
                                    GetTop(wnd) + wnd->selection,
                                    MenuHeight(mnu->Selections),
                                    MenuWidth(mnu->Selections),
                                    NULL,
                                    wnd,
                                    NULL,
                                    SHADOW);

                        FocusedWindow(wnd) = mwnd;  /* register child */

                        SendMessage(mwnd, BUILD_SELECTIONS,
                            (PARAM) mnu, 0);
                        SendMessage(mwnd, SETFOCUS, TRUE, 0);
                        SendMessage(mwnd, SHOW_WINDOW, 0, 0);
                        break;
                    }
                    mnu++;
                }
            }
            else
                PostMessage(wnd, COMMAND,
                    (ActivePopDown+(int)p1)->ActionId, 0);
        }
    }
}

/* ---------- KEYBOARD Message --------- */
/* did the user hit the highlighted key for an item in the current popdown? */
static BOOL KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    WINDOW pwnd = GetParent(wnd);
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
            a = AltConvert(c);

            while (pd->SelectionTitle != NULL)    {
                char *cp = strchr(pd->SelectionTitle,
                                SHORTCUTCHAR);
                if (cp) {
                    int sc = tolower(*(cp+1));
                    if ((sc == c) ||
                            (a && sc == a) ||
                                pd->Accelerator == c)    {
                        PostMessage(wnd, LB_SELECTION, sel, 0);
                        PostMessage(wnd, LB_CHOOSE, sel, TRUE);
                        return TRUE;
                    }
                }
                pd++, sel++;
            }
        }
    }

    switch ((int)p1)    {
        case F1: /* (possibly context sensitive) help */
            if (ActivePopDown == NULL)
                SendMessage(pwnd, KEYBOARD, p1, p2);
            else
                DisplayHelp(wnd,
                    (ActivePopDown+wnd->selection)->help);
            return TRUE;
        case ESC:
            PostMessage(wnd, CLOSE_POPDOWN, FALSE, 0);
            return TRUE;
        case BS: /* left arrow: back to parent menu */
            if (pwnd != NULL && GetClass(pwnd) == MENUBAR)
                PostMessage(pwnd, KEYBOARD, p1, p2);
            else if (pwnd != NULL && GetClass(pwnd) == POPDOWNMENU)
                PostMessage(wnd, CLOSE_WINDOW, 0, 0);
            break;
        case FWD: /* right arrow: into a cascaded submenu */
            if (FocusedWindow(wnd) == NULL && SelectionIsCascaded(wnd))
                PostMessage(wnd, LB_CHOOSE, wnd->selection, 0);
            else if (pwnd != NULL && GetClass(pwnd) == MENUBAR)
                PostMessage(pwnd, KEYBOARD, p1, p2);
            break;
        case UP:
            if (wnd->selection == 0)    {
                if (wnd->wlines == ClientHeight(wnd))    {
                    PostMessage(wnd, LB_SELECTION,
                                    wnd->wlines-1, FALSE);
                    return TRUE;
                }
            }
            break;
        case DN:
            if (wnd->selection == wnd->wlines-1)    {
                if (wnd->wlines == ClientHeight(wnd))    {
                    PostMessage(wnd, LB_SELECTION, 0, FALSE);
                    return TRUE;
                }
            }
            break;
        case HOME:
        case END:
        case '\r':
            break;
        default:
            return TRUE;
    }
    return FALSE;
}

/* ----------- CLOSE_WINDOW Message ---------- */
static int CloseWindowMsg(WINDOW wnd)
{
    if (FocusedWindow(wnd) != NULL)
        SendMessage(FocusedWindow(wnd), CLOSE_WINDOW, 0, 0);
    SendMessage(GetParent(wnd), DEADCHILD, 0, 0);
    SetMenuHoverDelay(0);

    SendMessage(wnd, RELEASE_CLOCK, 0, 0);
    SendMessage(wnd, RELEASE_MOUSE, 0, 0);
    SendMessage(wnd, RELEASE_KEYBOARD, 0, 0);
    SendMessage(NULL, RESTORE_CURSOR, 0, 0);

	inFocus = wnd->oldFocus;

    return BaseWndProc(POPDOWNMENU, wnd, CLOSE_WINDOW, 0, 0);
}

/* - Window processing module for POPDOWNMENU window class - */
int PopDownProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    WINDOW pwnd = GetParent(wnd);

    switch (msg)    {
        case CREATE_WINDOW:
            return CreateWindowMsg(wnd);
        case CLOCKTICK:
            /* keep the chain alive so the status-bar clock keeps
               running while a menu holds the clock */
            SendMessage(wnd->PrevClock, msg, p1, p2);
            return TRUE;
        case MENUTICK:
            /* smooth menus: auto-open a cascaded submenu after a
               short hover on its parent item */
            SetMenuHoverDelay(0);
            if (FocusedWindow(wnd) == NULL && SelectionIsCascaded(wnd))
                SendMessage(wnd, LB_CHOOSE, wnd->selection, 0);
            return TRUE;
        case DOUBLE_CLICK:
            return TRUE;
        case LB_SELECTION:
            if ((unsigned char)*TextLine(wnd, (int)p1) == LINE)
                return TRUE;
            wnd->mnu->Selection = (int)p1;
            ArmHover(wnd, (int)p1);
            break;
        case BUTTON_RELEASED:
            if (ButtonReleasedMsg(wnd, p1, p2))
                return TRUE;
            break;
        case MOUSE_MOVED:
            if (InsideRect((int)p1, (int)p2, ClientRect(wnd)))    {
                int sel = (int)p2 - WindowRect(wnd).tp - 1;
                /* inactive selections do not highlight on hover */
                if (sel != wnd->selection &&
                        (wnd->mnu == NULL ||
                         !(wnd->mnu->Selections[sel].Attrib &
                           INACTIVE)))    {
                    if (FocusedWindow(wnd) != NULL)
                        SendMessage(FocusedWindow(wnd),
                            CLOSE_WINDOW, 0, 0);
                    PostMessage(wnd, LB_SELECTION, sel, FALSE);
                }
            }
            else
                PostMessage(pwnd, MOUSE_MOVED, p1, p2);
            break;
        case BUILD_SELECTIONS:
            wnd->mnu = (void *) p1;
            wnd->selection = wnd->mnu->Selection;
            break;
        case PAINT:
            if (wnd->mnu == NULL)
                return TRUE;
            PaintMsg(wnd);
            break;
        case BORDER:
            return BorderMsg(wnd);
        case LB_CHOOSE:
            LBChooseMsg(wnd, p1);
            return TRUE;
        case DEADCHILD:
            FocusedWindow(wnd) = NULL;
            break;
        case SETFOCUS:
            if (FocusedWindow(wnd) != NULL)
                return SendMessage(FocusedWindow(wnd), SETFOCUS, 0, 0);
            wnd->oldFocus = inFocus;
            inFocus = wnd;
            break;
        case KEYBOARD:
            if (KeyboardMsg(wnd, p1, p2))
                return TRUE;
            break;
        case CLOSE_WINDOW:
            return CloseWindowMsg(wnd);
        case CLOSE_POPDOWN:
            if (pwnd != NULL &&
                    ((GetClass(pwnd) == MENUBAR) ||
                     (GetClass(pwnd) == POPDOWNMENU)))
                PostMessage(pwnd, msg, p1, p2);
            else
                PostMessage(wnd, CLOSE_WINDOW, 0, 0);
            return TRUE;
        case COMMAND:
            PostMessage(pwnd, msg, p1, p2);
            return TRUE;
        default:
            break;
    }

    return BaseWndProc(POPDOWNMENU, wnd, msg, p1, p2);
}

/* --------- compute menu height -------- */
int MenuHeight(struct PopDown *pd)
{
    int ht = 0;
    while (pd[ht].SelectionTitle != NULL)
        ht++;
    return ht+2;
}

/* --------- compute menu width -------- */
int MenuWidth(struct PopDown *pd)
{
    int wd = 0, i;
    int len = 0;

    wd = SelectionWidth(pd);
    while (pd->SelectionTitle != NULL)    {
        if (pd->Accelerator)    {
            for (i = 0; keys[i].keylabel; i++)
                if (keys[i].keycode == pd->Accelerator)    {
                    len = max(len, 2+(int)strlen(keys[i].keylabel));
                    break;
                }
        }
        if (pd->Attrib & CASCADED)
            len = max(len, 2);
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
        wd = max(wd, len);
        pd++;
    }
    return wd;
}

/* ----- copy a menu command to a display buffer ----- */
int CopyCommand(char *dest, char *src,
                                        int skipcolor, int bg)
{
    char *d = dest;
    while (*src && *src != '\n')    {
        if (*src == SHORTCUTCHAR)    {
            src++;
            if (!skipcolor)    {
                *dest++ = CHANGECOLOR;
                *dest++ = cfg.clr[POPDOWNMENU]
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
