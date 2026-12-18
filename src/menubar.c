/* ---------------- menubar.c ------------------ */

#include "dflat.h"

static void reset_menubar(WINDOW);

/* One entry per menu-bar title; the array grows to fit however many
   pull-downs the menu bar actually has. mctr is shared with popdown.c,
   which uses it to skip the visible titles when locating cascaded
   submenu definitions. */
static struct {
    int bx1, bx2;   /* buffer offsets of this title's bytes
                       (for the PaintMsg highlight substring) */
    int sx1, sx2;   /* screen columns of the first/last visible
                       character; the pad cells are sx1-1/sx2+1 */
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
    /* bpos tracks the text-buffer offset, scol the screen column of
       the next title's first visible character. They start at 2 so
       column 0 stays blank (left margin) and column 1 is the first
       label's left pad; each label is drawn " Title " with the two
       pad cells sharing the MSPACE gap between titles.

       The two cursors diverge: CopyCommand expands each '~' shortcut
       into a 5-byte escape sequence, so bpos (bytes) grows faster than
       scol (cells). The fit test must therefore use scol -- buffer
       bytes are allowed to run past WindowWidth because escapes take
       no screen cells. */
    int bpos = 2;
    int scol = 2;
    reset_menubar(wnd);
    /* reset_menubar terminates the buffer at WindowWidth, but the
       escape bytes let the real content run past that index -- the
       stale NUL would truncate strlen (and wputs) mid-bar. It is just
       another fill cell here; the true terminator is written after
       the loop below. */
    *(GetText(wnd)+WindowWidth(wnd)) = ' ';
    mctr = 0;
    ActiveMenuBar = (MBAR *) p1;
    ActiveMenu = ActiveMenuBar->PullDown;
    while (ActiveMenu->Title != NULL &&
            ActiveMenu->Title != (void*)-1)    {
        char *title = ActiveMenu->Title;
        char *cp;
        int tildes = 0, n;
        for (cp = title; *cp; cp++)
            if (*cp == SHORTCUTCHAR)
                tildes++;
        /* " Title " occupies vislen+2 cells starting at scol-1; the
           right pad cell is scol+vislen and must stay inside the
           window's columns */
        if (scol + (int)strlen(title) - tildes >= WindowWidth(wnd))
            break;
        n = CopyCommand(GetText(wnd)+bpos,title,FALSE,
                wnd->WindowColors [STD_COLOR] [BG]);
        if (mctr >= menu_cap)    {
            int ncap = menu_cap ? menu_cap * 2 : 8;
            menu = DFrealloc(menu, (size_t)ncap * sizeof(*menu));
            menu_cap = ncap;
        }
        menu[mctr].bx1 = bpos;
        menu[mctr].bx2 = bpos+n;
        menu[mctr].sx1 = scol;
        menu[mctr].sx2 = scol + (int)strlen(title) - tildes - 1;
        menu[mctr].sc = 0;
        cp = strchr(title, SHORTCUTCHAR);
        if (cp)
            menu[mctr].sc = tolower(*(cp+1));
        mctr++;
        bpos += n + MSPACE;
        scol += (int)strlen(title) - tildes + MSPACE;
        ActiveMenu++;
    }
    /* Fill out to the window's full cell width: after the last title
       every remaining byte is a plain space (one byte per cell), so
       moving the NUL right by the number of unused columns extends
       the bar's background to the right edge. scol-1 is the cell just
       past the last title's right pad, so the unused count is
       WindowWidth-(scol-1). */
    *(GetText(wnd)+bpos + WindowWidth(wnd) - scol) = '\0';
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
        int seli = ActiveMenuBar->ActiveSelection;
        int bx1 = menu[seli].bx1;
        int bx2 = menu[seli].bx2;
        /* the substring spans one buffer byte past the title on each
           side: those are the space pad cells, which highlight too */
        int ended = GetText(wnd)[bx2+1] != '\0';

        sel = DFmalloc(strlen(GetText(wnd)) + 1);
        if (ended)
            GetText(wnd)[bx2+1] = '\0';
        SetReverseColor(wnd);
        memset(sel, '\0', strlen(GetText(wnd)) + 1);
        strcpy(sel, GetText(wnd)+bx1-1);
        if (ended)
            GetText(wnd)[bx2+1] = ' ';
        cp = strchr(sel, CHANGECOLOR);
        if (cp != NULL)
            *(cp + 2) = background | 0x80;
        wputs(wnd, sel, menu[seli].sx1-1, 0);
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
            if (mx >= menu[i].sx1-1 &&
                    mx <= menu[i].sx2+1)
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
    /* drop-downs hang one column left of the title text: the padded
       " Title " label starts one column earlier still, so this lines
       the menu's left edge up with the bar's left margin */
    int offset = menu[(int)p1].sx1 - 1;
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
                    if (mx >= menu[i].sx1-1 &&
                            mx <= menu[i].sx2+1)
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
    /* The buffer holds title bytes plus the escape sequences
       CopyCommand expands '~' shortcuts into, plus trailing space
       fill out to the window width; in the worst case every visible
       character carries a shortcut, so bytes can reach ~6x the cell
       count. Allocate and space-fill the whole range -- the gap
       cells between titles and the right-edge fill are read as
       spaces. */
    GetText(wnd) = DFrealloc(GetText(wnd), SCREENWIDTH*8+128);
    memset(GetText(wnd), ' ', SCREENWIDTH*8+128);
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
