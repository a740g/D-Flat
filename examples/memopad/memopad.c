/* --------------- memopad.c ----------- */

#include "dflat.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>

static char Untitled[] = "Untitled";
static int wndpos;

/* File-dialog "Files of type" list; the first entry also becomes
   the initial filter. ";" separates alternatives matched by
   specmatch. */
static const char *FileFilters[] = {
    "*.txt;*.md;*.log", "*.*", NULL
};

/* Application-specific command IDs live above DF_FIRST_APP_COMMAND
   (see commands.h); library IDs must not be reused. */
enum { ID_BARCHART = DF_FIRST_APP_COMMAND };

static char UsageText[] =
    "D-Flat MemoPad " VERSION ".\n\n"
    "Syntax: memopad [/B] [/I] [/R] [/?] [file(s)]\n"
    "  /B     Force monochrome mode\n"
    "  /I     Use inverse color scheme\n"
    "  /R     Open all files read-only\n"
    "  /?     Display this help message\n"
    "  [file] Specify file(s) to load.\n"
    "         Wildcards can be used here.\n";

/* --------------------- the main menu --------------------- */
/* TabsTitle must be writable: FixTabMenu updates the "(n)"
   tab-stop count in place at runtime; a string literal would
   live in read-only memory. */
static char TabsTitle[] = "~Tabs ( )";

DEFMENU(MainMenu)
    /* --------------- the File popdown menu ----------------*/
    POPDOWN( "~File",  PrepFileMenu, "Read/write files" )
        SELECTION( "~New",        ID_NEW,     CTRL_N, 0 )
        SELECTION( "~Open...",    ID_OPEN,    CTRL_O, 0 )
        SEPARATOR
        SELECTION( "~Save",       ID_SAVE,    CTRL_S, INACTIVE)
        SELECTION( "Save ~as...", ID_SAVEAS,       0, INACTIVE)
        SELECTION( "D~elete",     ID_DELETEFILE,   0, INACTIVE)
        SEPARATOR
        SELECTION( "E~xit",       ID_EXIT,     ALT_X, 0 )
    ENDPOPDOWN

    /* --------------- the Edit popdown menu ----------------*/
    POPDOWN( "~Edit", PrepEditMenu, "Clipboard, delete text, paragraph" )
        SELECTION( "~Undo",      ID_UNDO,  CTRL_Z,    INACTIVE)
        SEPARATOR
        SELECTION( "Cu~t",       ID_CUT,   CTRL_X, INACTIVE)
        SELECTION( "~Copy",      ID_COPY,  CTRL_C, INACTIVE)
        SELECTION( "~Paste",     ID_PASTE, CTRL_V, INACTIVE)
        SEPARATOR
        SELECTION( "Cl~ear",     ID_CLEAR, 0,         INACTIVE)
        SELECTION( "~Delete",    ID_DELETETEXT, DEL,  INACTIVE)
        SEPARATOR
        SELECTION( "Pa~ragraph", ID_PARAGRAPH,  CTRL_R,INACTIVE)
        SELECTION( "Upc~ase Block", ID_UPCASE, 0, INACTIVE)
        SELECTION( "Do~wncase Block", ID_DOWNCASE, 0, INACTIVE)
        SELECTION( "Stats of ~Block", ID_WORDCOUNT, 0, 0)
    ENDPOPDOWN

    /* --------------- the Search popdown menu ----------------*/
    POPDOWN( "~Search", PrepSearchMenu, "Search and replace" )
        SELECTION( "~Search...", ID_SEARCH,      CTRL_F,    INACTIVE)
        SELECTION( "~Replace...",ID_REPLACE,     0,    INACTIVE)
        SELECTION( "~Next",      ID_SEARCHNEXT,  F3,   INACTIVE)
    ENDPOPDOWN

	/* ------------ the Utilities popdown menu --------------- */
	POPDOWN( "~Utilities", NULL, "Utility programs" )
		SELECTION( "~df_calendar_open",   ID_CALENDAR,     0,   0)
		SELECTION( "~Bar chart",  ID_BARCHART,     0,   0)
		SELECTION( "~ASCII table",ID_ASCIITAB,     0,   0)
	ENDPOPDOWN

    /* ------------- the Options popdown menu ---------------*/
    POPDOWN( "~Options", NULL, "Editor and display options" )
        SELECTION( "~Display...",   ID_DISPLAY,     0,      0 )
        SEPARATOR
        SELECTION( "~Log messages", ID_LOG,     ALT_L,      0 )
        SEPARATOR
        SELECTION( "~Insert",       ID_INSERT,     INS, TOGGLE)
        SELECTION( "~Word wrap",    ID_WRAP,        0,  TOGGLE)
        SELECTION( TabsTitle,       ID_TABS,        0,  CASCADED)
        SEPARATOR
        SELECTION( "~Save options", ID_SAVEOPTIONS, 0,      0 )
    ENDPOPDOWN

    /* --------------- the Window popdown menu --------------*/
    POPDOWN( "~Window", df_app_prep_window_menu, "Select/close document windows" )
        SELECTION(  NULL,  ID_CLOSEALL, 0, 0)
        SEPARATOR
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
        SELECTION(  "~More Windows...", ID_MOREWINDOWS, 0, 0)
        SELECTION(  NULL,  ID_WINDOW, 0, 0 )
    ENDPOPDOWN

    /* --------------- the Help popdown menu ----------------*/
    POPDOWN( "~Help", NULL, "Get help" )
        SELECTION(  "~Help for help...",  ID_HELPHELP,  0, 0 )
        SELECTION(  "~Extended help...",  ID_EXTHELP,   0, 0 )
        SELECTION(  "~Keys help...",      ID_KEYSHELP,  0, 0 )
        SELECTION(  "Help ~index...",     ID_HELPINDEX, 0, 0 )
        SEPARATOR
        SELECTION(  "~About...",          ID_ABOUT,     0, 0 )
    ENDPOPDOWN

	/* ----- cascaded pulldown from Tabs... above ----- */
	CASCADED_POPDOWN( ID_TABS, NULL )
		SELECTION( "~2 tab stops", ID_TAB2, 0, 0)
		SELECTION( "~4 tab stops", ID_TAB4, 0, 0)
		SELECTION( "~6 tab stops", ID_TAB6, 0, 0)
		SELECTION( "~8 tab stops", ID_TAB8, 0, 0)
    ENDPOPDOWN

ENDMENU

static int MemoPadProc(WINDOW, MESSAGE, PARAM, PARAM);
static void NewFile(WINDOW);
static void SelectFile(WINDOW);
static void PadWindow(WINDOW, char *);
static void OpenPadWindow(WINDOW, char *);
static void OnDropFile(const char *);
static WINDOW DropTargetWnd;
static void LoadFile(WINDOW);
static void SaveFile(WINDOW, int);
static void DeleteFile(WINDOW);
static char *NameComponent(char *);
static void FixTabMenu(void);
static int MemoPadEditorProc(WINDOW, MESSAGE, PARAM, PARAM);
void df_calendar_open(WINDOW);
void BarChart(WINDOW);
void df_ascii_table(WINDOW);

int main(int argc, char *argv[])
{
    WINDOW wnd;
    char *fileargs[argc > 0 ? argc : 1];
    char *optargs[argc > 0 ? argc : 1];
    int nopts, nfiles, i;

    /* Initialize VGA emulation first */
    if (!df_screen_init("D-Flat MemoPad"))
		return 1;

    if (!df_msg_init())
		return 1;

    df_app_state()->args = argv;
	strcpy(df_app_state()->name, "memopad");
	df_config_load();

    /* split /options from file arguments and apply them */
    nopts = df_app_classify_args(argc, argv, fileargs, optargs);
    nfiles = argc - 1 - nopts;
    for (i = 0; i < nopts; i++)    {
        char optmsg[512];
        switch (toupper((unsigned char)optargs[i][0]))    {
            case 'R':
                df_config()->ReadOnly = true;
                df_editbox_state()->global_readonly = true;
                break;
            case 'B':
                df_config()->mono = 1;
                memcpy(df_config()->clr, df_mono_table(), sizeof df_config()->clr);
                break;
            case 'I':
                df_config()->mono = 2;
                memcpy(df_config()->clr, df_reverse_table(), sizeof df_config()->clr);
                break;
            case '?':
                df_msg_set_initializing(false);
                df_msgbox_show("MemoPad", UsageText);
                df_screen_shutdown();
                return 0;
            default:
                sprintf(optmsg, "Invalid option - /%s\n\n%s",
                        optargs[i], UsageText);
                df_msg_set_initializing(false);
                df_msgbox_show("MemoPad", optmsg);
                df_screen_shutdown();
                return 1;
        }
    }

    /* Prevent event processing during window creation */
    df_msg_set_initializing(true);

    /* Create window with proper attributes and menu */
    wnd = df_window_create(APPLICATION,
                        "D-Flat MemoPad " VERSION,
                        0, 0, -1, -1,
                        &MainMenu,
                        NULL,
                        MemoPadProc,
                        HASSTATUSBAR |
						VISIBLE
                        );

    /* Re-enable event processing after window creation */
    df_msg_set_initializing(false);

    if (wnd != NULL) {
        /* Initialize window state before event loop */
        df_msg_send(wnd, PAINT, 0, 0);
        df_msg_send(wnd, SHOW_WINDOW, 0, 0);
        df_msg_send(wnd, SETFOCUS, true, 0);

        DropTargetWnd = wnd;
        df_screen_set_drop_callback(OnDropFile);

        FixTabMenu();
        
        df_help_load("memopad");
        
        for (i = 0; i < nfiles; i++)
            PadWindow(wnd, fileargs[i]);
        
        while (df_msg_dispatch() && !df_screen_should_close())
            ;

        df_screen_shutdown();
    } else {
        printf("Window creation failed\n");
    }
    
    return 0;
}
/* ------ open text files and put them into editboxes ----- */
static void PadWindow(WINDOW wnd, char *FileName)
{
    DIR *dirp;
    struct dirent *dp;
    struct stat statbuf;
    char path[MAXPATH+1];
    char *cp;

    df_path_create(path, FileName, false, false);
    cp = path+strlen(path);
    df_path_create(path, FileName, true, false);

    /* a plain file argument opens that file directly */
    if (stat(FileName, &statbuf) == 0 && S_ISREG(statbuf.st_mode)) {
        OpenPadWindow(wnd, FileName);
        return;
    }

    dirp = opendir(path);
    if (dirp == NULL)
        return;

    while ((dp = readdir(dirp)) != NULL) {
        char full_path[MAXPATH + 257];
        if (strlen(path) + strlen(dp->d_name) + 2 <= sizeof(full_path))
            snprintf(full_path, sizeof(full_path), "%s/%s", path, dp->d_name);
        else
            continue;

        if (stat(full_path, &statbuf) != 0)
            continue;

        /* Only process regular files */
        if (!S_ISREG(statbuf.st_mode))
            continue;

        strcpy(cp, dp->d_name);
        OpenPadWindow(wnd, path);
    }

    closedir(dirp);
}
/* ------- window processing module for the
                    memopad application window ----- */
static int MemoPadProc(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
	int rtn;
    switch (msg)    {
		case CREATE_WINDOW:
		    rtn = df_window_default_wndproc(wnd, msg, p1, p2);
			if (df_config()->InsertMode)
				df_menu_set_toggle(&MainMenu, ID_INSERT);
			if (df_config()->WordWrap)
				df_menu_set_toggle(&MainMenu, ID_WRAP);
			/* Skip FixTabMenu during initial window creation */
			if (!df_msg_state()->initializing)
				FixTabMenu();
			return rtn;
        case COMMAND:
            switch ((int)p1)    {
                case ID_NEW:
                    NewFile(wnd);
                    return true;
                case ID_OPEN:
                    SelectFile(wnd);
                    return true;
                case ID_SAVE:
                    SaveFile(df_window_state()->focus, false);
                    return true;
                case ID_SAVEAS:
                    SaveFile(df_window_state()->focus, true);
                    return true;
                case ID_DELETEFILE:
                    DeleteFile(df_window_state()->focus);
                    return true;
				case ID_EXIT:	
					if (!df_msgbox_yes_no("Exit Memopad?"))
						return false;
					break;
				case ID_WRAP:
			        df_config()->WordWrap = df_menu_get_toggle(&MainMenu, ID_WRAP);
    	            return true;
				case ID_INSERT:
			        df_config()->InsertMode = df_menu_get_toggle(&MainMenu, ID_INSERT);
    	            return true;
				case ID_TAB2:
					df_config()->Tabs = 2;
					FixTabMenu();
                    return true;
				case ID_TAB4:
					df_config()->Tabs = 4;
					FixTabMenu();
                    return true;
				case ID_TAB6:
					df_config()->Tabs = 6;					
					FixTabMenu();
                    return true;
				case ID_TAB8:
					df_config()->Tabs = 8;
					FixTabMenu();
                    return true;
				case ID_CALENDAR:
					df_calendar_open(wnd);
					return true;
				case ID_BARCHART:
					BarChart(wnd);
					return true;
				case ID_ASCIITAB:
					df_ascii_table(wnd);
					return true;
                case ID_ABOUT:
                    df_msgbox_show(
                         "About D-Flat and the MemoPad",
                        "   \xDA\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xBF\n"
                        "   \xB3    \xDC\xDC\xDC   \xDC\xDC\xDC     \xDC    \xB3\n"
                        "   \xB3    \xDB  \xDB  \xDB  \xDB    \xDB    \xB3\n"
                        "   \xB3    \xDB  \xDB  \xDB  \xDB    \xDB    \xB3\n"
                        "   \xB3    \xDB  \xDB  \xDB  \xDB \xDB  \xDB    \xB3\n"
                        "   \xB3    \xDF\xDF\xDF   \xDF\xDF\xDF   \xDF\xDF     \xB3\n"
                        "   \xC0\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xD9\n"
                        "D-Flat implements the SAA/CUA\n"
                        "interface in a public domain\n"
                        "C language library originally\n"
                        "published in Dr. Dobb's Journal\n"
                        "    ------------------------ \n"
                        "MemoPad is a multiple document\n"
                        "editor that demonstrates D-Flat");
                    return true;
                default:
                    break;
            }
            break;
        case SCREEN_RESIZED:    {
            /* let the application window resize first (menu/status
               bars are rebuilt by the library), then scale the
               document windows to the new client area */
            RECT oldcr = df_rect_client(wnd);
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            RECT newcr = df_rect_client(wnd);
            int ocw = df_rect_width(oldcr), och = df_rect_height(oldcr);
            int ncw = df_rect_width(newcr), nch = df_rect_height(newcr);
            if (ocw > 0 && och > 0 && (ocw != ncw || och != nch))    {
                WINDOW c = df_window_first_child(wnd);
                while (c != NULL)    {
                    if (df_window_class(c) == EDITBOX)    {
                        int nl = df_rect_left(newcr) +
                            (df_window_left(c) - df_rect_left(oldcr)) * ncw / ocw;
                        int nt = df_rect_top(newcr) +
                            (df_window_top(c) - df_rect_top(oldcr)) * nch / och;
                        int nw = df_window_width(c) * ncw / ocw;
                        int nh = df_window_height(c) * nch / och;
                        if (nw < 10) nw = 10;
                        if (nh < 5)  nh = 5;
                        if (nl < df_rect_left(newcr)) nl = df_rect_left(newcr);
                        if (nt < df_rect_top(newcr)) nt = df_rect_top(newcr);
                        if (nl + nw > df_rect_right(newcr) + 1)
                            nw = df_rect_right(newcr) + 1 - nl;
                        if (nt + nh > df_rect_bottom(newcr) + 1)
                            nh = df_rect_bottom(newcr) + 1 - nt;
                        if (nw >= 10 && nh >= 5)    {
                            df_msg_send(c, MOVE, (PARAM)nl, (PARAM)nt);
                            df_msg_send(c, SIZE,
                                (PARAM)(nl + nw - 1), (PARAM)(nt + nh - 1));
                        }
                    }
                    c = df_window_next_sibling(c);
                }
            }
            return rtn;
        }
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}
/* --- The New command. Open an empty editor window --- */
static void NewFile(WINDOW wnd)
{
    OpenPadWindow(wnd, Untitled);
}
/* --- The Open... command. Select a file  --- */
static void SelectFile(WINDOW wnd)
{
    char FileName[MAXPATH];
    FILEDLGOPTS o;
    memset(&o, 0, sizeof o);
    o.FileSpec = "*.txt;*.md;*.log";
    o.Filters = FileFilters;
    o.Result = FileName;
    o.ResultLen = sizeof FileName;
    if (df_file_dialog(&o))    {
        /* --- see if the document is already in a window --- */
        WINDOW wnd1 = df_window_first_child(wnd);
        while (wnd1 != NULL)    {
            /* only document windows can match; the menu/status bars
               and untitled documents have a NULL extension */
            if (df_window_class(wnd1) == EDITBOX && wnd1->extension != NULL &&
                strcasecmp(FileName, wnd1->extension) == 0)    {
                df_msg_send(wnd1, SETFOCUS, true, 0);
                df_msg_send(wnd1, RESTORE, 0, 0);
                return;
            }
            wnd1 = df_window_next_sibling(wnd1);
        }
        OpenPadWindow(wnd, FileName);
    }
}

/* --- open a document window and load a file --- */
/* canonicalize a possibly-relative path to a normalized absolute
   path, so document extensions match the full paths stored by
   OpenPadWindow */
static void CanonicalFilePath(const char *FileName, char *out, size_t outlen)
{
    if (!df_path_is_absolute(FileName)) {
        char cwd[MAXPATH+1];
        getcwd(cwd, sizeof cwd);
        df_path_normalize(cwd);
        df_path_join(out, outlen, cwd, FileName);
    }
    else
        snprintf(out, outlen, "%s", FileName);
    df_path_normalize(out);
}

/* focus the document window if the file is already open */
static int DocumentIsOpen(WINDOW wnd, const char *FileName)
{
    WINDOW wnd1 = df_window_first_child(wnd);
    while (wnd1 != NULL)    {
        /* only document windows can match; the menu/status bars
           and untitled documents have a NULL extension */
        if (df_window_class(wnd1) == EDITBOX && wnd1->extension != NULL &&
            strcasecmp(FileName, wnd1->extension) == 0)    {
            df_msg_send(wnd1, SETFOCUS, true, 0);
            df_msg_send(wnd1, RESTORE, 0, 0);
            return 1;
        }
        wnd1 = df_window_next_sibling(wnd1);
    }
    return 0;
}

static void OnDropFile(const char *path)
{
    char rp[MAXPATH+1];
    CanonicalFilePath(path, rp, sizeof rp);
    if (!DocumentIsOpen(DropTargetWnd, rp))
        OpenPadWindow(DropTargetWnd, rp);
}

static void OpenPadWindow(WINDOW wnd, char *FileName)
{
    static WINDOW wnd1 = NULL;
	WINDOW wwnd;
    char *Fname = FileName;
    char *ermsg;
    char rp[MAXPATH+1];
    if (strcmp(FileName, Untitled))    {
        /* canonicalize to an absolute path so extension matches
           the full paths returned by the file dialogs */
        if (!df_path_is_absolute(FileName)) {
            char cwd[MAXPATH+1];
            getcwd(cwd, sizeof cwd);
            df_path_normalize(cwd);
            df_path_join(rp, sizeof rp, cwd, FileName);
        }
        else
            snprintf(rp, sizeof rp, "%s", FileName);
        df_path_normalize(rp);
        FileName = rp;
        FILE* fff;
        if ((fff = fopen(FileName, "rb")) == NULL || (fclose(fff), 0)) {
            ermsg = df_malloc(strlen(FileName)+20);
            strcpy(ermsg, "No such file as\n");
            strcat(ermsg, FileName);
            df_msgbox_error(ermsg);
            free(ermsg);
            return;
        }
        Fname = NameComponent(FileName);
    }
	wwnd = df_watch_icon();
    wndpos += 2;
    if (wndpos == 20)
        wndpos = 2;
    wnd1 = df_window_create(EDITBOX,
                Fname,
                (wndpos-1)*2, wndpos, 10, 40,
                NULL, wnd, MemoPadEditorProc,
                SHADOW     |
                MINMAXBOX  |
                CONTROLBOX |
                VSCROLLBAR |
                HSCROLLBAR |
                MOVEABLE   |
                HASBORDER  |
                SIZEABLE   |
                MULTILINE
    );
    if (df_config()->ReadOnly)
        df_window_add_attrib(wnd1, READONLY);
    if (strcmp(FileName, Untitled))    {
        wnd1->extension = df_malloc(strlen(FileName)+1);
        strcpy(wnd1->extension, FileName);
        LoadFile(wnd1);
    }
	df_msg_send(wwnd, CLOSE_WINDOW, 0, 0);
    df_msg_send(wnd1, SETFOCUS, true, 0);
}
/* --- Load the notepad file into the editor text buffer --- */
static void LoadFile(WINDOW wnd)
{
    char *Buf = NULL;
	int recptr = 0;
    FILE *fp;

    if ((fp = fopen(wnd->extension, "rt")) != NULL)    {
		while (!feof(fp))	{
			df_msg_handshake();
			Buf = df_realloc(Buf, recptr+150);
			memset(Buf+recptr, 0, 150);
        	fgets(Buf+recptr, 150, fp);
			recptr += strlen(Buf+recptr);
		}
        fclose(fp);
		if (Buf != NULL)	{
	        df_msg_send(wnd, SETTEXT, (PARAM) Buf, 0);
		    free(Buf);
		}
    }
}


/* ---------- save a file to disk ------------ */
static void SaveFile(WINDOW wnd, int Saveas)
{
    FILE *fp;
    if (wnd->extension == NULL || Saveas)    {
        char FileName[MAXPATH];
        FILEDLGOPTS o;
        memset(&o, 0, sizeof o);
        o.FileSpec = "*.txt;*.md;*.log";
        o.Filters = FileFilters;
        o.SaveMode = true;
        o.Result = FileName;
        o.ResultLen = sizeof FileName;
        if (df_file_dialog(&o))    {
            if (wnd->extension != NULL)
                free(wnd->extension);
            wnd->extension = df_malloc(strlen(FileName)+1);
            strcpy(wnd->extension, FileName);
            df_window_add_title(wnd, NameComponent(FileName));
            df_msg_send(wnd, BORDER, 0, 0);
        }
        else
            return;
    }
    if (wnd->extension != NULL)    {
        WINDOW mwnd = df_msgbox_momentary("Saving the file");
        if ((fp = fopen(wnd->extension, "wt")) != NULL)    {
            fwrite(df_window_text(wnd), strlen(df_window_text(wnd)), 1, fp);
            fclose(fp);
            wnd->TextChanged = false;
        }
        df_msg_send(mwnd, CLOSE_WINDOW, 0, 0);
    }
}
/* -------- delete a file ------------ */
static void DeleteFile(WINDOW wnd)
{
    if (wnd->extension != NULL)    {
        if (strcmp(wnd->extension, Untitled))    {
            char *fn = NameComponent(wnd->extension);
            if (fn != NULL)    {
                char *msg = df_malloc(strlen(fn) + 9);
                sprintf(msg, "Delete %s?", fn);
                if (df_msgbox_yes_no(msg))    {
                    remove(wnd->extension);
                    df_msg_send(wnd, CLOSE_WINDOW, 0, 0);
                }
                free(msg);
            }
        }
    }
}
/* ------ display the row and column in the statusbar ------ */
static void ShowPosition(WINDOW wnd)
{
    char status[30];
    sprintf(status, "Line:%4d  Column: %2d",
        wnd->CurrLine, wnd->CurrCol);
    df_msg_send(df_window_parent(wnd), ADDSTATUS, (PARAM) status, 0);
}
/* ----- window processing module for the editboxes ----- */
static int MemoPadEditorProc(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    int rtn;
    switch (msg)    {
        case SETFOCUS:
			if ((int)p1)	{
				wnd->InsertMode = df_menu_get_toggle(&MainMenu, ID_INSERT);
				wnd->WordWrapMode = df_menu_get_toggle(&MainMenu, ID_WRAP);
			}
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            if ((int)p1 == false)
                df_msg_send(df_window_parent(wnd), ADDSTATUS, 0, 0);
            else 
                ShowPosition(wnd);
            return rtn;
        case KEYBOARD_CURSOR:
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            ShowPosition(wnd);
            return rtn;
        case COMMAND:
			switch ((int) p1)	{
				case ID_HELP:
	                df_help_display(wnd, "MEMOPADDOC");
    	            return true;
				case ID_WRAP:
					df_msg_send(df_window_parent(wnd), COMMAND, ID_WRAP, 0);
					wnd->WordWrapMode = df_config()->WordWrap;
    	            return true;
				case ID_INSERT:
					df_msg_send(df_window_parent(wnd), COMMAND, ID_INSERT, 0);
					wnd->InsertMode = df_config()->InsertMode;
					df_msg_send(NULL, SHOW_CURSOR, wnd->InsertMode, 0);
    	            return true;
				default:
					break;
            }
            break;
        case CLOSE_WINDOW:
            if (wnd->TextChanged)    {
                char *cp = df_malloc(25+strlen(df_window_title(wnd)));
                df_msg_send(wnd, SETFOCUS, true, 0);
                strcpy(cp, df_window_title(wnd));
                strcat(cp, "\nText changed. Save it?");
                if (df_msgbox_yes_no(cp))
                    df_msg_send(df_window_parent(wnd),
                        COMMAND, ID_SAVE, 0);
                free(cp);
            }
            wndpos = 0;
            if (wnd->extension != NULL)    {
                free(wnd->extension);
                wnd->extension = NULL;
            }
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}
/* -- point to the name component of a file specification -- */
static char *NameComponent(char *FileName)
{
    char *Fname;
    if ((Fname = strrchr(FileName, '\\')) == NULL)
        if ((Fname = strrchr(FileName, '/')) == NULL)
            if ((Fname = strrchr(FileName, ':')) == NULL)
                Fname = FileName-1;
    return Fname + 1;
}


static void FixTabMenu(void)
{
	char *cp = df_menu_get_command_text(&MainMenu, ID_TABS);
	if (cp != NULL)	{
		cp = strchr(cp, '(');
		if (cp != NULL)	{
			*(cp+1) = df_config()->Tabs + '0';
			/* Skip during initial window creation when df_window_state()->focus is NULL */
			if (df_window_state()->focus != NULL && df_window_class(df_window_state()->focus) == POPDOWNMENU)
				df_msg_send(df_window_state()->focus, PAINT, 0, 0);
		}
	}
}

void PrepFileMenu(void *w, struct Menu *mnu)
{
	WINDOW wnd = w;
	(void)mnu;
	df_menu_deactivate(&MainMenu, ID_SAVE);
	df_menu_deactivate(&MainMenu, ID_SAVEAS);
	df_menu_deactivate(&MainMenu, ID_DELETEFILE);
	if (wnd != NULL && df_window_class(wnd) == EDITBOX) {
		if (df_window_is_multiline(wnd))	{
			df_menu_activate(&MainMenu, ID_SAVE);
			df_menu_activate(&MainMenu, ID_SAVEAS);
			df_menu_activate(&MainMenu, ID_DELETEFILE);
		}
	}
}

void PrepSearchMenu(void *w, struct Menu *mnu)
{
	WINDOW wnd = w;
	(void)mnu;
	df_menu_deactivate(&MainMenu, ID_SEARCH);
	df_menu_deactivate(&MainMenu, ID_REPLACE);
	df_menu_deactivate(&MainMenu, ID_SEARCHNEXT);
	if (wnd != NULL && df_window_class(wnd) == EDITBOX) {
		if (df_window_is_multiline(wnd))	{
			df_menu_activate(&MainMenu, ID_SEARCH);
			df_menu_activate(&MainMenu, ID_REPLACE);
			df_menu_activate(&MainMenu, ID_SEARCHNEXT);
		}
	}
}

void PrepEditMenu(void *w, struct Menu *mnu)
{
	WINDOW wnd = w;
	(void)mnu;
	df_menu_deactivate(&MainMenu, ID_CUT);
	df_menu_deactivate(&MainMenu, ID_COPY);
	df_menu_deactivate(&MainMenu, ID_CLEAR);
	df_menu_deactivate(&MainMenu, ID_DELETETEXT);
	df_menu_deactivate(&MainMenu, ID_PARAGRAPH);
	df_menu_deactivate(&MainMenu, ID_PASTE);
	df_menu_deactivate(&MainMenu, ID_UNDO);
	df_menu_deactivate(&MainMenu, ID_UPCASE);
	df_menu_deactivate(&MainMenu, ID_DOWNCASE);
	df_menu_deactivate(&MainMenu, ID_WORDCOUNT);
	if (wnd != NULL && df_window_class(wnd) == EDITBOX) {
		if (df_window_is_multiline(wnd))	{
			if (df_window_text_block_marked(wnd))	{
				df_menu_activate(&MainMenu, ID_CUT);
				df_menu_activate(&MainMenu, ID_COPY);
				df_menu_activate(&MainMenu, ID_CLEAR);
				df_menu_activate(&MainMenu, ID_DELETETEXT);
				df_menu_activate(&MainMenu, ID_UPCASE);
				df_menu_activate(&MainMenu, ID_DOWNCASE);
			}
			df_menu_activate(&MainMenu, ID_PARAGRAPH);
			if (!df_window_test_attrib(wnd, READONLY) &&
						df_clipboard_has_text())
				df_menu_activate(&MainMenu, ID_PASTE);
			if (wnd->DeletedText != NULL)
				df_menu_activate(&MainMenu, ID_UNDO);
			df_menu_activate(&MainMenu, ID_WORDCOUNT);
		}
	}
}
