/* ---------------- menubar.c ------------------ */

#include "dflat.h"

static void reset_menubar(WINDOW);

/* One entry per menu-bar title; the array grows to fit however many
   pull-downs the menu bar actually has. df_menu_state()->title_count is shared with popdown.c,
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

static DF_MenuState menu_state;
DF_MenuState *df_menu_state(void)
{
    return &menu_state;
}
static MENU *ActiveMenu;

static WINDOW mwnd;

/* true while a drop-down session is in progress: a pop-down is open,
   or the selection is sitting on a menu that has no selections (e.g.
   the Window menu with no document windows), where mwnd is NULL but
   arrowing/hovering must still open the next menu. Cleared only by an
   explicit dismiss (CLOSE_POPDOWN with p1 true) or menubar close --
   NOT by the pop-down close that precedes switching menus. */
static bool menu_session;

/* ----------- SETFOCUS Message ----------- */
static int SetFocusMsg(WINDOW wnd, PARAM p1)
{
	int rtn;
	rtn = df_window_base_wndproc(MENUBAR, wnd, SETFOCUS, p1, 0);
	if (!(int)p1)
		df_msg_send(df_window_parent(wnd), ADDSTATUS, 0, 0);
	else
		df_msg_send(NULL, HIDE_CURSOR, 0, 0);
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

       The two cursors diverge: df_menu_copy_command expands each '~' shortcut
       into a 5-byte escape sequence, so bpos (bytes) grows faster than
       scol (cells). The fit test must therefore use scol -- buffer
       bytes are allowed to run past WindowWidth because escapes take
       no screen cells. */
    int bpos = 2;
    int scol = 2;
    reset_menubar(wnd);
    /* reset_menubar terminates the buffer at WindowWidth, but the
       escape bytes let the real content run past that index -- the
       stale NUL would truncate strlen (and df_video_puts) mid-bar. It is just
       another fill cell here; the true terminator is written after
       the loop below. */
    *(df_window_text(wnd)+df_window_width(wnd)) = ' ';
    df_menu_state()->title_count = 0;
    df_menu_state()->active = (MBAR *) p1;
    ActiveMenu = df_menu_state()->active->PullDown;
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
        if (scol + (int)strlen(title) - tildes >= df_window_width(wnd))
            break;
        n = df_menu_copy_command(df_window_text(wnd)+bpos,title,false,
                wnd->WindowColors [STD_COLOR] [BG]);
        if (df_menu_state()->title_count >= menu_cap)    {
            int ncap = menu_cap ? menu_cap * 2 : 8;
            menu = df_realloc(menu, (size_t)ncap * sizeof(*menu));
            menu_cap = ncap;
        }
        menu[df_menu_state()->title_count].bx1 = bpos;
        menu[df_menu_state()->title_count].bx2 = bpos+n;
        menu[df_menu_state()->title_count].sx1 = scol;
        menu[df_menu_state()->title_count].sx2 = scol + (int)strlen(title) - tildes - 1;
        menu[df_menu_state()->title_count].sc = 0;
        cp = strchr(title, SHORTCUTCHAR);
        if (cp)
            menu[df_menu_state()->title_count].sc = tolower(*(cp+1));
        df_menu_state()->title_count++;
        bpos += n + MSPACE;
        scol += (int)strlen(title) - tildes + MSPACE;
        ActiveMenu++;
    }
    /* Fill out to the window's full cell width: after the last title
       every remaining byte is a plain space (one byte per cell), so
       moving the NUL right by the number of unused columns extends
       the bar's df_video_state()->background to the right edge. scol-1 is the cell just
       past the last title's right pad, so the unused count is
       WindowWidth-(scol-1). */
    *(df_window_text(wnd)+bpos + df_window_width(wnd) - scol) = '\0';
    ActiveMenu = df_menu_state()->active->PullDown;
}

/* ---------- PAINT Message ---------- */
static void PaintMsg(WINDOW wnd)
{
    if (wnd == df_window_state()->focus)
        df_msg_send(df_window_parent(wnd), ADDSTATUS, 0, 0);
    df_config_set_standard(wnd);
    df_video_puts(wnd, df_window_text(wnd), 0, 0);
    if (wnd->title) {
        df_video_puts(wnd, wnd->title, wnd->wd - strlen(wnd->title) - 1, 0);
    }
    if (df_menu_state()->active->ActiveSelection != -1 &&
            (wnd == df_window_state()->focus || mwnd != NULL || menu_session))    {
        char *sel, *cp;
        int seli = df_menu_state()->active->ActiveSelection;
        int bx1 = menu[seli].bx1;
        int bx2 = menu[seli].bx2;
        /* the substring spans one buffer byte past the title on each
           side: those are the space pad cells, which highlight too */
        int ended = df_window_text(wnd)[bx2+1] != '\0';

        sel = df_malloc(strlen(df_window_text(wnd)) + 1);
        if (ended)
            df_window_text(wnd)[bx2+1] = '\0';
        df_config_set_reverse(wnd);
        memset(sel, '\0', strlen(df_window_text(wnd)) + 1);
        strcpy(sel, df_window_text(wnd)+bx1-1);
        if (ended)
            df_window_text(wnd)[bx2+1] = ' ';
        cp = strchr(sel, CHANGECOLOR);
        if (cp != NULL)
            *(cp + 2) = df_video_state()->background | 0x80;
        df_video_puts(wnd, sel, menu[seli].sx1-1, 0);
        if (mwnd == NULL && wnd == df_window_state()->focus) {
            char *st = ActiveMenu
                [df_menu_state()->active->ActiveSelection].StatusText;
            if (st != NULL)
                df_msg_send(df_window_parent(wnd), ADDSTATUS,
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
        int a = df_screen_alt_convert((int)p1);
        int j;
        for (j = 0; j < df_menu_state()->title_count; j++)    {
            if ((df_window_state()->focus == wnd && menu[j].sc == c) ||
                    (a && menu[j].sc == a))    {
				df_msg_send(wnd, SETFOCUS, true, 0);
                df_msg_send(wnd, MB_SELECTION, j, 0);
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
            (*(mnu->PrepMenu))(df_menu_get_doc_focus(), mnu);
        while (pd->SelectionTitle != NULL)    {
            if (pd->Accelerator == (int) p1)    {
                if (!(pd->Attrib & INACTIVE)) {
                    if (pd->Attrib & TOGGLE)
                        pd->Attrib ^= CHECKED;
                    /* wnd->mnu->Selection is only for highlighting
                       inside visible popdowns; df_menu_state()->current_selection
                       is the extra parameter for ID_WINDOW accel */
                    df_menu_state()->current_selection = sel;
                    df_msg_send(df_menu_get_doc_focus(),
                        SETFOCUS, true, 0);
                    df_msg_post(df_window_parent(wnd),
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
            if (ActiveMenu == NULL || df_menu_state()->active == NULL)
				break;
			sel = df_menu_state()->active->ActiveSelection;
			if (sel == -1)	{
	    		df_window_base_wndproc(MENUBAR, wnd, KEYBOARD, F1, 0);
				return;
			}
			mnu = ActiveMenu+sel;
			if (mwnd == NULL ||
					mnu->Selections[0].SelectionTitle == NULL) {
               	df_help_display(wnd,mnu->Title);
            	return;
			}
            break;
        case DN:    /* down arrow opens the highlighted submenu */
        case '\r':
            if (mwnd == NULL &&
                    df_menu_state()->active->ActiveSelection != -1)
                df_msg_send(wnd, MB_SELECTION,
                    df_menu_state()->active->ActiveSelection, 0);
            break;
        case F10:
            if (wnd != df_window_state()->focus && mwnd == NULL)    {
                df_msg_send(wnd, SETFOCUS, true, 0);
			    if ( df_menu_state()->active->ActiveSelection == -1)
			        df_menu_state()->active->ActiveSelection = 0;
			    df_msg_send(wnd, PAINT, 0, 0);
                break;
            }
            /* fall through */
        case ESC:
            df_msg_post(wnd, CLOSE_POPDOWN, true, 0);
            break;
        case FWD:
            df_menu_state()->active->ActiveSelection++;
            if (df_menu_state()->active->ActiveSelection == df_menu_state()->title_count)
                df_menu_state()->active->ActiveSelection = 0;
            if (menu_session)
                df_msg_send(wnd, MB_SELECTION,
                    df_menu_state()->active->ActiveSelection, 0);
            else 
                df_msg_send(wnd, PAINT, 0, 0);
            break;
        case BS:
            if (df_menu_state()->active->ActiveSelection == 0 ||
					df_menu_state()->active->ActiveSelection == -1)
                df_menu_state()->active->ActiveSelection = df_menu_state()->title_count;
            --df_menu_state()->active->ActiveSelection;
            if (menu_session)
                df_msg_send(wnd, MB_SELECTION,
                    df_menu_state()->active->ActiveSelection, 0);
            else 
                df_msg_send(wnd, PAINT, 0, 0);
            break;
        default:
            break;
    }
}

/* --------------- LEFT_BUTTON / BUTTON_RELEASED Message ---- */
static void LeftButtonMsg(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int i;
    int mx = (int) p1 - df_window_left(wnd);

    if (p2 == df_window_top(wnd))    {
        /* --- compute the selection that the left button hit --- */
        for (i = 0; i < df_menu_state()->title_count; i++)
            if (mx >= menu[i].sx1-1 &&
                    mx <= menu[i].sx2+1)
                break;
        if (i < df_menu_state()->title_count)    {
            if (i != df_menu_state()->active->ActiveSelection || !menu_session)
                df_msg_send(wnd, MB_SELECTION, i, 0);
            return;
        }
    }
    /* click landed outside the menu titles: pass it through to the
       document and close any open popdown */
    df_msg_post(df_window_parent(wnd), msg, p1, p2);
    df_msg_send(wnd, CLOSE_POPDOWN, true, 0);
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
    df_msg_send(wnd, CLOSE_POPDOWN, false, 0);

    /* Prepare creation of pop-down */
    if (mnu->PrepMenu != NULL)
        (*(mnu->PrepMenu))(df_menu_get_doc_focus(), mnu);

    /* A menu with no selections (e.g. the Window menu when no
       document windows are open) gets no pop-down window. Creating
       one anyway would leave an invisible window holding the mouse
       and keyboard captures with wnd->mnu still NULL, and the next
       keystroke would dereference it. */
    if (mnu->Selections[0].SelectionTitle == NULL)    {
        df_menu_state()->active->ActiveSelection = (int) p1;
        df_msg_send(wnd, PAINT, 0, 0);
        return;
    }

    wd = df_menu_width(mnu->Selections);

    if (offset > df_window_width(wnd)-wd)
        offset = df_window_width(wnd)-wd;

    /* Create and activate pop-down */
    mwnd = df_window_create(POPDOWNMENU, NULL,
                df_window_left(wnd)+offset, df_window_top(wnd)+1,
                df_menu_height(mnu->Selections),
                wd,
                NULL,
                wnd,
                NULL,
                SHADOW);

    df_msg_send(mwnd, BUILD_SELECTIONS, (PARAM) mnu, 0);
    df_msg_send(mwnd, SETFOCUS, true, 0);
    df_msg_send(mwnd, SHOW_WINDOW, 0, 0);
    menu_session = true;

    /* Repaint the menubar with the new situation */
    df_menu_state()->active->ActiveSelection = (int) p1;
    df_msg_send(wnd, PAINT, 0, 0);
}

/* --------- COMMAND Message ---------- */
static void CommandMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
	if (p1 == ID_HELP)	{
    	df_window_base_wndproc(MENUBAR, wnd, COMMAND, p1, p2);
		return;
	}
    df_msg_send(wnd, CLOSE_POPDOWN, true, 0);
    df_msg_post(df_window_parent(wnd), COMMAND, p1, p2);
}

/* --------------- CLOSE_POPDOWN Message --------------- */
static void ClosePopdownMsg(WINDOW wnd, PARAM p1)
{
    if (mwnd == NULL && !menu_session)
        p1 = true;
    if (mwnd != NULL)
        df_msg_send(mwnd, CLOSE_WINDOW, 0, 0);
    if (p1)    {
        menu_session = false;
        df_menu_state()->active->ActiveSelection = -1;
        df_msg_send(df_menu_get_doc_focus(), SETFOCUS, true, 0);
        df_msg_send(wnd, PAINT, 0, 0);
    }
}

/* ---------------- CLOSE_WINDOW Message --------------- */
static void CloseWindowMsg(char *text)
{
    if (text != NULL)
        free(text);
    df_menu_state()->title_count = 0;
    menu_session = false;
    if (df_menu_state()->active != NULL)
        df_menu_state()->active->ActiveSelection = -1;
    ActiveMenu = NULL;
    df_menu_state()->active = NULL;
}

/* --- Window processing module for MENUBAR window class --- */
int df_menubar_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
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
            if (!df_window_is_visible(wnd) || df_window_text(wnd) == NULL)
                break;
            PaintMsg(wnd);
            return false;
        case BORDER:
		    if (mwnd == NULL)
				df_msg_send(wnd, PAINT, 0, 0);
            return true;
        case KEYBOARD:
            KeyboardMsg(wnd, p1);
            return true;
        case MOUSE_MOVED:
            /* --- hover across menu titles while a menu is open --- */
            if (df_menu_state()->active->ActiveSelection != -1)    {
                int i;
                int mx = (int) p1 - df_window_left(wnd);
                for (i = 0; i < df_menu_state()->title_count; i++)
                    if (mx >= menu[i].sx1-1 &&
                            mx <= menu[i].sx2+1)
                        break;
                if ((i < df_menu_state()->title_count) && (p2 == df_window_top(wnd)) &&
                        (i != df_menu_state()->active->ActiveSelection))    {
                    df_menu_state()->active->ActiveSelection = i;
                    if (menu_session)
                        df_msg_send(wnd, MB_SELECTION,
                            df_menu_state()->active->ActiveSelection, 0);
                    else
                        df_msg_send(wnd, PAINT, 0, 0);
                }
            }
            break;
        case BUTTON_RELEASED:
        case LEFT_BUTTON:
            LeftButtonMsg(wnd, msg, p1, p2);
            return true;
        case MB_SELECTION:
            SelectionMsg(wnd, p1);
            break;
        case COMMAND:
            CommandMsg(wnd, p1, p2);
            return true;
        case INSIDE_WINDOW:
            return df_rect_inside(p1, p2, df_window_rect(wnd));
        case CLOSE_POPDOWN:
            ClosePopdownMsg(wnd, p1);
            break;
        case DEADCHILD:
            mwnd = NULL;
            return true;
        case CLOSE_WINDOW: {
            /* the base close frees wnd, so its text pointer must be
               saved first; the buffer itself is not freed by it */
            char *mtext = df_window_text(wnd);
            rtn = df_window_base_wndproc(MENUBAR, wnd, msg, p1, p2);
            CloseWindowMsg(mtext);
            return rtn;
        }
        default:
            break;
    }
    return df_window_base_wndproc(MENUBAR, wnd, msg, p1, p2);
}

/* ------------- reset the MENUBAR -------------- */
static void reset_menubar(WINDOW wnd)
{
    /* The buffer holds title bytes plus the escape sequences
       df_menu_copy_command expands '~' shortcuts into, plus trailing space
       fill out to the window width; in the worst case every visible
       character carries a shortcut, so bytes can reach ~6x the cell
       count. Allocate and space-fill the whole range -- the gap
       cells between titles and the right-edge fill are read as
       spaces. */
    df_window_set_text(wnd, df_realloc(df_window_text(wnd), df_screen_get_width()*8+128));
    memset(df_window_text(wnd), ' ', df_screen_get_width()*8+128);
    *(df_window_text(wnd)+df_window_width(wnd)) = '\0';
}

WINDOW df_menu_get_doc_focus(void)
{
	WINDOW wnd = df_app_state()->window;
	if (wnd != NULL)	{
		wnd = df_window_last_child(wnd);
		while (wnd != NULL && (df_window_class(wnd) == MENUBAR ||
							df_window_class(wnd) == STATUSBAR))
			wnd = df_window_prev_sibling(wnd);
		if (wnd != NULL)
			while (wnd->childfocus != NULL)
				wnd = wnd->childfocus;
	}
	return wnd ? wnd : df_app_state()->window;
}
