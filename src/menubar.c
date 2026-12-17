/* ---------------- menubar.c ------------------ */

#include "dflat.h"

static void reset_menubar(WINDOW);

/* One entry per menu-bar title; the array grows to fit however many
   pull-downs the menu bar actually has. mctr is shared with popdown.c,
   which uses it to skip the visible titles when locating cascaded
   submenu definitions. */
static struct {
    int x1, x2;     /* position in menu bar */
    char sc;        /* shortcut key value   */
} *menu;
static int menu_cap;
int mctr;

MBAR *ActiveMenuBar;
static MENU *ActiveMenu;

static WINDOW mwnd;

/* TRUE while a drop-down session is in progress: a pop-down is open,
   or the selection is sitting on a menu that has no selections (e.g.
   the Window menu with no document windows), where mwnd is NULL but
   arrowing/hovering must still open the next menu. Cleared only by an
   explicit dismiss (CLOSE_POPDOWN with p1 TRUE) or menubar close --
   NOT by the pop-down close that precedes switching menus. */
static BOOL menu_session;

/* ----------- SETFOCUS Message ----------- */
static int SetFocusMsg(WINDOW wnd, PARAM p1)
{
	int rtn;
	rtn = BaseWndProc(MENUBAR, wnd, SETFOCUS, p1, 0);
	if (!(int)p1)
		SendMessage(GetParent(wnd), ADDSTATUS, 0, 0);
	else
		SendMessage(NULL, HIDE_CURSOR, 0, 0);
	return rtn;
}

/* --------- BUILDMENU Message --------- */
static void BuildMenuMsg(WINDOW wnd, PARAM p1)
{
    int offset = 3;
    reset_menubar(wnd);
    mctr = 0;
    ActiveMenuBar = (MBAR *) p1;
    ActiveMenu = ActiveMenuBar->PullDown;
    while (ActiveMenu->Title != NULL &&
            ActiveMenu->Title != (void*)-1)    {
        char *cp;
        if (strlen(GetText(wnd)+offset) <
                strlen(ActiveMenu->Title)+3)
            break;
        GetText(wnd) = DFrealloc(GetText(wnd),
            strlen(GetText(wnd))+5);
        memmove(GetText(wnd) + offset+4, GetText(wnd) + offset,
                strlen(GetText(wnd))-offset+1);
        CopyCommand(GetText(wnd)+offset,ActiveMenu->Title,FALSE,
                wnd->WindowColors [STD_COLOR] [BG]);
        if (mctr >= menu_cap)    {
            int ncap = menu_cap ? menu_cap * 2 : 8;
            menu = DFrealloc(menu, (size_t)ncap * sizeof(*menu));
            menu_cap = ncap;
        }
        menu[mctr].x1 = offset;
        offset += strlen(ActiveMenu->Title) + (3+MSPACE);
        menu[mctr].x2 = offset-MSPACE;
        menu[mctr].sc = 0;
        cp = strchr(ActiveMenu->Title, SHORTCUTCHAR);
        if (cp)
            menu[mctr].sc = tolower(*(cp+1));
        mctr++;
        ActiveMenu++;
    }
    ActiveMenu = ActiveMenuBar->PullDown;
}

/* ---------- PAINT Message ---------- */
static void PaintMsg(WINDOW wnd)
{
    if (wnd == inFocus)
        SendMessage(GetParent(wnd), ADDSTATUS, 0, 0);
    SetStandardColor(wnd);
    wputs(wnd, GetText(wnd), 0, 0);
    if (wnd->title) {
        wputs(wnd, wnd->title, wnd->wd - strlen(wnd->title) - 1, 0);
    }
    if (ActiveMenuBar->ActiveSelection != -1 &&
            (wnd == inFocus || mwnd != NULL || menu_session))    {
        char *sel, *cp;
        int offset, offset1;

        sel = DFmalloc(strlen(GetText(wnd)) + 1);
        offset=menu[ActiveMenuBar->ActiveSelection].x1;
        offset1=menu[ActiveMenuBar->ActiveSelection].x2;
        GetText(wnd)[offset1] = '\0';
        SetReverseColor(wnd);
        memset(sel, '\0', strlen(GetText(wnd)) + 1);
        strcpy(sel, GetText(wnd)+offset);
        cp = strchr(sel, CHANGECOLOR);
        if (cp != NULL)
            *(cp + 2) = background | 0x80;
        wputs(wnd, sel,
            offset-ActiveMenuBar->ActiveSelection*4, 0);
        GetText(wnd)[offset1] = ' ';
        if (mwnd == NULL && wnd == inFocus) {
            char *st = ActiveMenu
                [ActiveMenuBar->ActiveSelection].StatusText;
            if (st != NULL)
                SendMessage(GetParent(wnd), ADDSTATUS,
                    (PARAM)st, 0);
        }
        free(sel);
    }
}

/* ------------ KEYBOARD Message ------------- */
static void KeyboardMsg(WINDOW wnd, PARAM p1)
{
    MENU *mnu;
	int sel;
    if (mwnd == NULL)    {
        /* ----- search for menu bar shortcut keys ---- */
        int c = tolower((int)p1);
        int a = AltConvert((int)p1);
        int j;
        for (j = 0; j < mctr; j++)    {
            if ((inFocus == wnd && menu[j].sc == c) ||
                    (a && menu[j].sc == a))    {
				SendMessage(wnd, SETFOCUS, TRUE, 0);
                SendMessage(wnd, MB_SELECTION, j, 0);
                return;
            }
        }
    }
    /* -------- search for accelerator keys -------- */
    mnu = ActiveMenu;
    while (mnu->Title != (void *)-1)    {
        struct PopDown *pd = mnu->Selections;
        int sel = 0;
        if (mnu->PrepMenu)
            (*(mnu->PrepMenu))(GetDocFocus(), mnu);
        while (pd->SelectionTitle != NULL)    {
            if (pd->Accelerator == (int) p1)    {
                if (!(pd->Attrib & INACTIVE)) {
                    if (pd->Attrib & TOGGLE)
                        pd->Attrib ^= CHECKED;
                    /* wnd->mnu->Selection is only for highlighting
                       inside visible popdowns; CurrentMenuSelection
                       is the extra parameter for ID_WINDOW accel */
                    CurrentMenuSelection = sel;
                    SendMessage(GetDocFocus(),
                        SETFOCUS, TRUE, 0);
                    PostMessage(GetParent(wnd),
                        COMMAND, pd->ActionId, 0);
                }
                return;
            }
            pd++;
            sel++;
        }
        mnu++;
    }
    switch ((int)p1)    {
        case F1:
            if (ActiveMenu == NULL || ActiveMenuBar == NULL)
				break;
			sel = ActiveMenuBar->ActiveSelection;
			if (sel == -1)	{
	    		BaseWndProc(MENUBAR, wnd, KEYBOARD, F1, 0);
				return;
			}
			mnu = ActiveMenu+sel;
			if (mwnd == NULL ||
					mnu->Selections[0].SelectionTitle == NULL) {
               	DisplayHelp(wnd,mnu->Title);
            	return;
			}
            break;
        case DN:    /* down arrow opens the highlighted submenu */
        case '\r':
            if (mwnd == NULL &&
                    ActiveMenuBar->ActiveSelection != -1)
                SendMessage(wnd, MB_SELECTION,
                    ActiveMenuBar->ActiveSelection, 0);
            break;
        case F10:
            if (wnd != inFocus && mwnd == NULL)    {
                SendMessage(wnd, SETFOCUS, TRUE, 0);
			    if ( ActiveMenuBar->ActiveSelection == -1)
			        ActiveMenuBar->ActiveSelection = 0;
			    SendMessage(wnd, PAINT, 0, 0);
                break;
            }
            /* fall through */
        case ESC:
            PostMessage(wnd, CLOSE_POPDOWN, TRUE, 0);
            break;
        case FWD:
            ActiveMenuBar->ActiveSelection++;
            if (ActiveMenuBar->ActiveSelection == mctr)
                ActiveMenuBar->ActiveSelection = 0;
            if (menu_session)
                SendMessage(wnd, MB_SELECTION,
                    ActiveMenuBar->ActiveSelection, 0);
            else 
                SendMessage(wnd, PAINT, 0, 0);
            break;
        case BS:
            if (ActiveMenuBar->ActiveSelection == 0 ||
					ActiveMenuBar->ActiveSelection == -1)
                ActiveMenuBar->ActiveSelection = mctr;
            --ActiveMenuBar->ActiveSelection;
            if (menu_session)
                SendMessage(wnd, MB_SELECTION,
                    ActiveMenuBar->ActiveSelection, 0);
            else 
                SendMessage(wnd, PAINT, 0, 0);
            break;
        default:
            break;
    }
}

/* --------------- LEFT_BUTTON / BUTTON_RELEASED Message ---- */
static void LeftButtonMsg(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int i;
    int mx = (int) p1 - GetLeft(wnd);

    if (p2 == GetTop(wnd))    {
        /* --- compute the selection that the left button hit --- */
        for (i = 0; i < mctr; i++)
            if (mx >= menu[i].x1-4*i &&
                    mx <= menu[i].x2-4*i-5)
                break;
        if (i < mctr)    {
            if (i != ActiveMenuBar->ActiveSelection || !menu_session)
                SendMessage(wnd, MB_SELECTION, i, 0);
            return;
        }
    }
    /* click landed outside the menu titles: pass it through to the
       document and close any open popdown */
    PostMessage(GetParent(wnd), msg, p1, p2);
    SendMessage(wnd, CLOSE_POPDOWN, TRUE, 0);
}

/* -------------- MB_SELECTION Message -------------- */
static void SelectionMsg(WINDOW wnd, PARAM p1)
{
    int wd;
    int offset = menu[(int)p1].x1 - 4 * (int)p1;
    MENU *mnu = ActiveMenu+(int)p1;

    /* Disable current pop-down (if any) and selection */
    SendMessage(wnd, CLOSE_POPDOWN, FALSE, 0);

    /* Prepare creation of pop-down */
    if (mnu->PrepMenu != NULL)
        (*(mnu->PrepMenu))(GetDocFocus(), mnu);

    /* A menu with no selections (e.g. the Window menu when no
       document windows are open) gets no pop-down window. Creating
       one anyway would leave an invisible window holding the mouse
       and keyboard captures with wnd->mnu still NULL, and the next
       keystroke would dereference it. */
    if (mnu->Selections[0].SelectionTitle == NULL)    {
        ActiveMenuBar->ActiveSelection = (int) p1;
        SendMessage(wnd, PAINT, 0, 0);
        return;
    }

    wd = MenuWidth(mnu->Selections);

    if (offset > WindowWidth(wnd)-wd)
        offset = WindowWidth(wnd)-wd;

    /* Create and activate pop-down */
    mwnd = CreateWindow(POPDOWNMENU, NULL,
                GetLeft(wnd)+offset, GetTop(wnd)+1,
                MenuHeight(mnu->Selections),
                wd,
                NULL,
                wnd,
                NULL,
                SHADOW);

    SendMessage(mwnd, BUILD_SELECTIONS, (PARAM) mnu, 0);
    SendMessage(mwnd, SETFOCUS, TRUE, 0);
    SendMessage(mwnd, SHOW_WINDOW, 0, 0);
    menu_session = TRUE;

    /* Repaint the menubar with the new situation */
    ActiveMenuBar->ActiveSelection = (int) p1;
    SendMessage(wnd, PAINT, 0, 0);
}

/* --------- COMMAND Message ---------- */
static void CommandMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
	if (p1 == ID_HELP)	{
    	BaseWndProc(MENUBAR, wnd, COMMAND, p1, p2);
		return;
	}
    SendMessage(wnd, CLOSE_POPDOWN, TRUE, 0);
    PostMessage(GetParent(wnd), COMMAND, p1, p2);
}

/* --------------- CLOSE_POPDOWN Message --------------- */
static void ClosePopdownMsg(WINDOW wnd, PARAM p1)
{
    if (mwnd == NULL && !menu_session)
        p1 = TRUE;
    if (mwnd != NULL)
        SendMessage(mwnd, CLOSE_WINDOW, 0, 0);
    if (p1)    {
        menu_session = FALSE;
        ActiveMenuBar->ActiveSelection = -1;
        SendMessage(GetDocFocus(), SETFOCUS, TRUE, 0);
        SendMessage(wnd, PAINT, 0, 0);
    }
}

/* ---------------- CLOSE_WINDOW Message --------------- */
static void CloseWindowMsg(char *text)
{
    if (text != NULL)
        free(text);
    mctr = 0;
    menu_session = FALSE;
    if (ActiveMenuBar != NULL)
        ActiveMenuBar->ActiveSelection = -1;
    ActiveMenu = NULL;
    ActiveMenuBar = NULL;
}

/* --- Window processing module for MENUBAR window class --- */
int MenuBarProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;

    switch (msg)    {
        case CREATE_WINDOW:
            reset_menubar(wnd);
            break;
        case SETFOCUS:
			return SetFocusMsg(wnd, p1);
        case BUILDMENU:
            BuildMenuMsg(wnd, p1);
            break;
        case PAINT:    
            if (!isVisible(wnd) || GetText(wnd) == NULL)
                break;
            PaintMsg(wnd);
            return FALSE;
        case BORDER:
		    if (mwnd == NULL)
				SendMessage(wnd, PAINT, 0, 0);
            return TRUE;
        case KEYBOARD:
            KeyboardMsg(wnd, p1);
            return TRUE;
        case MOUSE_MOVED:
            /* --- hover across menu titles while a menu is open --- */
            if (ActiveMenuBar->ActiveSelection != -1)    {
                int i;
                int mx = (int) p1 - GetLeft(wnd);
                for (i = 0; i < mctr; i++)
                    if (mx >= menu[i].x1-4*i &&
                            mx <= menu[i].x2-4*i-5)
                        break;
                if ((i < mctr) && (p2 == GetTop(wnd)) &&
                        (i != ActiveMenuBar->ActiveSelection))    {
                    ActiveMenuBar->ActiveSelection = i;
                    if (menu_session)
                        SendMessage(wnd, MB_SELECTION,
                            ActiveMenuBar->ActiveSelection, 0);
                    else
                        SendMessage(wnd, PAINT, 0, 0);
                }
            }
            break;
        case BUTTON_RELEASED:
        case LEFT_BUTTON:
            LeftButtonMsg(wnd, msg, p1, p2);
            return TRUE;
        case MB_SELECTION:
            SelectionMsg(wnd, p1);
            break;
        case COMMAND:
            CommandMsg(wnd, p1, p2);
            return TRUE;
        case INSIDE_WINDOW:
            return InsideRect(p1, p2, WindowRect(wnd));
        case CLOSE_POPDOWN:
            ClosePopdownMsg(wnd, p1);
            break;
        case DEADCHILD:
            mwnd = NULL;
            return TRUE;
        case CLOSE_WINDOW: {
            /* the base close frees wnd, so its text pointer must be
               saved first; the buffer itself is not freed by it */
            char *mtext = GetText(wnd);
            rtn = BaseWndProc(MENUBAR, wnd, msg, p1, p2);
            CloseWindowMsg(mtext);
            return rtn;
        }
        default:
            break;
    }
    return BaseWndProc(MENUBAR, wnd, msg, p1, p2);
}

/* ------------- reset the MENUBAR -------------- */
static void reset_menubar(WINDOW wnd)
{
    GetText(wnd) = DFrealloc(GetText(wnd), SCREENWIDTH+5);
    memset(GetText(wnd), ' ', SCREENWIDTH);
    *(GetText(wnd)+WindowWidth(wnd)) = '\0';
}

WINDOW GetDocFocus(void)
{
	WINDOW wnd = ApplicationWindow;
	if (wnd != NULL)	{
		wnd = LastWindow(wnd);
		while (wnd != NULL && (GetClass(wnd) == MENUBAR ||
							GetClass(wnd) == STATUSBAR))
			wnd = PrevWindow(wnd);
		if (wnd != NULL)
			while (wnd->childfocus != NULL)
				wnd = wnd->childfocus;
	}
	return wnd ? wnd : ApplicationWindow;
}
