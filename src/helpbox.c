/* ------------ helpbox.c ----------- */

#include "dflat.h"
#include "htree.h"

/* -------- strings of D-Flat classes for calling default
      help text collections -------- */
static char *class_names[] = {
#undef ClassDef
#define ClassDef(c, b, p, a) #c,
#include "classes.h"
    NULL};

#define MAXHEIGHT (df_screen_get_height() - 10)

static struct helps *FirstHelp;
static struct helps *ThisHelp;
static int HelpCount;
static char HelpFileName[MAXPATH];

/* help-navigation stack: grows on demand */
static int *HelpStack;
static int HelpStackCap;
static int stacked;

/* --- keywords in the current help text: grows on demand --- */
static struct keywords {
    struct helps *hkey;
    int lineno;
    int off1, off2, off3;
    char isDefinition;
} *KeyWords;

static int KeyWordCap;
static struct keywords *thisword;
static int keywordcount;

static FILE *helpfp;
static char *hline;
static bool Helping;

static void SelectHelp(WINDOW, struct helps *, bool);
static void ReadHelp(WINDOW);
static struct helps *FindHelp(char *);
static void DisplayDefinition(WINDOW, char *);
static void BestFit(WINDOW, DIALOGWINDOW *);

/* ------------- CREATE_WINDOW message ------------ */
static void CreateWindowMsg(WINDOW wnd) {
    Helping = true;
    df_window_set_class(wnd, HELPBOX);
    df_window_init_colors(wnd);
    if (ThisHelp != NULL)
        ThisHelp->hwnd = wnd;
}

/* ------------- COMMAND message ------------ */
static bool CommandMsg(WINDOW wnd, PARAM p1) {
    switch ((int)p1) {
    case ID_PREV:
        if (ThisHelp != NULL)
            SelectHelp(wnd, FirstHelp + (ThisHelp->prevhlp), true);
        return true;
    case ID_NEXT:
        if (ThisHelp != NULL)
            SelectHelp(wnd, FirstHelp + (ThisHelp->nexthlp), true);
        return true;
    case ID_BACK:
        if (stacked)
            SelectHelp(wnd, FirstHelp + HelpStack[--stacked], false);
        return true;
    default:
        break;
    }
    return false;
}

/* ------------- KEYBOARD message ------------ */
static bool KeyboardMsg(WINDOW wnd, PARAM p1) {
    WINDOW cwnd;

    cwnd = df_dial_control_window(wnd->extension, ID_HELPTEXT);
    if (cwnd == NULL || df_window_state()->focus != cwnd)
        return false;
    switch ((int)p1) {
    case '\r':
        if (keywordcount)
            if (thisword != NULL) {
                char *hp = thisword->hkey->hname;
                if (thisword->isDefinition)
                    DisplayDefinition(df_window_parent(wnd), hp);
                else
                    SelectHelp(wnd, thisword->hkey, true);
            }
        return true;
    case '\t':
        if (!keywordcount)
            return true;
        if (thisword == NULL || ++thisword == KeyWords + keywordcount)
            thisword = KeyWords;
        break;
    case SHIFT_HT:
        if (!keywordcount)
            return true;
        if (thisword == NULL || thisword == KeyWords)
            thisword = KeyWords + keywordcount;
        --thisword;
        break;
        ;
    default:
        return false;
    }
    if (thisword->lineno < cwnd->wtop || thisword->lineno >= cwnd->wtop + df_window_client_height(cwnd)) {
        int distance = df_window_client_height(cwnd) / 2;
        do {
            cwnd->wtop = thisword->lineno - distance;
            distance /= 2;
        } while (cwnd->wtop < 0);
    }
    df_msg_send(cwnd, PAINT, 0, 0);
    return true;
}

/* ---- window processing module for the HELPBOX ------- */
int df_helpbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    switch (msg) {
    case CREATE_WINDOW:
        CreateWindowMsg(wnd);
        break;
    case INITIATE_DIALOG:
        ReadHelp(wnd);
        break;
    case COMMAND:
        if (p2 != 0)
            break;
        if (CommandMsg(wnd, p1))
            return true;
        break;
    case KEYBOARD:
        if (df_window_state()->moving)
            break;
        if (KeyboardMsg(wnd, p1))
            return true;
        break;
    case CLOSE_WINDOW:
        if (ThisHelp != NULL)
            ThisHelp->hwnd = NULL;
        Helping = false;
        break;
    default:
        break;
    }
    return df_window_base_wndproc(HELPBOX, wnd, msg, p1, p2);
}

/* ---- PAINT message for the helpbox text editbox ---- */
static int PaintMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    int rtn;
    if (thisword != NULL) {
        WINDOW pwnd = df_window_parent(wnd);
        char *cp;
        cp = df_window_text_line(wnd, thisword->lineno);
        cp += thisword->off1;
        *(cp + 1) = (pwnd->WindowColors[SELECT_COLOR][FG] & 255) | 0x80;
        *(cp + 2) = (pwnd->WindowColors[SELECT_COLOR][BG] & 255) | 0x80;
        rtn = df_window_default_wndproc(wnd, PAINT, p1, p2);
        *(cp + 1) = (pwnd->WindowColors[HILITE_COLOR][FG] & 255) | 0x80;
        *(cp + 2) = (pwnd->WindowColors[HILITE_COLOR][BG] & 255) | 0x80;
        return rtn;
    }
    return df_window_default_wndproc(wnd, PAINT, p1, p2);
}

/* ---- keyword hit-test shared by press-position checks ---- */
static int KeywordHit(WINDOW wnd, PARAM p1, PARAM p2) {
    int mx, my, i;

    mx = (int)p1 - df_window_client_left(wnd);
    my = (int)p2 - df_window_client_top(wnd);
    my += wnd->wtop;
    thisword = KeyWords;
    for (i = 0; i < keywordcount; i++) {
        if (my == thisword->lineno) {
            if (mx >= thisword->off2 && mx < thisword->off3) {
                df_msg_send(wnd, PAINT, 0, 0);
                if (thisword->isDefinition) {
                    WINDOW pwnd = df_window_parent(wnd);
                    if (pwnd != NULL)
                        DisplayDefinition(df_window_parent(pwnd), thisword->hkey->hname);
                }
                break;
            }
        }
        thisword++;
    }
    if (i == keywordcount)
        thisword = NULL;
    return i;
}

/* ---- CLICK message for the helpbox text editbox ---- */
static int ClickMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    /* only the client area holds keywords; clicks on the
       scrollbar or border must not hit-test */
    if (df_rect_inside((int)p1, (int)p2, df_rect_client(wnd)))
        KeywordHit(wnd, p1, p2);
    return true;
}

/* --- window processing module for HELPBOX's text EDITBOX -- */
int df_help_text_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    switch (msg) {
    case KEYBOARD:
        break;
    case PAINT:
        return PaintMsg(wnd, p1, p2);
    case LEFT_BUTTON:
        /* press only positions the cursor; keyword links
           activate on CLICK (release inside the same window).
           The press must be consumed (true) or the click
           tracker never arms and no CLICK is synthesized */
        df_window_default_wndproc(wnd, LEFT_BUTTON, p1, p2);
        return true;
    case CLICK:
        return ClickMsg(wnd, p1, p2);
    case DOUBLE_CLICK:
        df_msg_post(wnd, KEYBOARD, '\r', 0);
        break;
    default:
        break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

/* -------- read the help text into the editbox ------- */
static void ReadHelp(WINDOW wnd) {
    WINDOW cwnd = df_dial_control_window(wnd->extension, ID_HELPTEXT);
    int linectr = 0;
    if (cwnd == NULL)
        return;
    thisword = KeyWords;
    keywordcount = 0;
    cwnd->wndproc = df_help_text_proc;
    df_msg_send(cwnd, CLEARTEXT, 0, 0);
    /* ----- read the help text ------- */
    while (true) {
        char *cp, *cp1;
        int colorct = 0;
        if ((hline = df_help_get_line()) == NULL)
            break;
        if (*hline == '<')
            break;
        hline[strlen(hline) - 1] = '\0';
        cp = hline;
        /* --- add help text to the help window --- */
        while (cp != NULL) {
            if ((cp = strchr(cp, '[')) != NULL) {
                /* ----- hit a new key word ----- */
                if (*(cp + 1) != '.' && *(cp + 1) != '*') {
                    cp++;
                    continue;
                }
                if (keywordcount == KeyWordCap) {
                    KeyWordCap = KeyWordCap ? KeyWordCap * 2 : 16;
                    KeyWords = df_realloc(KeyWords, (size_t)KeyWordCap * sizeof(*KeyWords));
                    thisword = KeyWords + keywordcount;
                }
                thisword->lineno = cwnd->wlines;
                thisword->off1 = (int)((char *)cp - (char *)hline);
                thisword->off2 = thisword->off1 - colorct * 4;
                thisword->isDefinition = *(cp + 1) == '*';
                colorct++;
                *cp++ = CHANGECOLOR;
                *cp++ = (wnd->WindowColors[HILITE_COLOR][FG] & 255) | 0x80;
                *cp++ = (wnd->WindowColors[HILITE_COLOR][BG] & 255) | 0x80;
                cp1 = cp;
                if ((cp = strchr(cp, ']')) != NULL) {
                    if (thisword != NULL)
                        thisword->off3 = thisword->off2 + (int)((char *)cp - (char *)cp1);
                    *cp++ = RESETCOLOR;
                }
                if ((cp = strchr(cp, '<')) != NULL) {
                    char *cp1 = strchr(cp, '>');
                    if (cp1 != NULL) {
                        static char *hname;
                        static size_t hname_cap;
                        int len = (int)(cp1 - (char *)cp);
                        hname = df_grow_buf((void **)&hname, &hname_cap, (size_t)len + 1);
                        strncpy(hname, cp + 1, len - 1);
                        hname[len - 1] = '\0';
                        thisword->hkey = FindHelp(hname);
                        memmove(cp, cp1 + 1, strlen(cp1));
                    }
                }
                thisword++;
                keywordcount++;
            }
        }
        df_dial_put_text(wnd, ID_HELPTEXT, hline);
        /* -- display help text as soon as window is full -- */
        if (++linectr == df_window_client_height(cwnd)) {
            struct keywords *holdthis = thisword;
            thisword = NULL;
            df_msg_send(cwnd, PAINT, 0, 0);
            thisword = holdthis;
        }
        if (linectr > df_window_client_height(cwnd) && !df_window_test_attrib(cwnd, VSCROLLBAR)) {
            df_window_add_attrib(cwnd, VSCROLLBAR);
            df_msg_send(cwnd, BORDER, 0, 0);
        }
    }
    thisword = NULL;
}

/* ----------- load the help text file ------------ */
void df_help_load(char *fname) {
    long where;
    int i;
    if (Helping)
        return;
    df_help_unload();
    if ((helpfp = df_help_open_file(fname, "rb")) == NULL)
        return;
    snprintf(HelpFileName, sizeof HelpFileName, "%s", fname);
    fseek(helpfp, -(long)sizeof(long), SEEK_END);
    fread(&where, sizeof(long), 1, helpfp);
    fseek(helpfp, where, SEEK_SET);
    fread(&HelpCount, sizeof(int), 1, helpfp);
    FirstHelp = df_calloc(sizeof(struct helps) * HelpCount, 1);
    for (i = 0; i < HelpCount; i++) {
        int len;
        fread(&len, sizeof(int), 1, helpfp);
        if (len) {
            (FirstHelp + i)->hname = df_calloc(len + 1, 1);
            fread((FirstHelp + i)->hname, len + 1, 1, helpfp);
        }
        fread(&len, sizeof(int), 1, helpfp);
        if (len) {
            (FirstHelp + i)->comment = df_calloc(len + 1, 1);
            fread((FirstHelp + i)->comment, len + 1, 1, helpfp);
        }
        fread(&(FirstHelp + i)->hptr, sizeof(int) * 5 + sizeof(long), 1, helpfp);
    }
    fclose(helpfp);
    helpfp = NULL;
}

/* ------ free the memory used by the help file table ------ */
void df_help_unload(void) {
    int i;
    for (i = 0; i < HelpCount; i++) {
        free((FirstHelp + i)->comment);
        free((FirstHelp + i)->hname);
    }
    free(FirstHelp);
    FirstHelp = NULL;
    free(df_help_tree());
    df_set_help_tree(NULL);
}

static void BuildHelpBox(WINDOW wnd) {
    int offset, i;

    /* -- seek to the first line of the help text -- */
    df_help_seek_line(ThisHelp->hptr, ThisHelp->bit);
    /* ----- read the title ----- */
    hline = df_help_get_line();
    if (hline == NULL)
        hline = "";
    if (*hline)
        hline[strlen(hline) - 1] = '\0';
    free(df_help_dialog()->dwnd.title);
    df_help_dialog()->dwnd.title = df_malloc(strlen(hline) + 1);
    strcpy(df_help_dialog()->dwnd.title, hline);
    /* ----- set the height and width ----- */
    df_help_dialog()->dwnd.h = df_min(ThisHelp->hheight, MAXHEIGHT) + 7;
    df_help_dialog()->dwnd.w = df_max(45, ThisHelp->hwidth + 6);
    /* ------ position the help window ----- */
    if (wnd != NULL)
        BestFit(wnd, &df_help_dialog()->dwnd);
    /* ------- position the command buttons ------ */
    df_help_dialog()->ctl[0].dwnd.w = df_max(40, ThisHelp->hwidth + 2);
    df_help_dialog()->ctl[0].dwnd.h = df_min(ThisHelp->hheight, MAXHEIGHT) + 2;
    offset = (df_help_dialog()->dwnd.w - 40) / 2;
    for (i = 1; i < 5; i++) {
        df_help_dialog()->ctl[i].dwnd.y = df_min(ThisHelp->hheight, MAXHEIGHT) + 3;
        df_help_dialog()->ctl[i].dwnd.x = (i - 1) * 10 + offset;
    }
    /* ---- disable ineffective buttons ---- */
    if (ThisHelp->nexthlp == -1)
        df_dial_disable_button(df_help_dialog(), ID_NEXT);
    else
        df_dial_enable_button(df_help_dialog(), ID_NEXT);
    if (ThisHelp->prevhlp == -1)
        df_dial_disable_button(df_help_dialog(), ID_PREV);
    else
        df_dial_enable_button(df_help_dialog(), ID_PREV);
}

/* ----- select a new help window from its name ----- */
static void SelectHelp(WINDOW wnd, struct helps *newhelp, bool recall) {
    if (newhelp != NULL) {
        int i, x, y;
        df_msg_send(wnd, HIDE_WINDOW, 0, 0);
        if (recall) {
            if (stacked == HelpStackCap) {
                HelpStackCap = HelpStackCap ? HelpStackCap * 2 : 16;
                HelpStack = df_realloc(HelpStack, (size_t)HelpStackCap * sizeof(int));
            }
            HelpStack[stacked++] = ThisHelp - FirstHelp;
        }
        ThisHelp = newhelp;
        df_msg_send(df_window_parent(wnd), DISPLAY_HELP, (PARAM)ThisHelp->hname, 0);
        if (stacked)
            df_dial_enable_button(df_help_dialog(), ID_BACK);
        else
            df_dial_disable_button(df_help_dialog(), ID_BACK);
        BuildHelpBox(NULL);
        df_window_add_title(wnd, df_help_dialog()->dwnd.title);
        /* --- reposition and resize the help window --- */
        df_help_dialog()->dwnd.x = (df_screen_get_width() - df_help_dialog()->dwnd.w) / 2;
        df_help_dialog()->dwnd.y = (df_screen_get_height() - df_help_dialog()->dwnd.h) / 2;
        df_msg_send(wnd, MOVE, df_help_dialog()->dwnd.x, df_help_dialog()->dwnd.y);
        df_msg_send(wnd, SIZE, df_help_dialog()->dwnd.x + df_help_dialog()->dwnd.w - 1, df_help_dialog()->dwnd.y + df_help_dialog()->dwnd.h - 1);
        /* --- reposition the controls --- */
        for (i = 0; i < 5; i++) {
            WINDOW cwnd = df_help_dialog()->ctl[i].wnd;
            x = df_help_dialog()->ctl[i].dwnd.x + df_window_client_left(wnd);
            y = df_help_dialog()->ctl[i].dwnd.y + df_window_client_top(wnd);
            df_msg_send(cwnd, MOVE, x, y);
            if (i == 0) {
                x += df_help_dialog()->ctl[i].dwnd.w - 1;
                y += df_help_dialog()->ctl[i].dwnd.h - 1;
                df_msg_send(cwnd, SIZE, x, y);
            }
        }
        /* --- read the help text into the help window --- */
        ReadHelp(wnd);
        df_list_refocus(wnd);
        df_msg_send(wnd, SHOW_WINDOW, 0, 0);
    }
}

/* ---- strip tildes from the help name ----
   Returns a pointer to an internal growable buffer; help names have
   no length limit. */
static char *StripTildes(char *hp) {
    static char *buf;
    static size_t cap;
    char *d;
    buf = df_grow_buf((void **)&buf, &cap, strlen(hp) + 1);
    d = buf;
    while (*hp) {
        if (*hp != '~')
            *d++ = *hp;
        hp++;
    }
    *d = '\0';
    return buf;
}

/* --- return the comment associated with a help window --- */

/* ---------- display help text ----------- */
bool df_help_display(WINDOW wnd, char *Help) {
    char *FixedHelp = StripTildes(Help);
    bool rtn = false;

    if (Helping)
        return true;
    stacked = 0;
    wnd->isHelping++;
    if ((ThisHelp = FindHelp(FixedHelp)) != NULL) {
        if ((helpfp = df_help_open_file(HelpFileName, "rb")) != NULL) {
            BuildHelpBox(wnd);
            df_dial_disable_button(df_help_dialog(), ID_BACK);
            /* ------- display the help window ----- */
            df_dial_dialog(NULL, df_help_dialog(), true, df_helpbox_wndproc);
            free(df_help_dialog()->dwnd.title);
            df_help_dialog()->dwnd.title = NULL;
            fclose(helpfp);
            helpfp = NULL;
            rtn = true;
        }
    }
    --wnd->isHelping;
    return rtn;
}

/* ------- display a definition window --------- */
static void DisplayDefinition(WINDOW wnd, char *def) {
    WINDOW dwnd;
    WINDOW hwnd = wnd;
    int y;
    struct helps *HoldThisHelp;

    HoldThisHelp = ThisHelp;
    if (df_window_class(wnd) == POPDOWNMENU)
        hwnd = df_window_parent(wnd);
    y = df_window_class(hwnd) == MENUBAR ? 2 : 1;
    if ((ThisHelp = FindHelp(def)) != NULL) {
        dwnd = df_window_create(TEXTBOX, NULL, df_window_client_left(hwnd), df_window_client_top(hwnd) + y, df_min(ThisHelp->hheight, MAXHEIGHT) + 3,
                                ThisHelp->hwidth + 2, NULL, wnd, NULL, HASBORDER | NOCLIP | SAVESELF);
        if (dwnd != NULL) {
            /* ----- read the help text ------- */
            df_help_seek_line(ThisHelp->hptr, ThisHelp->bit);
            while (true) {
                if ((hline = df_help_get_line()) == NULL)
                    break;
                if (*hline == '<')
                    break;
                hline[strlen(hline) - 1] = '\0';
                df_msg_send(dwnd, ADDTEXT, (PARAM)hline, 0);
            }
            df_msg_send(dwnd, SHOW_WINDOW, 0, 0);
            df_msg_send(NULL, WAITMOUSE, 0, 0);
            df_msg_send(dwnd, CLOSE_WINDOW, 0, 0);
        }
    }
    ThisHelp = HoldThisHelp;
}

/* ------ compare help names with wild cards ----- */
static bool wildcmp(char *s1, char *s2) {
    while (*s1 || *s2) {
        if (tolower(*s1) != tolower(*s2))
            if (*s1 != '?' && *s2 != '?')
                return true;
        s1++, s2++;
    }
    return false;
}

/* --- ThisHelp = the help window matching specified name --- */
static struct helps *FindHelp(char *Help) {
    int i;
    struct helps *thishelp = NULL;
    for (i = 0; i < HelpCount; i++) {
        if (wildcmp(Help, (FirstHelp + i)->hname) == false) {
            thishelp = FirstHelp + i;
            break;
        }
    }
    return thishelp;
}

char *df_help_comment(char *Help) {
    if ((ThisHelp = FindHelp(StripTildes(Help))) != NULL)
        return ThisHelp->comment;
    return NULL;
}

static int OverLap(int a, int b) {
    int ov = a - b;
    if (ov < 0)
        ov = 0;
    return ov;
}

/* ----- compute the best location for a help dialogbox ----- */
static void BestFit(WINDOW wnd, DIALOGWINDOW *dwnd) {
    int above, below, right, left;
    if (df_window_class(wnd) == MENUBAR || df_window_class(wnd) == APPLICATION) {
        dwnd->x = dwnd->y = -1;
        return;
    }
    /* --- compute above overlap ---- */
    above = OverLap(dwnd->h, df_window_top(wnd));
    /* --- compute below overlap ---- */
    below = OverLap(df_window_bottom(wnd), df_screen_get_height() - dwnd->h);
    /* --- compute right overlap ---- */
    right = OverLap(df_window_right(wnd), df_screen_get_width() - dwnd->w);
    /* --- compute left  overlap ---- */
    left = OverLap(dwnd->w, df_window_left(wnd));

    if (above < below)
        dwnd->y = df_max(0, df_window_top(wnd) - dwnd->h - 2);
    else
        dwnd->y = df_min(df_screen_get_height() - dwnd->h, df_window_bottom(wnd) + 2);
    if (right < left)
        dwnd->x = df_min(df_window_right(wnd) + 2, df_screen_get_width() - dwnd->w);
    else
        dwnd->x = df_max(0, df_window_left(wnd) - dwnd->w - 2);

    if (dwnd->x == df_window_right(wnd) + 2 || dwnd->x == df_window_left(wnd) - dwnd->w - 2)
        dwnd->y = -1;
    if (dwnd->y == df_window_top(wnd) - dwnd->h - 2 || dwnd->y == df_window_bottom(wnd) + 2)
        dwnd->x = -1;
}

char **df_class_names(void) {
    return class_names;
}
