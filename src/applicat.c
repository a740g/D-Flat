/* ------------- applicat.c ------------- */

#include "dflat.h"
#include <sys/stat.h>

static DF_AppState app_state = { .name = "D-Flat" };
DF_AppState *df_app_state(void)
{
    return &app_state;
}




static void CreateMenu(WINDOW);
static void CreateStatusBar(WINDOW);
static void SelectColors(WINDOW);

static void SelectTexture(void);
static void SelectBorder(WINDOW);
static void SelectTitle(WINDOW);
static void SelectStatusBar(WINDOW);
static void SelectResizable(WINDOW);
static void ApplyWindowChrome(WINDOW);

static WINDOW oldFocus;
static void CloseAll(WINDOW, int);
static void MoreWindows(WINDOW);
static void ChooseWindow(WINDOW, int);
static int DisplayPrep(WINDOW, MESSAGE, PARAM, PARAM);
static int WindowSel;
/* Window-menu title strings are built at runtime ("~N. " + window
   name) into heap buffers that grow to the actual title length --
   window names have no arbitrary length cap. The number of slots is
   bounded by the Window menu's selection entries, not by storage. */
static char **MenuTitles;
static int MenuTitleCap;
/* The Window menu's selection list is rebuilt on every df_app_prep_window_menu
   call into this growable array -- its size follows the actual number
   of document windows, not a fixed slot count. */
static struct PopDown *WindowMenuSels;
static int WindowMenuCap;

static char *SetWindowMenuTitle(int slot, const char *name)
{
    char prefix[16];
    size_t need;
    if (slot >= MenuTitleCap)    {
        int ncap = MenuTitleCap ? MenuTitleCap * 2 : 16;
        while (slot >= ncap)
            ncap *= 2;
        MenuTitles = df_realloc(MenuTitles,
                               (size_t)ncap * sizeof(char *));
        memset(MenuTitles + MenuTitleCap, 0,
               (size_t)(ncap - MenuTitleCap) * sizeof(char *));
        MenuTitleCap = ncap;
    }
    snprintf(prefix, sizeof prefix, "~%d. ", slot + 1);
    need = strlen(prefix) + (name ? strlen(name) : 0) + 1;
    if (MenuTitles[slot] == NULL)
        MenuTitles[slot] = df_malloc(need);
    else if (strlen(MenuTitles[slot]) + 1 < need)
        MenuTitles[slot] = df_realloc(MenuTitles[slot], need);
    strcpy(MenuTitles[slot], prefix);
    if (name)
        strcat(MenuTitles[slot], name);
    return MenuTitles[slot];
}

static char Cwd[MAXPATH];

/* The top-level application window is framed by the native OS window
   (platform provides the title bar, borders, min/max/close buttons and
   window menu). It is the only window with a NULL parent: every other
   window created with a NULL parent is reparented to df_app_state()->window
   by df_window_create. */
static bool OsFramedWindow(WINDOW wnd)
{
    return df_window_parent(wnd) == NULL && df_window_class(wnd) == APPLICATION;
}

/* Route an OS window-close request (titlebar X, Alt+F4, taskbar)
   through the normal D-Flat close path so save prompts etc. run.
   df_msg_request_close defers the close until any modal dialog
   has unwound. */
static bool OsWindowClosing(void)
{
    return df_msg_request_close() ? true : false;
}

/* Forward the grid resize to the application window synchronously.
   On Windows WM_SIZE is dispatched inside the modal move/size loop,
   so df_msg_dispatch cannot post SCREEN_RESIZED until the drag ends;
   running the relayout here lets the client area track the drag.
   Reentrancy-guarded: a nested event pump during relayout must not
   retrigger it. */
static bool OsScreenResizing = false;
static void OsScreenResized(uint16_t w, uint16_t h)
{
    (void)w; (void)h;
    if (df_msg_state()->initializing || OsScreenResizing || df_app_state()->window == NULL)
        return;
    OsScreenResizing = true;
    df_msg_send(df_app_state()->window, SCREEN_RESIZED,
                (PARAM)df_screen_get_width(), (PARAM)df_screen_get_height());
    OsScreenResizing = false;
}

/* --------------- CREATE_WINDOW Message -------------- */
static int CreateWindowMsg(WINDOW wnd)
{
    int rtn;
    bool grid_restored = false;
	df_app_state()->window = wnd;
	getcwd(Cwd, sizeof Cwd);
    if (OsFramedWindow(wnd))    {
        /* Strip the attributes that would make D-Flat draw its own
           frame/title/window-controls or handle move, size, minimize,
           maximize and close internally. With these cleared the
           geometry macros yield: menubar on client row 0, status bar
           on the last row, and the rest as client area. The window
           title string is kept for the Window menu and to sync the
           native OS title. */
        df_window_clear_attrib(wnd, HASBORDER | HASTITLEBAR | CONTROLBOX |
            MINMAXBOX | MOVEABLE | SIZEABLE | SHADOW);
        df_screen_set_close_callback(OsWindowClosing);
        df_screen_set_resize_callback(OsScreenResized);
        df_screen_set_window_title(df_window_title(wnd));
    }
    if (df_config()->Border)
        df_dial_set_check_box(df_display_dialog(), ID_BORDER);
    if (df_config()->Title)
        df_dial_set_check_box(df_display_dialog(), ID_TITLE);
    if (df_config()->Resizable)
        df_dial_set_check_box(df_display_dialog(), ID_RESIZABLE);
    if (df_config()->StatusBar)
        df_dial_set_check_box(df_display_dialog(), ID_STATUSBAR);
    if (df_config()->Texture)
        df_dial_set_check_box(df_display_dialog(), ID_TEXTURE);
    if (df_config()->mono == 1)
        df_radio_push(df_display_dialog(), ID_MONO);
    else if (df_config()->mono == 2)
        df_radio_push(df_display_dialog(), ID_REVERSE);
    else
        df_radio_push(df_display_dialog(), ID_COLOR);
    if (df_config()->Zoom > 0)
        df_screen_set_zoom(df_config()->Zoom);
    int scr_w = df_screen_get_width(), scr_h = df_screen_get_height();
    if (df_config()->CellsX > 0 && df_config()->CellsY > 0)
        df_screen_set_cell_size((uint16_t)df_config()->CellsX, (uint16_t)df_config()->CellsY);
    grid_restored = (df_screen_get_width() != scr_w || df_screen_get_height() != scr_h);
    {
        int z = df_screen_get_zoom();
        df_radio_push(df_display_dialog(), z == 2 ? ID_ZOOM2 :
                                  (z >= 3 ? ID_ZOOM3 : ID_ZOOM1));
    }
    SelectColors(wnd);
    SelectBorder(wnd);
    SelectTitle(wnd);
    SelectStatusBar(wnd);
    SelectResizable(wnd);
    ApplyWindowChrome(wnd);
    rtn = df_window_base_wndproc(APPLICATION, wnd, CREATE_WINDOW, 0, 0);
    if (wnd->extension != NULL)
        CreateMenu(wnd);
    CreateStatusBar(wnd);
    /* If df_screen_set_cell_size changed the grid after the window geometry was
       computed, refill the window now that menu/status bar exist
       (same as a SCREEN_RESIZED). */
    if (grid_restored)
        df_msg_send(wnd, SIZE, (PARAM)(df_screen_get_width() - 1),
                    (PARAM)(df_screen_get_height() - 1));
    df_msg_send(NULL, SHOW_MOUSE, 0, 0);
    return rtn;
}

/* --------- ADDSTATUS Message ---------- */
static void AddStatusMsg(WINDOW wnd, PARAM p1)
{
    if (wnd->StatusBar != NULL)    {
        if (p1 && *(char *)p1)
            df_msg_send(wnd->StatusBar, SETTEXT, p1, 0);
        else 
            df_msg_send(wnd->StatusBar, CLEARTEXT, 0, 0);
        df_msg_send(wnd->StatusBar, PAINT, 0, 0);
    }
}

/* -------- SETFOCUS Message -------- */
static void SetFocusMsg(WINDOW wnd, bool p1)
{
    if (p1)
        df_msg_send(df_window_state()->focus, SETFOCUS, false, 0);
    df_window_state()->focus = p1 ? wnd : NULL;
	df_msg_send(NULL, HIDE_CURSOR, 0, 0);
	if (df_window_is_visible(wnd))
	    df_msg_send(wnd, BORDER, 0, 0);
	else 
	    df_msg_send(wnd, SHOW_WINDOW, 0, 0);
}

/* ------- SIZE Message -------- */
static void df_editbox_size_msg(WINDOW wnd, PARAM p1, PARAM p2)
{
    bool WasVisible;
    if (OsFramedWindow(wnd))    {
        /* the top-level window always fills the text grid, which is
           the client area of the native OS window */
        if ((int) p1 > df_screen_get_width()-1)
            p1 = df_screen_get_width()-1;
        if ((int) p2 > df_screen_get_height()-1)
            p2 = df_screen_get_height()-1;
    }
    WasVisible = df_window_is_visible(wnd);
    if (WasVisible)
        df_msg_send(wnd, HIDE_WINDOW, 0, 0);
    if (p1-df_window_left(wnd) < 30)
        p1 = df_window_left(wnd) + 30;
    df_window_base_wndproc(APPLICATION, wnd, SIZE, p1, p2);
    CreateMenu(wnd);
    CreateStatusBar(wnd);
    if (WasVisible)
        df_msg_send(wnd, SHOW_WINDOW, 0, 0);
}

/* ----------- KEYBOARD Message ------------ */
static int KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if (df_window_state()->moving || df_window_state()->sizing || (int) p1 == F1)
        return df_window_base_wndproc(APPLICATION, wnd, KEYBOARD, p1, p2);
    switch ((int) p1)    {
        case ALT_F4:
			if (OsFramedWindow(wnd) || df_window_test_attrib(wnd, CONTROLBOX))
	            df_msg_request_close();
            return true;
        case ALT_F6:
            df_list_set_next_focus();
            return true;
        case ALT_HYPHEN:
			if (df_window_test_attrib(wnd, CONTROLBOX))
	            df_menu_build_system(wnd);
            return true;
        default:
            break;
    }
    df_msg_post(wnd->MenuBarWnd, KEYBOARD, p1, p2);
    return true;
}

/* --------- SHIFT_CHANGED Message -------- */
static void ShiftChangedMsg(WINDOW wnd, PARAM p1)
{
    if ((int)p1 & ALTKEY)
        df_msg_state()->alt_down = true;
    else if (df_msg_state()->alt_down)    {
        df_msg_state()->alt_down = false;
        if (wnd->MenuBarWnd != df_window_state()->focus)
            df_msg_send(NULL, HIDE_CURSOR, 0, 0);
        df_msg_send(wnd->MenuBarWnd, KEYBOARD, F10, 0);
    }
}

/* -------- COMMAND Message ------- */
static void CommandMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    switch ((int)p1)    {
        case ID_HELP:
            df_help_display(wnd, df_app_state()->name);
            break;
        case ID_HELPHELP:
            df_help_display(wnd, "HelpHelp");
            break;
        case ID_EXTHELP:
            df_help_display(wnd, "ExtHelp");
            break;
        case ID_KEYSHELP:
            df_help_display(wnd, "KeysHelp");
            break;
        case ID_HELPINDEX:
            df_help_display(wnd, "HelpIndex");
            break;
        case ID_LOG:
            df_log_open(wnd);
            break;
        case ID_EXIT:
        case ID_SYSCLOSE:
            df_msg_request_close();
            break;
        case ID_DISPLAY:
            if (df_dial_dialog(wnd, df_display_dialog(), true, DisplayPrep))    {
				if (df_window_state()->focus == wnd->MenuBarWnd || df_window_state()->focus == wnd->StatusBar)
					oldFocus = df_app_state()->window;
				else 
					oldFocus = df_window_state()->focus;
                df_msg_send(wnd, HIDE_WINDOW, 0, 0);
                SelectColors(wnd);
                SelectBorder(wnd);
                SelectTitle(wnd);
                SelectStatusBar(wnd);
                SelectResizable(wnd);
                ApplyWindowChrome(wnd);
                SelectTexture();
                {
                    /* The dialog only offers 1x/2x/3x; zooms above 3
                       display as 3x. Only apply when the selection
                       differs from what was shown, so OK on an
                       unchanged dialog never snaps a higher zoom. */
                    int z = df_screen_get_zoom();
                    int shown = z == 2 ? 2 : (z >= 3 ? 3 : 1);
                    int zoom = df_radio_setting(df_display_dialog(), ID_ZOOM2) ? 2 :
                               df_radio_setting(df_display_dialog(), ID_ZOOM3) ? 3 : 1;
                    if (zoom != shown)
                        df_screen_set_zoom(zoom);
                    df_config()->Zoom = df_screen_get_zoom();
                }
                CreateMenu(wnd);
                CreateStatusBar(wnd);
                df_msg_send(wnd, SHOW_WINDOW, 0, 0);
			    df_msg_send(oldFocus, SETFOCUS, true, 0);
            }
            break;
        case ID_SAVEOPTIONS:
            df_config()->CellsX = df_screen_get_width();
            df_config()->CellsY = df_screen_get_height();
            df_config_save();
            break;
        case ID_WINDOW:
            ChooseWindow(wnd, df_menu_state()->current_selection-2);
            break;
        case ID_CLOSEALL:
            CloseAll(wnd, false);
            break;
        case ID_MOREWINDOWS:
            MoreWindows(wnd);
            break;
        case ID_SYSRESTORE:
        case ID_SYSMOVE:
        case ID_SYSSIZE:
        case ID_SYSMINIMIZE:
        case ID_SYSMAXIMIZE:
            df_window_base_wndproc(APPLICATION, wnd, COMMAND, p1, p2);
            break;
        default:
            if (df_window_state()->focus != wnd->MenuBarWnd && df_window_state()->focus != wnd)
                df_msg_post(df_window_state()->focus, COMMAND, p1, p2);
            break;
    }
}

/* --------- CLOSE_WINDOW Message -------- */
static int CloseWindowMsg(WINDOW wnd)
{
    int rtn;
    CloseAll(wnd, true);
	WindowSel = 0;
    df_msg_post(NULL, STOP, 0, 0);
    rtn = df_window_base_wndproc(APPLICATION, wnd, CLOSE_WINDOW, 0, 0);
    df_help_unload();
	df_app_state()->window = NULL;
    chdir(Cwd);    /* restore the startup directory (file dialogs chdir) */
    return rtn;
}

/* --------- SCREEN_RESIZED support --------- */

/* ---- keep a single window inside the current screen bounds ---- */
static void ClampWindow(WINDOW wnd)
{
    int cl = df_window_left(wnd);
    int ct = df_window_top(wnd);
    int cw = df_window_width(wnd);
    int ch = df_window_height(wnd);
    if (cw > df_screen_get_width())
        cw = df_screen_get_width();
    if (ch > df_screen_get_height())
        ch = df_screen_get_height();
    if (cw != df_window_width(wnd) || ch != df_window_height(wnd))
        df_msg_send(wnd, SIZE, (PARAM)(cl + cw - 1), (PARAM)(ct + ch - 1));
    if (cl + df_window_width(wnd) > df_screen_get_width())
        df_msg_send(wnd, MOVE,
            (PARAM)(df_screen_get_width() - df_window_width(wnd) > 0 ?
                    df_screen_get_width() - df_window_width(wnd) : 0),
            (PARAM)df_window_top(wnd));
    if (ct + df_window_height(wnd) > df_screen_get_height())
        df_msg_send(wnd, MOVE, (PARAM)df_window_left(wnd),
            (PARAM)(df_screen_get_height() - df_window_height(wnd) > 0 ?
                    df_screen_get_height() - df_window_height(wnd) : 0));
    if (df_window_left(wnd) < 0)
        df_msg_send(wnd, MOVE, 0, (PARAM)df_window_top(wnd));
    if (df_window_top(wnd) < 0)
        df_msg_send(wnd, MOVE, (PARAM)df_window_left(wnd), 0);
}

/* ---- clamp a window and all of its descendants ---- */
static void ClampWindowTree(WINDOW wnd)
{
    WINDOW child = df_window_first_child(wnd);
    while (child != NULL)    {
        ClampWindow(child);
        ClampWindowTree(child);
        child = df_window_next_sibling(child);
    }
}

/* --------- SCREEN_RESIZED Message -------- */
static void ScreenResizedMsg(WINDOW wnd)
{
    /* The application window is the root container: it always
       fills the client area. df_editbox_size_msg rebuilds the menu bar and
       status bar for the new dimensions. This must be unconditional --
       the previous "did it fill the old screen?" check could never
       succeed on the first resize (no previous screen size was ever
       recorded), leaving the window at its creation size. */
    df_msg_send(wnd, SIZE, (PARAM)(df_screen_get_width() - 1),
                (PARAM)(df_screen_get_height() - 1));
    ClampWindow(wnd);
    ClampWindowTree(wnd);
}

/* --- APPLICATION Window Class window processing module --- */
int df_application_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            return CreateWindowMsg(wnd);
        case HIDE_WINDOW:
            if (wnd == df_window_state()->focus)
                df_window_state()->focus = NULL;
            break;
        case ADDSTATUS:
            AddStatusMsg(wnd, p1);
            return true;
        case SETFOCUS:
            if ((int)p1 == (df_window_state()->focus != wnd))    {
                SetFocusMsg(wnd, (bool) p1);
                return true;
            }
            break;
        case SIZE:
            df_editbox_size_msg(wnd, p1, p2);
            return true;
        case MINIMIZE:
        case MAXIMIZE:
        case RESTORE:
            /* window minimize/maximize/restore is handled by the
               native OS window, not by D-Flat */
            return true;
        case MOVE:
            if (OsFramedWindow(wnd))    {
                /* the top-level window is pinned to the text grid */
                p1 = 0;
                p2 = 0;
            }
            break;
        case KEYBOARD:
            return KeyboardMsg(wnd, p1, p2);
        case SHIFT_CHANGED:
            ShiftChangedMsg(wnd, p1);
            return true;
        case PAINT:
            if (df_window_is_visible(wnd))    {
                int cl = df_config()->Texture ? APPLCHAR : ' ';
                df_window_clear(wnd, (RECT *)p1, cl);
            }
            return true;
        case COMMAND:
            CommandMsg(wnd, p1, p2);
            return true;
        case CLOSE_WINDOW:
            return CloseWindowMsg(wnd);
        case SCREEN_RESIZED:
            ScreenResizedMsg(wnd);
            return true;
        default:
            break;
    }
    return df_window_base_wndproc(APPLICATION, wnd, msg, p1, p2);
}

/* -------- Create the menu bar -------- */
static void CreateMenu(WINDOW wnd)
{
    df_window_add_attrib(wnd, HASMENUBAR);
    if (wnd->MenuBarWnd != NULL)
        df_msg_send(wnd->MenuBarWnd, CLOSE_WINDOW, 0, 0);
    /* The application title is shown in the native OS caption
       (df_screen_set_window_title); it is not repeated on the menu bar. */
    wnd->MenuBarWnd = df_window_create(MENUBAR,
                        NULL,
                        df_window_client_left(wnd),
                        df_window_client_top(wnd)-1,
                        1,
                        df_window_client_width(wnd),
                        NULL,
                        wnd,
                        NULL,
                        0);
    df_msg_send(wnd->MenuBarWnd,BUILDMENU,
        (PARAM)wnd->extension,0);
    df_window_add_attrib(wnd->MenuBarWnd, VISIBLE);
}

/* ----------- Create the status bar ------------- */
static void CreateStatusBar(WINDOW wnd)
{
    if (wnd->StatusBar != NULL)    {
        df_msg_send(wnd->StatusBar, CLOSE_WINDOW, 0, 0);
        wnd->StatusBar = NULL;
    }
    if (df_window_test_attrib(wnd, HASSTATUSBAR))    {
        wnd->StatusBar = df_window_create(STATUSBAR,
                            NULL,
                            df_window_client_left(wnd),
                            df_window_bottom(wnd),
                            1,
                            df_window_client_width(wnd),
                            NULL,
                            wnd,
                            NULL,
                            0);
        df_window_add_attrib(wnd->StatusBar, VISIBLE);
    }
}

/* -------- return the name of a document window ------- */
static char *WindowName(WINDOW wnd)
{
    if (df_window_title(wnd) == NULL)    {
        if (df_window_class(wnd) == DIALOG)
            return ((DBOX *)(wnd->extension))->HelpName;
        else 
            return "Untitled";
    }
    else
        return df_window_title(wnd);
}

/* Default no-op menu-preparation callbacks. Applications provide
   strong definitions (memopad does) which override these weak ones;
   command-line tools that link the library without an application
   get harmless defaults instead of undefined symbols. */
__attribute__((weak)) void PrepFileMenu(void *w, struct Menu *mnu)
{
    (void)w; (void)mnu;
}

__attribute__((weak)) void PrepEditMenu(void *w, struct Menu *mnu)
{
    (void)w; (void)mnu;
}

__attribute__((weak)) void PrepSearchMenu(void *w, struct Menu *mnu)
{
    (void)w; (void)mnu;
}

/* ----------- Prepare the Window menu ------------ */
void df_app_prep_window_menu(void *w, struct Menu *mnu)
{
    WINDOW wnd = w;
    WINDOW cwnd;
    int MenuNo = 0;      /* number of document windows        */
    int shown = 0;       /* document entries actually listed  */
    int maxshow;         /* entries that fit on the screen    */
    int i, idx, need, docidx;
    struct PopDown *pd;
    mnu->Selection = 0;
    oldFocus = NULL;
    /* reset the placeholder titles for unused slots */
    for (i = 0; i < MenuTitleCap; i++)
        SetWindowMenuTitle(i, NULL);
    /* count the document windows first so the selection array can be
       sized to the real demand; a popdown menu can only display about
       one screen of rows, so entries beyond that go to More Windows */
    maxshow = df_screen_get_height() - 6;
    if (maxshow < 1)
        maxshow = 1;
    if (df_window_class(wnd) != APPLICATION && df_app_state()->window != NULL) {
        oldFocus = wnd;
        cwnd = df_window_first_child(df_app_state()->window);
        while (cwnd != NULL)    {
            if (df_window_is_visible(cwnd) && df_window_class(cwnd) != MENUBAR &&
                    df_window_class(cwnd) != STATUSBAR)
                MenuNo++;
            cwnd = df_window_next_sibling(cwnd);
        }
    }
    /* layout: [0] Close all, [1] separator, docs..., [More], sentinel */
    need = 3 + df_min(MenuNo, maxshow) + (MenuNo > maxshow ? 1 : 0) + 1;
    if (need > WindowMenuCap)    {
        int ncap = WindowMenuCap ? WindowMenuCap : 16;
        while (ncap < need)
            ncap *= 2;
        WindowMenuSels = df_realloc(WindowMenuSels,
            (size_t)ncap * sizeof(struct PopDown));
        WindowMenuCap = ncap;
    }
    pd = WindowMenuSels;
    memset(pd, 0, (size_t)need * sizeof(struct PopDown));
    pd[0].ActionId = ID_CLOSEALL;
    pd[0].help = "#ID_CLOSEALL";
    if (MenuNo)
        pd[0].SelectionTitle = "~Close all";
    pd[1].SelectionTitle = SEPCHAR;
    idx = 2;
    docidx = 0;
    if (MenuNo)    {
        cwnd = df_window_first_child(df_app_state()->window);
        while (cwnd != NULL)    {
            if (df_window_is_visible(cwnd) && df_window_class(cwnd) != MENUBAR &&
                    df_window_class(cwnd) != STATUSBAR)    {
                if (shown < maxshow)    {
                    pd = WindowMenuSels + idx;
                    pd->SelectionTitle =
                        SetWindowMenuTitle(shown, WindowName(cwnd));
                    pd->ActionId = ID_WINDOW;
                    pd->help = "#ID_WINDOW";
                    if (shown < 9) {
                        /* ALT_1..ALT_8 are contiguous but ALT_9 and
                           ALT_0 live elsewhere in the keycode space */
                        static const int alt_digits[] = {
                            ALT_1, ALT_2, ALT_3, ALT_4, ALT_5,
                            ALT_6, ALT_7, ALT_8, ALT_9 };
                        pd->Accelerator = alt_digits[shown];
                    }
                    if (cwnd == oldFocus)    {
                        pd->Attrib |= CHECKED;
                        mnu->Selection = idx;
                    }
                    idx++;
                    shown++;
                }
                docidx++;
            }
            cwnd = df_window_next_sibling(cwnd);
        }
    }
    if (docidx > shown)    {
        /* overflow: offer the More Windows dialog instead */
        pd = WindowMenuSels + idx;
        pd->SelectionTitle = "~More Windows...";
        pd->ActionId = ID_MOREWINDOWS;
        pd->help = "#ID_MOREWINDOWS";
        idx++;
        if (mnu->Selection == 0)
            mnu->Selection = idx - 1;
    }
    mnu->Selections = WindowMenuSels;
}

/* window processing module for the Display dialog box: refresh the
   zoom radio each time the dialog opens so it reflects the current
   df_screen_get_zoom() (zoom can change at runtime via df_screen_set_zoom) */
static int DisplayPrep(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    switch (msg)    {
        case INITIATE_DIALOG:
            {
                int z = df_screen_get_zoom();
                df_radio_push(df_display_dialog(), z == 2 ? ID_ZOOM2 :
                                          (z >= 3 ? ID_ZOOM3 : ID_ZOOM1));
            }
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

/* window processing module for the More Windows dialog box */
static int WindowPrep(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    switch (msg)    {
        case INITIATE_DIALOG:    {
            WINDOW wnd1;
            WINDOW cwnd = df_dial_control_window(df_windows_dialog(),ID_WINDOWLIST);
            int sel = 0;
            if (cwnd == NULL)
                return false;
			wnd1 = df_window_first_child(df_app_state()->window);
			while (wnd1 != NULL)	{
                if (df_window_is_visible(wnd1) && wnd1 != wnd &&
						df_window_class(wnd1) != MENUBAR &&
                        	df_window_class(wnd1) != STATUSBAR)    {
                    if (wnd1 == oldFocus)
                        WindowSel = sel;
                    df_msg_send(cwnd, ADDTEXT,
                        (PARAM) WindowName(wnd1), 0);
                    sel++;
                }
				wnd1 = df_window_next_sibling(wnd1);
            }
            df_msg_send(cwnd, LB_SETSELECTION, WindowSel, 0);
            df_window_add_attrib(cwnd, VSCROLLBAR);
            df_msg_post(cwnd, SHOW_WINDOW, 0, 0);
            break;
        }
        case COMMAND:
            switch ((int) p1)    {
                case ID_OK:
                    if ((int)p2 == 0)
                        WindowSel = df_msg_send(
                                    df_dial_control_window(df_windows_dialog(),
                                    ID_WINDOWLIST),
                                    LB_CURRENTSELECTION, 0, 0);
                    break;
                case ID_WINDOWLIST:
                    if ((int) p2 == LB_CHOOSE)
                        df_msg_send(wnd, COMMAND, ID_OK, 0);
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

/* ---- the More Windows command on the Window menu ---- */
static void MoreWindows(WINDOW wnd)
{
    if (df_dial_dialog(wnd, df_windows_dialog(), true, WindowPrep))
        ChooseWindow(wnd, WindowSel);
}

/* ----- user chose a window from the Window menu
        or the More Window dialog box ----- */
static void ChooseWindow(WINDOW wnd, int WindowNo)
{
    WINDOW cwnd = df_window_first_child(wnd);
	while (cwnd != NULL)	{
        if (df_window_is_visible(cwnd) &&
				df_window_class(cwnd) != MENUBAR &&
                	df_window_class(cwnd) != STATUSBAR) {
            if (WindowNo-- == 0)
                break;
        }
		cwnd = df_window_next_sibling(cwnd);
    }
    if (cwnd != NULL)    {
        df_msg_send(cwnd, SETFOCUS, true, 0);
        if (cwnd->condition == ISMINIMIZED)
            df_msg_send(cwnd, RESTORE, 0, 0);
    }
}

/* ----- Close all document windows ----- */
static void CloseAll(WINDOW wnd, int closing)
{
    WINDOW wnd1, wnd2;
    df_msg_send(wnd, SETFOCUS, true, 0);
	wnd1 = df_window_last_child(wnd);
	while (wnd1 != NULL)	{
		wnd2 = df_window_prev_sibling(wnd1);
        if (df_window_is_visible(wnd1) &&
				df_window_class(wnd1) != MENUBAR &&
					df_window_class(wnd1) != STATUSBAR)    {
	        df_window_clear_visible(wnd1);
    	    df_msg_send(wnd1, CLOSE_WINDOW, 0, 0);
		}
		wnd1 = wnd2;
    }
    if (!closing)
        df_msg_send(wnd, PAINT, 0, 0);
}


static void DoWindowColors(WINDOW wnd)
{
    WINDOW cwnd;
    df_window_init_colors(wnd);
	cwnd = df_window_first_child(wnd);
	while (cwnd != NULL)	{
        DoWindowColors(cwnd);
        if (df_window_class(cwnd) == TEXT && df_window_text(cwnd) != NULL)
            df_msg_send(cwnd, CLEARTEXT, 0, 0);
		cwnd = df_window_next_sibling(cwnd);
    }
}

/* ----- set up colors for the application window ------ */
static void SelectColors(WINDOW wnd)
{
    if (df_radio_setting(df_display_dialog(), ID_MONO))
        df_config()->mono = 1;
    else if (df_radio_setting(df_display_dialog(), ID_REVERSE))
        df_config()->mono = 2;
    else
        df_config()->mono = 0;

    if (df_config()->mono == 1)
        memcpy(df_config()->clr, df_mono_table(), sizeof df_config()->clr);
    else if (df_config()->mono == 2)
        memcpy(df_config()->clr, df_reverse_table(), sizeof df_config()->clr);
    else
        memcpy(df_config()->clr, df_color_table(), sizeof df_config()->clr);
    DoWindowColors(wnd);
}


/* ----- select the screen texture ----- */
static void SelectTexture(void)
{
    df_config()->Texture = df_checkbox_setting(df_display_dialog(), ID_TEXTURE);
}

/* -- select whether the application screen has a border -- */
static void SelectBorder(WINDOW wnd)
{
    df_config()->Border = df_checkbox_setting(df_display_dialog(), ID_BORDER);
    if (OsFramedWindow(wnd))
        return;    /* the OS window provides the frame */
    if (df_config()->Border)
        df_window_add_attrib(wnd, HASBORDER);
    else
        df_window_clear_attrib(wnd, HASBORDER);
}

/* select whether the application screen has a status bar */
static void SelectStatusBar(WINDOW wnd)
{
    df_config()->StatusBar = df_checkbox_setting(df_display_dialog(), ID_STATUSBAR);
    if (df_config()->StatusBar)
        df_window_add_attrib(wnd, HASSTATUSBAR);
    else
        df_window_clear_attrib(wnd, HASSTATUSBAR);
}

/* select whether the application screen has a title bar */
static void SelectTitle(WINDOW wnd)
{
    df_config()->Title = df_checkbox_setting(df_display_dialog(), ID_TITLE);
    if (OsFramedWindow(wnd))
        return;    /* the OS window provides the title bar */
    if (df_config()->Title)
        df_window_add_attrib(wnd, HASTITLEBAR);
    else
        df_window_clear_attrib(wnd, HASTITLEBAR);
}

/* select whether the OS window can be interactively resized */
static void SelectResizable(WINDOW wnd)
{
    df_config()->Resizable = df_checkbox_setting(df_display_dialog(), ID_RESIZABLE);
    (void)wnd;
}

/* Push the cfg window options to the native OS window. Only the
   OS-framed application window has native chrome; for it the Title
   checkbox maps to the caption (title bar plus its min/max/close
   buttons, which live in the caption) and Border maps to the sizing
   frame. Everything else keeps full chrome. */
static void ApplyWindowChrome(WINDOW wnd)
{
    unsigned decor;
    if (!OsFramedWindow(wnd))
        return;
    decor = DF_DECOR_TASKBAR;
    if (df_config()->Title)
        decor |= DF_DECOR_TITLE | DF_DECOR_MINIMIZE |
                 DF_DECOR_MAXIMIZE | DF_DECOR_CLOSE;
    if (df_config()->Border)
        decor |= DF_DECOR_FRAME;
    df_screen_set_window_chrome(decor);
    df_screen_set_window_resizable(df_config()->Resizable);
}


/* -------- df_app_classify_args --------
   Split argv[1..] into option arguments and file arguments.

   An argument is an option when it starts with '/' or '-', has a
   nonempty remainder containing no path separator, and does not name
   an existing file (so POSIX absolute paths like /tmp/x and existing
   dash-named files stay file arguments). A bare "--" ends option
   processing; everything after it is a file argument. Option strings
   are stored without their leading '/' or '-' character.

   fileargs and optargs must each have room for argc entries.
   Returns the number of option arguments. */
int df_app_classify_args(int argc, char *argv[], char **fileargs, char **optargs)
{
    int nfiles = 0, nopts = 0, i;
    bool opts_done = false;
    for (i = 1; i < argc; i++)    {
        char *arg = argv[i];
        char *rest;
        struct stat st;
        if (!opts_done && arg[0] == '-' && arg[1] == '-' &&
                arg[2] == '\0')    {
            opts_done = true;
            continue;
        }
        if (!opts_done && (arg[0] == '/' || arg[0] == '-') &&
                arg[1] != '\0')    {
            rest = arg + 1;
            if (strchr(rest, '/') == NULL && strchr(rest, '\\') == NULL &&
                    stat(arg, &st) != 0)    {
                optargs[nopts++] = rest;
                continue;
            }
        }
        fileargs[nfiles++] = arg;
    }
    return nopts;
}
