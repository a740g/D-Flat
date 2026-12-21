/* ------------- applicat.c ------------- */

#include "dflat.h"
#include <sys/stat.h>

WINDOW ApplicationWindow;

extern DBOX Display;

extern DBOX Windows;

extern DBOX Log;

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
/* The Window menu's selection list is rebuilt on every PrepWindowMenu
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
        MenuTitles = DFrealloc(MenuTitles,
                               (size_t)ncap * sizeof(char *));
        memset(MenuTitles + MenuTitleCap, 0,
               (size_t)(ncap - MenuTitleCap) * sizeof(char *));
        MenuTitleCap = ncap;
    }
    snprintf(prefix, sizeof prefix, "~%d. ", slot + 1);
    need = strlen(prefix) + (name ? strlen(name) : 0) + 1;
    if (MenuTitles[slot] == NULL)
        MenuTitles[slot] = DFmalloc(need);
    else if (strlen(MenuTitles[slot]) + 1 < need)
        MenuTitles[slot] = DFrealloc(MenuTitles[slot], need);
    strcpy(MenuTitles[slot], prefix);
    if (name)
        strcat(MenuTitles[slot], name);
    return MenuTitles[slot];
}

static char Cwd[MAXPATH];

/* The top-level application window is framed by the native OS window
   (platform provides the title bar, borders, min/max/close buttons and
   window menu). It is the only window with a NULL parent: every other
   window created with a NULL parent is reparented to ApplicationWindow
   by CreateWindow. */
static BOOL OsFramedWindow(WINDOW wnd)
{
    return GetParent(wnd) == NULL && GetClass(wnd) == APPLICATION;
}

/* Route an OS window-close request (titlebar X, Alt+F4, taskbar)
   through the normal D-Flat close path so save prompts etc. run.
   RequestApplicationClose defers the close until any modal dialog
   has unwound. */
static bool OsWindowClosing(void)
{
    return RequestApplicationClose() ? true : false;
}

/* Forward the grid resize to the application window synchronously.
   On Windows WM_SIZE is dispatched inside the modal move/size loop,
   so dispatch_message cannot post SCREEN_RESIZED until the drag ends;
   running the relayout here lets the client area track the drag.
   Reentrancy-guarded: a nested event pump during relayout must not
   retrigger it. */
static BOOL OsScreenResizing = FALSE;
static void OsScreenResized(uint16_t w, uint16_t h)
{
    (void)w; (void)h;
    if (initializing || OsScreenResizing || ApplicationWindow == NULL)
        return;
    OsScreenResizing = TRUE;
    SendMessage(ApplicationWindow, SCREEN_RESIZED,
                (PARAM)SCREENWIDTH, (PARAM)SCREENHEIGHT);
    OsScreenResizing = FALSE;
}

/* --------------- CREATE_WINDOW Message -------------- */
static int CreateWindowMsg(WINDOW wnd)
{
    int rtn;
    BOOL grid_restored = FALSE;
	ApplicationWindow = wnd;
	getcwd(Cwd, sizeof Cwd);
    if (OsFramedWindow(wnd))    {
        /* Strip the attributes that would make D-Flat draw its own
           frame/title/window-controls or handle move, size, minimize,
           maximize and close internally. With these cleared the
           geometry macros yield: menubar on client row 0, status bar
           on the last row, and the rest as client area. The window
           title string is kept for the Window menu and to sync the
           native OS title. */
        ClearAttribute(wnd, HASBORDER | HASTITLEBAR | CONTROLBOX |
            MINMAXBOX | MOVEABLE | SIZEABLE | SHADOW);
        df_screen_set_close_callback(OsWindowClosing);
        df_screen_set_resize_callback(OsScreenResized);
        df_screen_set_window_title(GetTitle(wnd));
    }
    if (cfg.Border)
        SetCheckBox(&Display, ID_BORDER);
    if (cfg.Title)
        SetCheckBox(&Display, ID_TITLE);
    if (cfg.Resizable)
        SetCheckBox(&Display, ID_RESIZABLE);
    if (cfg.StatusBar)
        SetCheckBox(&Display, ID_STATUSBAR);
    if (cfg.Texture)
        SetCheckBox(&Display, ID_TEXTURE);
    if (cfg.mono == 1)
        PushRadioButton(&Display, ID_MONO);
    else if (cfg.mono == 2)
        PushRadioButton(&Display, ID_REVERSE);
    else
        PushRadioButton(&Display, ID_COLOR);
    if (cfg.Zoom > 0)
        SetZoom(cfg.Zoom);
    int scr_w = SCREENWIDTH, scr_h = SCREENHEIGHT;
    if (cfg.CellsX > 0 && cfg.CellsY > 0)
        SetCellSize(cfg.CellsX, cfg.CellsY);
    grid_restored = (SCREENWIDTH != scr_w || SCREENHEIGHT != scr_h);
    {
        int z = GetZoom();
        PushRadioButton(&Display, z == 2 ? ID_ZOOM2 :
                                  (z >= 3 ? ID_ZOOM3 : ID_ZOOM1));
    }
    SelectColors(wnd);
    SelectBorder(wnd);
    SelectTitle(wnd);
    SelectStatusBar(wnd);
    SelectResizable(wnd);
    ApplyWindowChrome(wnd);
    rtn = BaseWndProc(APPLICATION, wnd, CREATE_WINDOW, 0, 0);
    if (wnd->extension != NULL)
        CreateMenu(wnd);
    CreateStatusBar(wnd);
    /* If SetCellSize changed the grid after the window geometry was
       computed, refill the window now that menu/status bar exist
       (same as a SCREEN_RESIZED). */
    if (grid_restored)
        SendMessage(wnd, SIZE, (PARAM)(SCREENWIDTH - 1),
                    (PARAM)(SCREENHEIGHT - 1));
    SendMessage(NULL, SHOW_MOUSE, 0, 0);
    return rtn;
}

/* --------- ADDSTATUS Message ---------- */
static void AddStatusMsg(WINDOW wnd, PARAM p1)
{
    if (wnd->StatusBar != NULL)    {
        if (p1 && *(char *)p1)
            SendMessage(wnd->StatusBar, SETTEXT, p1, 0);
        else 
            SendMessage(wnd->StatusBar, CLEARTEXT, 0, 0);
        SendMessage(wnd->StatusBar, PAINT, 0, 0);
    }
}

/* -------- SETFOCUS Message -------- */
static void SetFocusMsg(WINDOW wnd, BOOL p1)
{
    if (p1)
        SendMessage(inFocus, SETFOCUS, FALSE, 0);
    inFocus = p1 ? wnd : NULL;
	SendMessage(NULL, HIDE_CURSOR, 0, 0);
	if (isVisible(wnd))
	    SendMessage(wnd, BORDER, 0, 0);
	else 
	    SendMessage(wnd, SHOW_WINDOW, 0, 0);
}

/* ------- SIZE Message -------- */
static void SizeMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    BOOL WasVisible;
    if (OsFramedWindow(wnd))    {
        /* the top-level window always fills the text grid, which is
           the client area of the native OS window */
        if ((int) p1 > SCREENWIDTH-1)
            p1 = SCREENWIDTH-1;
        if ((int) p2 > SCREENHEIGHT-1)
            p2 = SCREENHEIGHT-1;
    }
    WasVisible = isVisible(wnd);
    if (WasVisible)
        SendMessage(wnd, HIDE_WINDOW, 0, 0);
    if (p1-GetLeft(wnd) < 30)
        p1 = GetLeft(wnd) + 30;
    BaseWndProc(APPLICATION, wnd, SIZE, p1, p2);
    CreateMenu(wnd);
    CreateStatusBar(wnd);
    if (WasVisible)
        SendMessage(wnd, SHOW_WINDOW, 0, 0);
}

/* ----------- KEYBOARD Message ------------ */
static int KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if (WindowMoving || WindowSizing || (int) p1 == F1)
        return BaseWndProc(APPLICATION, wnd, KEYBOARD, p1, p2);
    switch ((int) p1)    {
        case ALT_F4:
			if (OsFramedWindow(wnd) || TestAttribute(wnd, CONTROLBOX))
	            RequestApplicationClose();
            return TRUE;
        case ALT_F6:
            SetNextFocus();
            return TRUE;
        case ALT_HYPHEN:
			if (TestAttribute(wnd, CONTROLBOX))
	            BuildSystemMenu(wnd);
            return TRUE;
        default:
            break;
    }
    PostMessage(wnd->MenuBarWnd, KEYBOARD, p1, p2);
    return TRUE;
}

/* --------- SHIFT_CHANGED Message -------- */
static void ShiftChangedMsg(WINDOW wnd, PARAM p1)
{
	extern BOOL AltDown;
    if ((int)p1 & ALTKEY)
        AltDown = TRUE;
    else if (AltDown)    {
        AltDown = FALSE;
        if (wnd->MenuBarWnd != inFocus)
            SendMessage(NULL, HIDE_CURSOR, 0, 0);
        SendMessage(wnd->MenuBarWnd, KEYBOARD, F10, 0);
    }
}

/* -------- COMMAND Message ------- */
static void CommandMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    switch ((int)p1)    {
        case ID_HELP:
            DisplayHelp(wnd, DFlatApplication);
            break;
        case ID_HELPHELP:
            DisplayHelp(wnd, "HelpHelp");
            break;
        case ID_EXTHELP:
            DisplayHelp(wnd, "ExtHelp");
            break;
        case ID_KEYSHELP:
            DisplayHelp(wnd, "KeysHelp");
            break;
        case ID_HELPINDEX:
            DisplayHelp(wnd, "HelpIndex");
            break;
        case ID_LOG:
            MessageLog(wnd);
            break;
        case ID_EXIT:
        case ID_SYSCLOSE:
            RequestApplicationClose();
            break;
        case ID_DISPLAY:
            if (DialogBox(wnd, &Display, TRUE, DisplayPrep))    {
				if (inFocus == wnd->MenuBarWnd || inFocus == wnd->StatusBar)
					oldFocus = ApplicationWindow;
				else 
					oldFocus = inFocus;
                SendMessage(wnd, HIDE_WINDOW, 0, 0);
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
                    int z = GetZoom();
                    int shown = z == 2 ? 2 : (z >= 3 ? 3 : 1);
                    int zoom = RadioButtonSetting(&Display, ID_ZOOM2) ? 2 :
                               RadioButtonSetting(&Display, ID_ZOOM3) ? 3 : 1;
                    if (zoom != shown)
                        SetZoom(zoom);
                    cfg.Zoom = GetZoom();
                }
                CreateMenu(wnd);
                CreateStatusBar(wnd);
                SendMessage(wnd, SHOW_WINDOW, 0, 0);
			    SendMessage(oldFocus, SETFOCUS, TRUE, 0);
            }
            break;
        case ID_SAVEOPTIONS:
            cfg.CellsX = SCREENWIDTH;
            cfg.CellsY = SCREENHEIGHT;
            SaveConfig();
            break;
        case ID_WINDOW:
            ChooseWindow(wnd, CurrentMenuSelection-2);
            break;
        case ID_CLOSEALL:
            CloseAll(wnd, FALSE);
            break;
        case ID_MOREWINDOWS:
            MoreWindows(wnd);
            break;
        case ID_SYSRESTORE:
        case ID_SYSMOVE:
        case ID_SYSSIZE:
        case ID_SYSMINIMIZE:
        case ID_SYSMAXIMIZE:
            BaseWndProc(APPLICATION, wnd, COMMAND, p1, p2);
            break;
        default:
            if (inFocus != wnd->MenuBarWnd && inFocus != wnd)
                PostMessage(inFocus, COMMAND, p1, p2);
            break;
    }
}

/* --------- CLOSE_WINDOW Message -------- */
static int CloseWindowMsg(WINDOW wnd)
{
    int rtn;
    CloseAll(wnd, TRUE);
	WindowSel = 0;
    PostMessage(NULL, STOP, 0, 0);
    rtn = BaseWndProc(APPLICATION, wnd, CLOSE_WINDOW, 0, 0);
    UnLoadHelpFile();
	ApplicationWindow = NULL;
    chdir(Cwd);    /* restore the startup directory (file dialogs chdir) */
    return rtn;
}

/* --------- SCREEN_RESIZED support --------- */

/* ---- keep a single window inside the current screen bounds ---- */
static void ClampWindow(WINDOW wnd)
{
    int cl = GetLeft(wnd);
    int ct = GetTop(wnd);
    int cw = WindowWidth(wnd);
    int ch = WindowHeight(wnd);
    if (cw > SCREENWIDTH)
        cw = SCREENWIDTH;
    if (ch > SCREENHEIGHT)
        ch = SCREENHEIGHT;
    if (cw != WindowWidth(wnd) || ch != WindowHeight(wnd))
        SendMessage(wnd, SIZE, (PARAM)(cl + cw - 1), (PARAM)(ct + ch - 1));
    if (cl + WindowWidth(wnd) > SCREENWIDTH)
        SendMessage(wnd, MOVE,
            (PARAM)(SCREENWIDTH - WindowWidth(wnd) > 0 ?
                    SCREENWIDTH - WindowWidth(wnd) : 0),
            (PARAM)GetTop(wnd));
    if (ct + WindowHeight(wnd) > SCREENHEIGHT)
        SendMessage(wnd, MOVE, (PARAM)GetLeft(wnd),
            (PARAM)(SCREENHEIGHT - WindowHeight(wnd) > 0 ?
                    SCREENHEIGHT - WindowHeight(wnd) : 0));
    if (GetLeft(wnd) < 0)
        SendMessage(wnd, MOVE, 0, (PARAM)GetTop(wnd));
    if (GetTop(wnd) < 0)
        SendMessage(wnd, MOVE, (PARAM)GetLeft(wnd), 0);
}

/* ---- clamp a window and all of its descendants ---- */
static void ClampWindowTree(WINDOW wnd)
{
    WINDOW child = FirstWindow(wnd);
    while (child != NULL)    {
        ClampWindow(child);
        ClampWindowTree(child);
        child = NextWindow(child);
    }
}

/* --------- SCREEN_RESIZED Message -------- */
static void ScreenResizedMsg(WINDOW wnd)
{
    /* The application window is the root container: it always
       fills the client area. SizeMsg rebuilds the menu bar and
       status bar for the new dimensions. This must be unconditional --
       the previous "did it fill the old screen?" check could never
       succeed on the first resize (no previous screen size was ever
       recorded), leaving the window at its creation size. */
    SendMessage(wnd, SIZE, (PARAM)(SCREENWIDTH - 1),
                (PARAM)(SCREENHEIGHT - 1));
    ClampWindow(wnd);
    ClampWindowTree(wnd);
}

/* --- APPLICATION Window Class window processing module --- */
int ApplicationProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            return CreateWindowMsg(wnd);
        case HIDE_WINDOW:
            if (wnd == inFocus)
                inFocus = NULL;
            break;
        case ADDSTATUS:
            AddStatusMsg(wnd, p1);
            return TRUE;
        case SETFOCUS:
            if ((int)p1 == (inFocus != wnd))    {
                SetFocusMsg(wnd, (BOOL) p1);
                return TRUE;
            }
            break;
        case SIZE:
            SizeMsg(wnd, p1, p2);
            return TRUE;
        case MINIMIZE:
        case MAXIMIZE:
        case RESTORE:
            /* window minimize/maximize/restore is handled by the
               native OS window, not by D-Flat */
            return TRUE;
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
            return TRUE;
        case PAINT:
            if (isVisible(wnd))    {
                int cl = cfg.Texture ? APPLCHAR : ' ';
                ClearWindow(wnd, (RECT *)p1, cl);
            }
            return TRUE;
        case COMMAND:
            CommandMsg(wnd, p1, p2);
            return TRUE;
        case CLOSE_WINDOW:
            return CloseWindowMsg(wnd);
        case SCREEN_RESIZED:
            ScreenResizedMsg(wnd);
            return TRUE;
        default:
            break;
    }
    return BaseWndProc(APPLICATION, wnd, msg, p1, p2);
}

/* -------- Create the menu bar -------- */
static void CreateMenu(WINDOW wnd)
{
    AddAttribute(wnd, HASMENUBAR);
    if (wnd->MenuBarWnd != NULL)
        SendMessage(wnd->MenuBarWnd, CLOSE_WINDOW, 0, 0);
    /* The application title is shown in the native OS caption
       (df_screen_set_window_title); it is not repeated on the menu bar. */
    wnd->MenuBarWnd = CreateWindow(MENUBAR,
                        NULL,
                        GetClientLeft(wnd),
                        GetClientTop(wnd)-1,
                        1,
                        ClientWidth(wnd),
                        NULL,
                        wnd,
                        NULL,
                        0);
    SendMessage(wnd->MenuBarWnd,BUILDMENU,
        (PARAM)wnd->extension,0);
    AddAttribute(wnd->MenuBarWnd, VISIBLE);
}

/* ----------- Create the status bar ------------- */
static void CreateStatusBar(WINDOW wnd)
{
    if (wnd->StatusBar != NULL)    {
        SendMessage(wnd->StatusBar, CLOSE_WINDOW, 0, 0);
        wnd->StatusBar = NULL;
    }
    if (TestAttribute(wnd, HASSTATUSBAR))    {
        wnd->StatusBar = CreateWindow(STATUSBAR,
                            NULL,
                            GetClientLeft(wnd),
                            GetBottom(wnd),
                            1,
                            ClientWidth(wnd),
                            NULL,
                            wnd,
                            NULL,
                            0);
        AddAttribute(wnd->StatusBar, VISIBLE);
    }
}

/* -------- return the name of a document window ------- */
static char *WindowName(WINDOW wnd)
{
    if (GetTitle(wnd) == NULL)    {
        if (GetClass(wnd) == DIALOG)
            return ((DBOX *)(wnd->extension))->HelpName;
        else 
            return "Untitled";
    }
    else
        return GetTitle(wnd);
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
void PrepWindowMenu(void *w, struct Menu *mnu)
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
    maxshow = SCREENHEIGHT - 6;
    if (maxshow < 1)
        maxshow = 1;
    if (GetClass(wnd) != APPLICATION && ApplicationWindow != NULL) {
        oldFocus = wnd;
        cwnd = FirstWindow(ApplicationWindow);
        while (cwnd != NULL)    {
            if (isVisible(cwnd) && GetClass(cwnd) != MENUBAR &&
                    GetClass(cwnd) != STATUSBAR)
                MenuNo++;
            cwnd = NextWindow(cwnd);
        }
    }
    /* layout: [0] Close all, [1] separator, docs..., [More], sentinel */
    need = 3 + min(MenuNo, maxshow) + (MenuNo > maxshow ? 1 : 0) + 1;
    if (need > WindowMenuCap)    {
        int ncap = WindowMenuCap ? WindowMenuCap : 16;
        while (ncap < need)
            ncap *= 2;
        WindowMenuSels = DFrealloc(WindowMenuSels,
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
        cwnd = FirstWindow(ApplicationWindow);
        while (cwnd != NULL)    {
            if (isVisible(cwnd) && GetClass(cwnd) != MENUBAR &&
                    GetClass(cwnd) != STATUSBAR)    {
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
            cwnd = NextWindow(cwnd);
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
   GetZoom() (zoom can change at runtime via SetZoom) */
static int DisplayPrep(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    switch (msg)    {
        case INITIATE_DIALOG:
            {
                int z = GetZoom();
                PushRadioButton(&Display, z == 2 ? ID_ZOOM2 :
                                          (z >= 3 ? ID_ZOOM3 : ID_ZOOM1));
            }
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

/* window processing module for the More Windows dialog box */
static int WindowPrep(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    switch (msg)    {
        case INITIATE_DIALOG:    {
            WINDOW wnd1;
            WINDOW cwnd = ControlWindow(&Windows,ID_WINDOWLIST);
            int sel = 0;
            if (cwnd == NULL)
                return FALSE;
			wnd1 = FirstWindow(ApplicationWindow);
			while (wnd1 != NULL)	{
                if (isVisible(wnd1) && wnd1 != wnd &&
						GetClass(wnd1) != MENUBAR &&
                        	GetClass(wnd1) != STATUSBAR)    {
                    if (wnd1 == oldFocus)
                        WindowSel = sel;
                    SendMessage(cwnd, ADDTEXT,
                        (PARAM) WindowName(wnd1), 0);
                    sel++;
                }
				wnd1 = NextWindow(wnd1);
            }
            SendMessage(cwnd, LB_SETSELECTION, WindowSel, 0);
            AddAttribute(cwnd, VSCROLLBAR);
            PostMessage(cwnd, SHOW_WINDOW, 0, 0);
            break;
        }
        case COMMAND:
            switch ((int) p1)    {
                case ID_OK:
                    if ((int)p2 == 0)
                        WindowSel = SendMessage(
                                    ControlWindow(&Windows,
                                    ID_WINDOWLIST),
                                    LB_CURRENTSELECTION, 0, 0);
                    break;
                case ID_WINDOWLIST:
                    if ((int) p2 == LB_CHOOSE)
                        SendMessage(wnd, COMMAND, ID_OK, 0);
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

/* ---- the More Windows command on the Window menu ---- */
static void MoreWindows(WINDOW wnd)
{
    if (DialogBox(wnd, &Windows, TRUE, WindowPrep))
        ChooseWindow(wnd, WindowSel);
}

/* ----- user chose a window from the Window menu
        or the More Window dialog box ----- */
static void ChooseWindow(WINDOW wnd, int WindowNo)
{
    WINDOW cwnd = FirstWindow(wnd);
	while (cwnd != NULL)	{
        if (isVisible(cwnd) &&
				GetClass(cwnd) != MENUBAR &&
                	GetClass(cwnd) != STATUSBAR) {
            if (WindowNo-- == 0)
                break;
        }
		cwnd = NextWindow(cwnd);
    }
    if (cwnd != NULL)    {
        SendMessage(cwnd, SETFOCUS, TRUE, 0);
        if (cwnd->condition == ISMINIMIZED)
            SendMessage(cwnd, RESTORE, 0, 0);
    }
}

/* ----- Close all document windows ----- */
static void CloseAll(WINDOW wnd, int closing)
{
    WINDOW wnd1, wnd2;
    SendMessage(wnd, SETFOCUS, TRUE, 0);
	wnd1 = LastWindow(wnd);
	while (wnd1 != NULL)	{
		wnd2 = PrevWindow(wnd1);
        if (isVisible(wnd1) &&
				GetClass(wnd1) != MENUBAR &&
					GetClass(wnd1) != STATUSBAR)    {
	        ClearVisible(wnd1);
    	    SendMessage(wnd1, CLOSE_WINDOW, 0, 0);
		}
		wnd1 = wnd2;
    }
    if (!closing)
        SendMessage(wnd, PAINT, 0, 0);
}


static void DoWindowColors(WINDOW wnd)
{
    WINDOW cwnd;
    InitWindowColors(wnd);
	cwnd = FirstWindow(wnd);
	while (cwnd != NULL)	{
        DoWindowColors(cwnd);
        if (GetClass(cwnd) == TEXT && GetText(cwnd) != NULL)
            SendMessage(cwnd, CLEARTEXT, 0, 0);
		cwnd = NextWindow(cwnd);
    }
}

/* ----- set up colors for the application window ------ */
static void SelectColors(WINDOW wnd)
{
    if (RadioButtonSetting(&Display, ID_MONO))
        cfg.mono = 1;
    else if (RadioButtonSetting(&Display, ID_REVERSE))
        cfg.mono = 2;
    else
        cfg.mono = 0;

    if (cfg.mono == 1)
        memcpy(cfg.clr, bw, sizeof bw);
    else if (cfg.mono == 2)
        memcpy(cfg.clr, reverse, sizeof reverse);
    else
        memcpy(cfg.clr, color, sizeof color);
    DoWindowColors(wnd);
}


/* ----- select the screen texture ----- */
static void SelectTexture(void)
{
    cfg.Texture = CheckBoxSetting(&Display, ID_TEXTURE);
}

/* -- select whether the application screen has a border -- */
static void SelectBorder(WINDOW wnd)
{
    cfg.Border = CheckBoxSetting(&Display, ID_BORDER);
    if (OsFramedWindow(wnd))
        return;    /* the OS window provides the frame */
    if (cfg.Border)
        AddAttribute(wnd, HASBORDER);
    else
        ClearAttribute(wnd, HASBORDER);
}

/* select whether the application screen has a status bar */
static void SelectStatusBar(WINDOW wnd)
{
    cfg.StatusBar = CheckBoxSetting(&Display, ID_STATUSBAR);
    if (cfg.StatusBar)
        AddAttribute(wnd, HASSTATUSBAR);
    else
        ClearAttribute(wnd, HASSTATUSBAR);
}

/* select whether the application screen has a title bar */
static void SelectTitle(WINDOW wnd)
{
    cfg.Title = CheckBoxSetting(&Display, ID_TITLE);
    if (OsFramedWindow(wnd))
        return;    /* the OS window provides the title bar */
    if (cfg.Title)
        AddAttribute(wnd, HASTITLEBAR);
    else
        ClearAttribute(wnd, HASTITLEBAR);
}

/* select whether the OS window can be interactively resized */
static void SelectResizable(WINDOW wnd)
{
    cfg.Resizable = CheckBoxSetting(&Display, ID_RESIZABLE);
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
    if (cfg.Title)
        decor |= DF_DECOR_TITLE | DF_DECOR_MINIMIZE |
                 DF_DECOR_MAXIMIZE | DF_DECOR_CLOSE;
    if (cfg.Border)
        decor |= DF_DECOR_FRAME;
    df_screen_set_window_chrome(decor);
    df_screen_set_window_resizable(cfg.Resizable);
}


/* -------- ClassifyArgs --------
   Split argv[1..] into option arguments and file arguments.

   An argument is an option when it starts with '/' or '-', has a
   nonempty remainder containing no path separator, and does not name
   an existing file (so POSIX absolute paths like /tmp/x and existing
   dash-named files stay file arguments). A bare "--" ends option
   processing; everything after it is a file argument. Option strings
   are stored without their leading '/' or '-' character.

   fileargs and optargs must each have room for argc entries.
   Returns the number of option arguments. */
int ClassifyArgs(int argc, char *argv[], char **fileargs, char **optargs)
{
    int nfiles = 0, nopts = 0, i;
    BOOL opts_done = FALSE;
    for (i = 1; i < argc; i++)    {
        char *arg = argv[i];
        char *rest;
        struct stat st;
        if (!opts_done && arg[0] == '-' && arg[1] == '-' &&
                arg[2] == '\0')    {
            opts_done = TRUE;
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
