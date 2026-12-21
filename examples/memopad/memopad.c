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
		SELECTION( "~Calendar",   ID_CALENDAR,     0,   0)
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
    POPDOWN( "~Window", PrepWindowMenu, "Select/close document windows" )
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
void Calendar(WINDOW);
void BarChart(WINDOW);
void Asciitable(WINDOW);

int main(int argc, char *argv[])
{
    WINDOW wnd;
    char *fileargs[argc > 0 ? argc : 1];
    char *optargs[argc > 0 ? argc : 1];
    int nopts, nfiles, i;

    /* Initialize VGA emulation first */
    if (!df_screen_init("D-Flat MemoPad"))
		return 1;

    if (!init_messages())
		return 1;

    Argv = argv;
	strcpy(DFlatApplication, "memopad");
	LoadConfig();

    /* split /options from file arguments and apply them */
    nopts = ClassifyArgs(argc, argv, fileargs, optargs);
    nfiles = argc - 1 - nopts;
    for (i = 0; i < nopts; i++)    {
        char optmsg[512];
        switch (toupper((unsigned char)optargs[i][0]))    {
            case 'R':
                cfg.ReadOnly = TRUE;
                EditorGlobalReadOnly = TRUE;
                break;
            case 'B':
                cfg.mono = 1;
                memcpy(cfg.clr, bw, sizeof bw);
                break;
            case 'I':
                cfg.mono = 2;
                memcpy(cfg.clr, reverse, sizeof reverse);
                break;
            case '?':
                set_initializing(FALSE);
                MessageBox("MemoPad", UsageText);
                df_screen_shutdown();
                return 0;
            default:
                sprintf(optmsg, "Invalid option - /%s\n\n%s",
                        optargs[i], UsageText);
                set_initializing(FALSE);
                MessageBox("MemoPad", optmsg);
                df_screen_shutdown();
                return 1;
        }
    }

    /* Prevent event processing during window creation */
    set_initializing(TRUE);

    /* Create window with proper attributes and menu */
    wnd = CreateWindow(APPLICATION,
                        "D-Flat MemoPad " VERSION,
                        0, 0, -1, -1,
                        &MainMenu,
                        NULL,
                        MemoPadProc,
                        HASSTATUSBAR |
						VISIBLE
                        );

    /* Re-enable event processing after window creation */
    set_initializing(FALSE);

    if (wnd != NULL) {
        /* Initialize window state before event loop */
        SendMessage(wnd, PAINT, 0, 0);
        SendMessage(wnd, SHOW_WINDOW, 0, 0);
        SendMessage(wnd, SETFOCUS, TRUE, 0);

        DropTargetWnd = wnd;
        df_screen_set_drop_callback(OnDropFile);

        FixTabMenu();
        
        LoadHelpFile("memopad");
        
        for (i = 0; i < nfiles; i++)
            PadWindow(wnd, fileargs[i]);
        
        while (dispatch_message() && !df_screen_should_close())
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

    CreatePath(path, FileName, FALSE, FALSE);
    cp = path+strlen(path);
    CreatePath(path, FileName, TRUE, FALSE);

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
		    rtn = DefaultWndProc(wnd, msg, p1, p2);
			if (cfg.InsertMode)
				SetCommandToggle(&MainMenu, ID_INSERT);
			if (cfg.WordWrap)
				SetCommandToggle(&MainMenu, ID_WRAP);
			/* Skip FixTabMenu during initial window creation */
			if (!initializing)
				FixTabMenu();
			return rtn;
        case COMMAND:
            switch ((int)p1)    {
                case ID_NEW:
                    NewFile(wnd);
                    return TRUE;
                case ID_OPEN:
                    SelectFile(wnd);
                    return TRUE;
                case ID_SAVE:
                    SaveFile(inFocus, FALSE);
                    return TRUE;
                case ID_SAVEAS:
                    SaveFile(inFocus, TRUE);
                    return TRUE;
                case ID_DELETEFILE:
                    DeleteFile(inFocus);
                    return TRUE;
				case ID_EXIT:	
					if (!YesNoBox("Exit Memopad?"))
						return FALSE;
					break;
				case ID_WRAP:
			        cfg.WordWrap = GetCommandToggle(&MainMenu, ID_WRAP);
    	            return TRUE;
				case ID_INSERT:
			        cfg.InsertMode = GetCommandToggle(&MainMenu, ID_INSERT);
    	            return TRUE;
				case ID_TAB2:
					cfg.Tabs = 2;
					FixTabMenu();
                    return TRUE;
				case ID_TAB4:
					cfg.Tabs = 4;
					FixTabMenu();
                    return TRUE;
				case ID_TAB6:
					cfg.Tabs = 6;					
					FixTabMenu();
                    return TRUE;
				case ID_TAB8:
					cfg.Tabs = 8;
					FixTabMenu();
                    return TRUE;
				case ID_CALENDAR:
					Calendar(wnd);
					return TRUE;
				case ID_BARCHART:
					BarChart(wnd);
					return TRUE;
				case ID_ASCIITAB:
					Asciitable(wnd);
					return TRUE;
                case ID_ABOUT:
                    MessageBox(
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
                    return TRUE;
                default:
                    break;
            }
            break;
        case SCREEN_RESIZED:    {
            /* let the application window resize first (menu/status
               bars are rebuilt by the library), then scale the
               document windows to the new client area */
            RECT oldcr = ClientRect(wnd);
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            RECT newcr = ClientRect(wnd);
            int ocw = RectWidth(oldcr), och = RectHeight(oldcr);
            int ncw = RectWidth(newcr), nch = RectHeight(newcr);
            if (ocw > 0 && och > 0 && (ocw != ncw || och != nch))    {
                WINDOW c = FirstWindow(wnd);
                while (c != NULL)    {
                    if (GetClass(c) == EDITBOX)    {
                        int nl = RectLeft(newcr) +
                            (GetLeft(c) - RectLeft(oldcr)) * ncw / ocw;
                        int nt = RectTop(newcr) +
                            (GetTop(c) - RectTop(oldcr)) * nch / och;
                        int nw = WindowWidth(c) * ncw / ocw;
                        int nh = WindowHeight(c) * nch / och;
                        if (nw < 10) nw = 10;
                        if (nh < 5)  nh = 5;
                        if (nl < RectLeft(newcr)) nl = RectLeft(newcr);
                        if (nt < RectTop(newcr)) nt = RectTop(newcr);
                        if (nl + nw > RectRight(newcr) + 1)
                            nw = RectRight(newcr) + 1 - nl;
                        if (nt + nh > RectBottom(newcr) + 1)
                            nh = RectBottom(newcr) + 1 - nt;
                        if (nw >= 10 && nh >= 5)    {
                            SendMessage(c, MOVE, (PARAM)nl, (PARAM)nt);
                            SendMessage(c, SIZE,
                                (PARAM)(nl + nw - 1), (PARAM)(nt + nh - 1));
                        }
                    }
                    c = NextWindow(c);
                }
            }
            return rtn;
        }
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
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
    if (FileDialogBox(&o))    {
        /* --- see if the document is already in a window --- */
        WINDOW wnd1 = FirstWindow(wnd);
        while (wnd1 != NULL)    {
            /* only document windows can match; the menu/status bars
               and untitled documents have a NULL extension */
            if (GetClass(wnd1) == EDITBOX && wnd1->extension != NULL &&
                strcasecmp(FileName, wnd1->extension) == 0)    {
                SendMessage(wnd1, SETFOCUS, TRUE, 0);
                SendMessage(wnd1, RESTORE, 0, 0);
                return;
            }
            wnd1 = NextWindow(wnd1);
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
    if (!IsAbsolutePath(FileName)) {
        char cwd[MAXPATH+1];
        getcwd(cwd, sizeof cwd);
        NormalizePath(cwd);
        JoinPath(out, outlen, cwd, FileName);
    }
    else
        snprintf(out, outlen, "%s", FileName);
    NormalizePath(out);
}

/* focus the document window if the file is already open */
static int DocumentIsOpen(WINDOW wnd, const char *FileName)
{
    WINDOW wnd1 = FirstWindow(wnd);
    while (wnd1 != NULL)    {
        /* only document windows can match; the menu/status bars
           and untitled documents have a NULL extension */
        if (GetClass(wnd1) == EDITBOX && wnd1->extension != NULL &&
            strcasecmp(FileName, wnd1->extension) == 0)    {
            SendMessage(wnd1, SETFOCUS, TRUE, 0);
            SendMessage(wnd1, RESTORE, 0, 0);
            return 1;
        }
        wnd1 = NextWindow(wnd1);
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
        if (!IsAbsolutePath(FileName)) {
            char cwd[MAXPATH+1];
            getcwd(cwd, sizeof cwd);
            NormalizePath(cwd);
            JoinPath(rp, sizeof rp, cwd, FileName);
        }
        else
            snprintf(rp, sizeof rp, "%s", FileName);
        NormalizePath(rp);
        FileName = rp;
        FILE* fff;
        if ((fff = fopen(FileName, "rb")) == NULL || (fclose(fff), 0)) {
            ermsg = DFmalloc(strlen(FileName)+20);
            strcpy(ermsg, "No such file as\n");
            strcat(ermsg, FileName);
            ErrorMessage(ermsg);
            free(ermsg);
            return;
        }
        Fname = NameComponent(FileName);
    }
	wwnd = WatchIcon();
    wndpos += 2;
    if (wndpos == 20)
        wndpos = 2;
    wnd1 = CreateWindow(EDITBOX,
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
    if (cfg.ReadOnly)
        AddAttribute(wnd1, READONLY);
    if (strcmp(FileName, Untitled))    {
        wnd1->extension = DFmalloc(strlen(FileName)+1);
        strcpy(wnd1->extension, FileName);
        LoadFile(wnd1);
    }
	SendMessage(wwnd, CLOSE_WINDOW, 0, 0);
    SendMessage(wnd1, SETFOCUS, TRUE, 0);
}
/* --- Load the notepad file into the editor text buffer --- */
static void LoadFile(WINDOW wnd)
{
    char *Buf = NULL;
	int recptr = 0;
    FILE *fp;

    if ((fp = fopen(wnd->extension, "rt")) != NULL)    {
		while (!feof(fp))	{
			handshake();
			Buf = DFrealloc(Buf, recptr+150);
			memset(Buf+recptr, 0, 150);
        	fgets(Buf+recptr, 150, fp);
			recptr += strlen(Buf+recptr);
		}
        fclose(fp);
		if (Buf != NULL)	{
	        SendMessage(wnd, SETTEXT, (PARAM) Buf, 0);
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
        o.SaveMode = TRUE;
        o.Result = FileName;
        o.ResultLen = sizeof FileName;
        if (FileDialogBox(&o))    {
            if (wnd->extension != NULL)
                free(wnd->extension);
            wnd->extension = DFmalloc(strlen(FileName)+1);
            strcpy(wnd->extension, FileName);
            AddTitle(wnd, NameComponent(FileName));
            SendMessage(wnd, BORDER, 0, 0);
        }
        else
            return;
    }
    if (wnd->extension != NULL)    {
        WINDOW mwnd = MomentaryMessage("Saving the file");
        if ((fp = fopen(wnd->extension, "wt")) != NULL)    {
            fwrite(GetText(wnd), strlen(GetText(wnd)), 1, fp);
            fclose(fp);
            wnd->TextChanged = FALSE;
        }
        SendMessage(mwnd, CLOSE_WINDOW, 0, 0);
    }
}
/* -------- delete a file ------------ */
static void DeleteFile(WINDOW wnd)
{
    if (wnd->extension != NULL)    {
        if (strcmp(wnd->extension, Untitled))    {
            char *fn = NameComponent(wnd->extension);
            if (fn != NULL)    {
                char *msg = DFmalloc(strlen(fn) + 9);
                sprintf(msg, "Delete %s?", fn);
                if (YesNoBox(msg))    {
                    remove(wnd->extension);
                    SendMessage(wnd, CLOSE_WINDOW, 0, 0);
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
    SendMessage(GetParent(wnd), ADDSTATUS, (PARAM) status, 0);
}
/* ----- window processing module for the editboxes ----- */
static int MemoPadEditorProc(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    int rtn;
    switch (msg)    {
        case SETFOCUS:
			if ((int)p1)	{
				wnd->InsertMode = GetCommandToggle(&MainMenu, ID_INSERT);
				wnd->WordWrapMode = GetCommandToggle(&MainMenu, ID_WRAP);
			}
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            if ((int)p1 == FALSE)
                SendMessage(GetParent(wnd), ADDSTATUS, 0, 0);
            else 
                ShowPosition(wnd);
            return rtn;
        case KEYBOARD_CURSOR:
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            ShowPosition(wnd);
            return rtn;
        case COMMAND:
			switch ((int) p1)	{
				case ID_HELP:
	                DisplayHelp(wnd, "MEMOPADDOC");
    	            return TRUE;
				case ID_WRAP:
					SendMessage(GetParent(wnd), COMMAND, ID_WRAP, 0);
					wnd->WordWrapMode = cfg.WordWrap;
    	            return TRUE;
				case ID_INSERT:
					SendMessage(GetParent(wnd), COMMAND, ID_INSERT, 0);
					wnd->InsertMode = cfg.InsertMode;
					SendMessage(NULL, SHOW_CURSOR, wnd->InsertMode, 0);
    	            return TRUE;
				default:
					break;
            }
            break;
        case CLOSE_WINDOW:
            if (wnd->TextChanged)    {
                char *cp = DFmalloc(25+strlen(GetTitle(wnd)));
                SendMessage(wnd, SETFOCUS, TRUE, 0);
                strcpy(cp, GetTitle(wnd));
                strcat(cp, "\nText changed. Save it?");
                if (YesNoBox(cp))
                    SendMessage(GetParent(wnd),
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
    return DefaultWndProc(wnd, msg, p1, p2);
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
	char *cp = GetCommandText(&MainMenu, ID_TABS);
	if (cp != NULL)	{
		cp = strchr(cp, '(');
		if (cp != NULL)	{
			*(cp+1) = cfg.Tabs + '0';
			/* Skip during initial window creation when inFocus is NULL */
			if (inFocus != NULL && GetClass(inFocus) == POPDOWNMENU)
				SendMessage(inFocus, PAINT, 0, 0);
		}
	}
}

void PrepFileMenu(void *w, struct Menu *mnu)
{
	WINDOW wnd = w;
	(void)mnu;
	DeactivateCommand(&MainMenu, ID_SAVE);
	DeactivateCommand(&MainMenu, ID_SAVEAS);
	DeactivateCommand(&MainMenu, ID_DELETEFILE);
	if (wnd != NULL && GetClass(wnd) == EDITBOX) {
		if (isMultiLine(wnd))	{
			ActivateCommand(&MainMenu, ID_SAVE);
			ActivateCommand(&MainMenu, ID_SAVEAS);
			ActivateCommand(&MainMenu, ID_DELETEFILE);
		}
	}
}

void PrepSearchMenu(void *w, struct Menu *mnu)
{
	WINDOW wnd = w;
	(void)mnu;
	DeactivateCommand(&MainMenu, ID_SEARCH);
	DeactivateCommand(&MainMenu, ID_REPLACE);
	DeactivateCommand(&MainMenu, ID_SEARCHNEXT);
	if (wnd != NULL && GetClass(wnd) == EDITBOX) {
		if (isMultiLine(wnd))	{
			ActivateCommand(&MainMenu, ID_SEARCH);
			ActivateCommand(&MainMenu, ID_REPLACE);
			ActivateCommand(&MainMenu, ID_SEARCHNEXT);
		}
	}
}

void PrepEditMenu(void *w, struct Menu *mnu)
{
	WINDOW wnd = w;
	(void)mnu;
	DeactivateCommand(&MainMenu, ID_CUT);
	DeactivateCommand(&MainMenu, ID_COPY);
	DeactivateCommand(&MainMenu, ID_CLEAR);
	DeactivateCommand(&MainMenu, ID_DELETETEXT);
	DeactivateCommand(&MainMenu, ID_PARAGRAPH);
	DeactivateCommand(&MainMenu, ID_PASTE);
	DeactivateCommand(&MainMenu, ID_UNDO);
	DeactivateCommand(&MainMenu, ID_UPCASE);
	DeactivateCommand(&MainMenu, ID_DOWNCASE);
	DeactivateCommand(&MainMenu, ID_WORDCOUNT);
	if (wnd != NULL && GetClass(wnd) == EDITBOX) {
		if (isMultiLine(wnd))	{
			if (TextBlockMarked(wnd))	{
				ActivateCommand(&MainMenu, ID_CUT);
				ActivateCommand(&MainMenu, ID_COPY);
				ActivateCommand(&MainMenu, ID_CLEAR);
				ActivateCommand(&MainMenu, ID_DELETETEXT);
				ActivateCommand(&MainMenu, ID_UPCASE);
				ActivateCommand(&MainMenu, ID_DOWNCASE);
			}
			ActivateCommand(&MainMenu, ID_PARAGRAPH);
			if (!TestAttribute(wnd, READONLY) &&
						DFClipboardHasText())
				ActivateCommand(&MainMenu, ID_PASTE);
			if (wnd->DeletedText != NULL)
				ActivateCommand(&MainMenu, ID_UNDO);
			ActivateCommand(&MainMenu, ID_WORDCOUNT);
		}
	}
}
