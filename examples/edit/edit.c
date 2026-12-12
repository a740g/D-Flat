/* --------------- edit.c -----------
   D-Flat Edit - a port of the FreeDOS Edit editor frontend,
   adapted to the RGFW-based D-Flat library (no DOS-isms).

   Differences from memopad:
   - File menu has Close; no Delete/Print/DOS Shell items
   - "named new file" CLI args: a nonexistent file argument
     opens an untitled document bound to that name
   - LoadFile offers to expand tabs at the configured width
   - SaveFile retries on write errors
   - Status bar shows modified/readonly/insert flags and
     1-based line/column
   - /R (or ReadOnly=1) opens documents in viewer mode
   - Tabs cascade offers raw-tab mode (tab size 1)
   ---------------------------------------------------- */

#include "dflat.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>

static char Untitled[] = "Untitled";
static int wndpos;
extern MBAR EditMenu;

static char UsageText[] =
    "D-Flat Edit " VERSION ".\n\n"
    "Syntax: edit [/B] [/I] [/R] [/?] [file(s)]\n"
    "  /B     Force monochrome mode\n"
    "  /I     Use inverse color scheme\n"
    "  /R     Open all files read-only (viewer mode)\n"
    "  /?     Display this help message\n"
    "  [file] Specify file(s) to load.\n"
    "         Wildcards can be used here.\n"
    "         A name that does not exist opens a new\n"
    "         untitled document bound to that name.\n";

/* the Tabs cascade label is updated in place by FixTabMenu */
static char EditTabsTitle[] = "~Tabs ( )";

static int EditAppProc(WINDOW, MESSAGE, PARAM, PARAM);
static int EditDocProc(WINDOW, MESSAGE, PARAM, PARAM);
static void NewFile(WINDOW, char *);
static void SelectFile(WINDOW);
static void PadWindow(WINDOW, char *);
static void OpenPadWindow(WINDOW, char *, char *);
static void LoadFile(WINDOW);
static void SaveFile(WINDOW, int);
static char *NameComponent(char *);
static void FixTabMenu(void);
void Calendar(WINDOW);
void Asciitable(WINDOW);

int main(int argc, char *argv[])
{
    WINDOW wnd;
    char *fileargs[argc > 0 ? argc : 1];
    char *optargs[argc > 0 ? argc : 1];
    char wtitle[80];
    int nopts, nfiles, i;

    /* Initialize VGA emulation first */
    if (!vga_init("D-Flat Edit"))
		return 1;

    if (!init_messages())
		return 1;

    Argv = argv;
    strcpy(DFlatApplication, "edit");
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
                MessageBox("Edit", UsageText);
                vga_shutdown();
                return 0;
            default:
                sprintf(optmsg, "Invalid option - /%s\n\n%s",
                        optargs[i], UsageText);
                set_initializing(FALSE);
                MessageBox("Edit", optmsg);
                vga_shutdown();
                return 1;
        }
    }

    /* Prevent event processing during window creation */
    set_initializing(TRUE);

    sprintf(wtitle, "D-Flat Edit %s%s", VERSION,
            cfg.ReadOnly ? " [viewer]" : "");

    /* Create window with proper attributes and menu */
    wnd = CreateWindow(APPLICATION,
                        wtitle,
                        0, 0, -1, -1,
                        &EditMenu,
                        NULL,
                        EditAppProc,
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

        FixTabMenu();

        LoadHelpFile("edit");

        /* load the files from args - a name that does not exist
           and has no wildcards opens a new untitled document
           bound to that name */
        for (i = 0; i < nfiles; i++)    {
            FILE *fp = NULL;
            if (strchr(fileargs[i], '*') == NULL &&
                    strchr(fileargs[i], '?') == NULL &&
                    (fp = fopen(fileargs[i], "rt")) == NULL)
                NewFile(wnd, fileargs[i]);
            else    {
                if (fp != NULL)
                    fclose(fp);
                PadWindow(wnd, fileargs[i]);
            }
        }

        while (dispatch_message() && !vga_should_close())
            ;

        vga_shutdown();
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
        OpenPadWindow(wnd, FileName, NULL);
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
        OpenPadWindow(wnd, path, NULL);
    }

    closedir(dirp);
}

/* ------- window processing module for the
                    edit application window ----- */
static int EditAppProc(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
	int rtn;
    switch (msg)    {
		case CREATE_WINDOW:
		    rtn = DefaultWndProc(wnd, msg, p1, p2);
			if (cfg.InsertMode)
				SetCommandToggle(&EditMenu, ID_INSERT);
			if (cfg.WordWrap)
				SetCommandToggle(&EditMenu, ID_WRAP);
			/* Skip FixTabMenu during initial window creation */
			if (!initializing)
				FixTabMenu();
			return rtn;
        case COMMAND:
            switch ((int)p1)    {
                case ID_NEW:
                    NewFile(wnd, NULL);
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
                case ID_CLOSE:
                    SendMessage(inFocus, CLOSE_WINDOW, 0, 0);
                    SkipApplicationControls();
                    return TRUE;
				case ID_WRAP:
			        cfg.WordWrap = GetCommandToggle(&EditMenu, ID_WRAP);
    	            return TRUE;
				case ID_INSERT:
			        cfg.InsertMode = GetCommandToggle(&EditMenu, ID_INSERT);
    	            return TRUE;
				case ID_TAB0:
					cfg.Tabs = 1; /* raw tab type-through mode */
					FixTabMenu();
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
				case ID_ASCIITAB:
					Asciitable(wnd);
					return TRUE;
                case ID_ABOUT:
                    MessageBox(
                         "About D-Flat Edit",
                        "   \xDA\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xBF\n"
                        "   \xB3    \xDC\xDC\xDC   \xDC\xDC\xDC     \xDC    \xB3\n"
                        "   \xB3    \xDB  \xDB  \xDB  \xDB    \xDB    \xB3\n"
                        "   \xB3    \xDB  \xDB  \xDB  \xDB    \xDB    \xB3\n"
                        "   \xB3    \xDB  \xDB  \xDB  \xDB \xDB  \xDB    \xB3\n"
                        "   \xB3    \xDF\xDF\xDF   \xDF\xDF\xDF   \xDF\xDF     \xB3\n"
                        "   \xC0\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xD9\n"
                        "D-Flat Edit is a multiple\n"
                        "document text editor for the\n"
                        "D-Flat windowing library,\n"
                        "modeled on FreeDOS Edit.");
                    return TRUE;
                case ID_ABOUTDFP:
                    MessageBox(
                         "About D-Flat",
                        "D-Flat is a public domain C\n"
                        "language library implementing\n"
                        "the SAA/CUA interface,\n"
                        "originally published in\n"
                        "Dr. Dobb's Journal.\n"
                        "This port runs on RGFW.");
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

/* The New command. Open an empty editor window; when FileName is
   given the document is untitled but bound to that name, so the
   first save writes there without a Save As dialog. */
static void NewFile(WINDOW wnd, char *FileName)
{
    OpenPadWindow(wnd, Untitled, FileName);
}

/* --- The Open... command. Select a file  --- */
static void SelectFile(WINDOW wnd)
{
    char FileName[MAXPATH];

    if (OpenFileDialogBox("*.*", FileName))
        {
        /* See if the document is already in a window */
	WINDOW wnd1 = FirstWindow(wnd);

        while (wnd1 != NULL)
            {
	    /* only document windows can match; the menu/status bars
               and untitled documents have a NULL extension */
	    if (GetClass(wnd1) == EDITBOX && wnd1->extension != NULL &&
                strcasecmp(FileName, wnd1->extension) == 0)
                {
		SendMessage(wnd1, SETFOCUS, TRUE, 0);
		SendMessage(wnd1, RESTORE, 0, 0);
		return;
                }

            wnd1 = NextWindow(wnd1);
            }

        OpenPadWindow(wnd, FileName, NULL);
        }

}

/* --- open a document window and load a file --- */
static void OpenPadWindow(WINDOW wnd, char *FileName, char *NewFileName)
{
    static WINDOW wnd1 = NULL;
	WINDOW wwnd;
    char *Fname = FileName;
    char *ermsg;

    if (strcmp(FileName, Untitled))
        {
        FILE *fff;
        if ((fff = fopen(FileName, "rb")) == NULL || (fclose(fff), 0))
            {
	    ermsg = DFmalloc(strlen(FileName)+20);
	    strcpy(ermsg, "No such file:\n");
	    strcat(ermsg, FileName);
	    ErrorMessage(ermsg);
	    free(ermsg);
	    return;
            }

	Fname = NameComponent(FileName);
        } /* actual filename given */

	wwnd = WatchIcon();
    wndpos += 2;
    if (wndpos == 20)
        wndpos = 2;

    if (NewFileName != NULL)
        Fname = NameComponent(NewFileName);

    wnd1 = CreateWindow(EDITBOX,
		Fname,
		(wndpos-1)*2, wndpos, 10, 40,
		NULL, wnd, EditDocProc,
		SHADOW     |
		MINMAXBOX  |
		CONTROLBOX |
		VSCROLLBAR |
		HSCROLLBAR |
		MOVEABLE   |
		HASBORDER  |
		SIZEABLE   |
        MULTILINE);

    if (cfg.ReadOnly)		/* viewer mode */
        AddAttribute(wnd1, READONLY);

    if (NewFileName != NULL)
        {
	/* command-line new file: extension holds the target
	   name but nothing is loaded */
	wnd1->extension = DFmalloc(strlen(NewFileName) + 1);
	strcpy(wnd1->extension, NewFileName);
        }
    else
        {
        if (strcmp(FileName,Untitled)) {
            wnd1->extension = DFmalloc(strlen(FileName)+1);
            strcpy(wnd1->extension, FileName);
            LoadFile(wnd1); /* Only load if not a new file */
        }

        }

	SendMessage(wwnd, CLOSE_WINDOW, 0, 0);
    SendMessage(wnd1, SETFOCUS, TRUE, 0);
    SendMessage(wnd1, MAXIMIZE, 0, 0);

}

/* --- Load the file into the editor text buffer,
       offering to expand tabs at the configured width --- */
static void LoadFile(WINDOW wnd)
{
    char *Buf = NULL;
    int recptr = 0;
	FILE *fp;
    WINDOW wwnd;

    if (!strcmp(wnd->extension, Untitled))
    {
      SendMessage(wnd, SETTEXT, (PARAM) "", 0); /* fill with empty string */
      return;
    } /* not a real file load */

    if ((fp = fopen(wnd->extension, "rt")) != NULL)
    {
        int expandTabs = -1;
        int theColumn = 0;
        unsigned int i;
        unsigned int rmax;

    	  wwnd = WatchIcon();

        while (!feof(fp))
        {
            handshake();			/* let messages flow */
            rmax = 1024;
            Buf = DFrealloc(Buf, recptr+rmax);	/* inflate buffer */
            memset(Buf+recptr, 0, rmax);	/* clear new area */
            fgets(Buf+recptr, 512, fp);		/* read more data */
            if ( (expandTabs == -1) && (cfg.Tabs > 1) &&
                 (strchr(Buf+recptr,'\t') != NULL) )
            {
                char tMsg[200];

    						SendMessage(wwnd, CLOSE_WINDOW, 0, 0);

                sprintf(tMsg,"Tabs detected in\n%s\nExpand them at tab width %d?",
                    (strlen(wnd->extension)>120) ? "file" : (char *)wnd->extension,
                    cfg.Tabs);
                expandTabs = (YesNoBox(tMsg))
                   ? 1 : 0;

    	  				wwnd = WatchIcon();

            }
            for (i=0; Buf[recptr+i]; i++)
            {
                switch (Buf[recptr+i])
                {
                    case '\r':
                    case '\n':
                        theColumn = 0;
                        break;
                    /* backspace intentionally not handled */
                    case '\t':
                        if (expandTabs == 1)
                        {
	                    if ((strlen(Buf+recptr)+cfg.Tabs+8) >= rmax)
        	            {
                	        rmax += 512;
	                        Buf = DFrealloc(Buf, recptr+rmax);
        	                memset(Buf+recptr+rmax-512, 0, 512);
                	    };
                            {   /* limit scope of j */
                                int j = cfg.Tabs - (theColumn % cfg.Tabs);
                                /* move by dist. to next tab, pad with ' ' */
				memmove(Buf+recptr+i+j, Buf+recptr+i+1, rmax-i-j);
                                /* ... +1 as we do not copy the \t itself */
                                memset(Buf+recptr+i, ' ', j);
                                theColumn += j;
                                i += j; /* do not read padding again */
                                i--;	/* because of i++ in the loop */
                            };
                        } else
                            theColumn++; /* do not expand */
                        break;
                    default:
                        theColumn++;
                } /* switch */
            } /* for */
            recptr += strlen(Buf+recptr);	/* add read-len */
        } /* while not eof */

	fclose(fp);
        if (Buf != NULL)
        {
            SendMessage(wnd, SETTEXT, (PARAM) Buf, 0); /* paste read text */
            free(Buf); /* buffer no longer needed */
        }

    		SendMessage(wwnd, CLOSE_WINDOW, 0, 0);

        /* else ran out of memory? */

    }
    else
    {
        char fMsg[200];
        sprintf(fMsg,"Could not load %s",
                    (strlen(wnd->extension)>120) ? "file" : (char *)wnd->extension);
        ErrorMessage(fMsg);
    }

}

/* ---------- save a file to disk ------------ */
static void SaveFile(WINDOW wnd, int Saveas)
{
    FILE *fp;

    if (wnd->extension == NULL || Saveas) /* ask for new name? */
        {
        char FileName[MAXPATH];

	FileName[0] = 0;
	trySaveAgain:	/* label before the dialog so a retry
	                   asks for a name again */

        if (SaveAsDialogBox("*.*", NULL, FileName))
            {
            if (wnd->extension != NULL)
                free(wnd->extension);

            wnd->extension = DFmalloc(strlen(FileName)+1);
            strcpy(wnd->extension, FileName);
            AddTitle(wnd, NameComponent(FileName));
            SendMessage(wnd, BORDER, 0, 0);
            }
        else
            {
            ErrorMessage("No name given - not saved.");
            return; /* abort if no name provided by user */
            }
        }

    if (wnd->extension != NULL)	/* if there is a filename for the window */
        {
        WINDOW mwnd;
        mwnd = MomentaryMessage("Saving...");

        if ((fp = fopen(wnd->extension, "wt")) != NULL)
            {
            size_t howmuch = strlen(GetText(wnd));
            size_t written = fwrite(GetText(wnd), 1, howmuch, fp); /* ONE item, SIZE howmuch */
            fclose(fp);
            SendMessage(mwnd, CLOSE_WINDOW, 0, 0);
            if (written != howmuch)
                {
                if (YesNoBox("Write error. Try again?"))
                    {
                    Saveas = 1;	/* ask user for a new place for next try */
                    goto trySaveAgain;
                    }
                }
            else
                wnd->TextChanged = FALSE;	/* give up */
            }
        else
            {
            char fMsg[200];
            SendMessage(mwnd, CLOSE_WINDOW, 0, 0);
            sprintf(fMsg,"Could not save %s, try again?",
                    (strlen(wnd->extension)>120) ? "file" : (char *)wnd->extension);
            if (YesNoBox(fMsg))
                {
                Saveas = 1;	/* ask user for a new place for next try */
                goto trySaveAgain;
                }
            }
        } /* if any file loaded */
}

/* ------ display the row and column in the statusbar ------ */
static void ShowPosition(WINDOW wnd)
{
    /* This is where we place the "INS" display */
    char status[64], *InsModeText;
    if (wnd->InsertMode)
        {
        InsModeText = "INS ";           /* Not on */
        }
    else
        {
        InsModeText = "OVER";           /* "Insert" (Overtype!?) is on */
        }

    if (WindowWidth(wnd) < 50) /* auto-condense */
        {
        sprintf(status, "%c %c Li:%d Co:%d",
            (cfg.ReadOnly) ? 'R' : (wnd->TextChanged ? '*' : ' '),
            InsModeText[0], (wnd->CurrLine)+1, (wnd->CurrCol)+1);
            /* 1-based column / row are nicer for humans */
        }
    else
        sprintf(status, "%c %4s  Line: %4d  Col: %3d ",
            (cfg.ReadOnly) ? 'R' : (wnd->TextChanged ? '*' : ' '),
            InsModeText, (wnd->CurrLine)+1, (wnd->CurrCol)+1);
    SendMessage(GetParent(wnd), ADDSTATUS, (PARAM) status, 0);

}

/* ----- window processing module for the editboxes ----- */
static int EditDocProc(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    int rtn;
    switch (msg)    {
	case SETFOCUS:
			if ((int)p1)    {
				wnd->InsertMode = GetCommandToggle(&EditMenu, ID_INSERT);
				wnd->WordWrapMode = GetCommandToggle(&EditMenu, ID_WRAP);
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
	    switch ((int) p1)       {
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
	    	} 	/* end of switch int p1 */
	    break;	/* end of case COMMAND  */
	case CLOSE_WINDOW:
	    if (wnd->TextChanged)
            {
            char *cp;
            BOOL saveAsFlag = 0;
            cp = DFmalloc(75+strlen(GetTitle(wnd)));
            strcpy(cp, "             The file\n            '");
            strcat(cp, GetTitle(wnd));
            strcat(cp, "'\nhas not been saved yet.  Save it now?");

            saveAsOnClose:
            SendMessage(wnd, SETFOCUS, TRUE, 0);
            if (YesNoBox(cp)) {
                SendMessage(GetParent(wnd), COMMAND,
                    (saveAsFlag ? ID_SAVEAS : ID_SAVE), 0);
                if (wnd->TextChanged) { /* still unsaved changes? */
                  ErrorMessage("File could not be saved! Try to save elsewhere.");
                  saveAsFlag = 1;
                  goto saveAsOnClose; /* do not let user leave yet */
                } /* still unsaved */
            } /* user selected "yes", save before closing window */
            free(cp);
            } /* modified file - suggested to save */

        wndpos = 0;
	    if (wnd->extension != NULL)
            {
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
	char *cp = GetCommandText(&EditMenu, ID_TABS);
	if (cp != NULL) {
		cp = strchr(cp, '(');
		if (cp != NULL) {
			*(cp+1) = (cfg.Tabs>1) ? (cfg.Tabs + '0') : '-';
			if (GetClass(inFocus) == POPDOWNMENU)
				SendMessage(inFocus, PAINT, 0, 0);
		}
	}
}

/* ---------------- the Edit menu bar ----------------
   Same layout as memopad's shared MainMenu minus the items
   that do not apply to an editor port (Delete, Bar chart),
   plus File>Close, raw-tabs, and About D-Flat. The DOS-only
   Print/Printer-setup/DOS-Shell items are intentionally absent.
------------------------------------------------------- */
DEFMENU(EditMenu)
    /* --------------- the File popdown menu ----------------*/
    POPDOWN( "~File",  PrepFileMenu, "Read/write files" )
        SELECTION( "~New",        ID_NEW,     CTRL_N, 0 )
        SELECTION( "~Open...",    ID_OPEN,    CTRL_O, 0 )
        SEPARATOR
        SELECTION( "~Save",       ID_SAVE,    CTRL_S, INACTIVE)
        SELECTION( "Save ~as...", ID_SAVEAS,       0, INACTIVE)
        SELECTION( "~Close",      ID_CLOSE,        0, INACTIVE)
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
        SELECTION( EditTabsTitle,   ID_TABS,        0,  CASCADED)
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
        SELECTION(  "~About Edit...",     ID_ABOUT,     0, 0 )
        SELECTION(  "About ~D-Flat...",   ID_ABOUTDFP,  0, 0 )
    ENDPOPDOWN

	/* ----- cascaded pulldown from Tabs... above ----- */
	CASCADED_POPDOWN( ID_TABS, NULL )
		SELECTION( "raw tabs ~0", ID_TAB0, 0, 0)
		SELECTION( "tab size ~2", ID_TAB2, 0, 0)
		SELECTION( "tab size ~4", ID_TAB4, 0, 0)
		SELECTION( "tab size ~6", ID_TAB6, 0, 0)
		SELECTION( "tab size ~8", ID_TAB8, 0, 0)
    ENDPOPDOWN

ENDMENU

/* Prep....Menu are called to activate drop-downs in the main menu bar */
void PrepFileMenu(void *w, struct Menu *mnu)
{
    WINDOW wnd = w;

    if (mnu != NULL) {}; /* unused parameter! */

    DeactivateCommand(&EditMenu, ID_SAVE);
    DeactivateCommand(&EditMenu, ID_SAVEAS);
    DeactivateCommand(&EditMenu, ID_CLOSE);

    if (cfg.ReadOnly) {		/* viewer mode */
        DeactivateCommand(&EditMenu, ID_NEW);
    }

    if (wnd != NULL && GetClass(wnd) == EDITBOX)
        {
        if (isMultiLine(wnd))
            {
            if (!cfg.ReadOnly) {
                ActivateCommand(&EditMenu, ID_SAVE);
                ActivateCommand(&EditMenu, ID_SAVEAS);
            }
            ActivateCommand(&EditMenu, ID_CLOSE);
            }

	}

}

void PrepSearchMenu(void *w, struct Menu *mnu)
{
    WINDOW wnd = w;

    if (mnu != NULL) {}; /* unused parameter! */

    DeactivateCommand(&EditMenu, ID_SEARCH);
    DeactivateCommand(&EditMenu, ID_REPLACE);
    DeactivateCommand(&EditMenu, ID_SEARCHNEXT);

    if (wnd != NULL && GetClass(wnd) == EDITBOX) {
	if (isMultiLine(wnd))   {
	    ActivateCommand(&EditMenu, ID_SEARCH);
            if (!cfg.ReadOnly) {
	        ActivateCommand(&EditMenu, ID_REPLACE);
	    }
	    ActivateCommand(&EditMenu, ID_SEARCHNEXT);
	}
    }
}

void PrepEditMenu(void *w, struct Menu *mnu)
{
    WINDOW wnd = w;

    if (mnu != NULL) {}; /* unused parameter! */

    DeactivateCommand(&EditMenu, ID_CUT);
    DeactivateCommand(&EditMenu, ID_COPY);
    DeactivateCommand(&EditMenu, ID_CLEAR);
    DeactivateCommand(&EditMenu, ID_DELETETEXT);
    DeactivateCommand(&EditMenu, ID_PARAGRAPH);
    DeactivateCommand(&EditMenu, ID_PASTE);
    DeactivateCommand(&EditMenu, ID_UNDO);
    DeactivateCommand(&EditMenu, ID_UPCASE);
    DeactivateCommand(&EditMenu, ID_DOWNCASE);
    ActivateCommand(&EditMenu, ID_WORDCOUNT);
    if (wnd != NULL && GetClass(wnd) == EDITBOX) {
	if (isMultiLine(wnd) &&
	    (!cfg.ReadOnly)) {	/* viewer mode */

	    if (TextBlockMarked(wnd))       {
		ActivateCommand(&EditMenu, ID_CUT);
		ActivateCommand(&EditMenu, ID_COPY);
		ActivateCommand(&EditMenu, ID_CLEAR);
		ActivateCommand(&EditMenu, ID_DELETETEXT);
                ActivateCommand(&EditMenu, ID_UPCASE);
                ActivateCommand(&EditMenu, ID_DOWNCASE);
	    }
	    ActivateCommand(&EditMenu, ID_PARAGRAPH);
	    if (!TestAttribute(wnd, READONLY) &&
		DFClipboardHasText())
		ActivateCommand(&EditMenu, ID_PASTE);
	    if (wnd->DeletedText != NULL)
		ActivateCommand(&EditMenu, ID_UNDO);
	} /* editable non-empty EDITBOX */
    }
}
