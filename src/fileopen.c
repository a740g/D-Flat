/* ----------- fileopen.c ------------- */
/* Modern File Open / Save As dialogs.

   The dialog keeps its own current directory (fd.curdir) instead of
   chdir()'ing the process, accepts typed paths in the "Look in" box,
   and returns a full normalized path in the caller's buffer. The
   DBOX/CTLWINDOW resources are built at runtime so the dialog can
   size itself to the screen. */

#include "dflat.h"
#include <string.h>
#include <sys/stat.h>

bool df_path_build_file_list(WINDOW, const char *, const char *);
void df_path_build_dir_list(WINDOW, const char *);
void df_path_build_display(WINDOW, const char *);

/* -------- dialog state (modal: one instance at a time) -------- */
static struct {
    char curdir[MAXPATH + 1];  /* dialog-local current directory */
    char pattern[MAXFILE + 1]; /* active file-name filter spec */
    char suggest[MAXFILE + 1]; /* prefilled file name (save mode) */
    const char *title;         /* dialog title override */
    const char **filters;      /* "Files of type" items, NULL -> "*.*" */
    bool saveMode;
    bool filtersLoaded;
    bool nameInit;
    char result[MAXPATH + 1];
    bool haveResult;
    DBOX db;
    CTLWINDOW ctl[16];
} fd;

static bool DirExists(const char *path) {
    struct stat st;
    return path != NULL && *path != '\0' && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* -------- runtime dialog resource -------- */

#define FDCTL(cls, txt, MX, MY, hh, ww, cmd)                                                                                                                   \
    do {                                                                                                                                                       \
        ct = &fd.ctl[i++];                                                                                                                                     \
        memset(ct, 0, sizeof *ct);                                                                                                                             \
        ct->dwnd.x = (MX);                                                                                                                                     \
        ct->dwnd.y = (MY);                                                                                                                                     \
        ct->dwnd.h = (hh);                                                                                                                                     \
        ct->dwnd.w = (ww);                                                                                                                                     \
        ct->Class = (cls);                                                                                                                                     \
        ct->itext = (char *)(txt);                                                                                                                             \
        ct->command = (cmd);                                                                                                                                   \
        ct->help = (char *)#cmd;                                                                                                                               \
        ct->isetting = ((cls) == BUTTON ? ON : OFF);                                                                                                           \
    } while (0)

static void BuildDlgBox(void) {
    const int w = 78;
    const int h = 23;
    int cw, ch, listH;
    int ex, ew, px, pw, fx, fw, dx, dw, by;
    int bx, okw, ckw, helpw, cx2, cw2;
    int i = 0;
    CTLWINDOW *ct;
    const int M = 2; /* left margin column */
    int RB;          /* right margin bound */

    cw = w - 2; /* approx client width  (HASBORDER) */
    ch = h - 2;
    RB = cw - 2; /* keep a margin on the right edge too */
    /* rows: top pad, name label, name box, look-in row, filter label,
       combo, pad, list labels, lists, pad, buttons, bottom pad
       = 11 fixed rows; the lists take the rest */
    listH = ch - 11;
    if (listH < 4)
        listH = 4;

    ex = M + 15; /* name edit box: full width */
    ew = RB - ex;
    px = M + 15; /* look-in box after its inline label */
    pw = RB - px;
    fx = M; /* files list */
    fw = 35;
    dx = fx + fw + 2; /* directories list */
    dw = 35;
    by = 9 + listH; /* button row (one pad row above) */

    /* right-aligned button cluster: OK / Cancel / Help */
    okw = 8;
    ckw = 8;
    helpw = 8;
    bx = RB - (okw + 2 + ckw + 2 + helpw);

    /* filter combo spans the full content width */
    cx2 = M + 15;
    cw2 = RB - cx2 - 1;

    memset(&fd.db, 0, sizeof fd.db);
    memset(fd.ctl, 0, sizeof fd.ctl);
    fd.db.HelpName = fd.saveMode ? "SaveAs" : "FileOpen";
    fd.db.dwnd.title = (char *)(fd.title != NULL ? fd.title : (fd.saveMode ? "Save As" : "Open File"));
    fd.db.dwnd.x = -1;
    fd.db.dwnd.y = -1;
    fd.db.dwnd.h = h;
    fd.db.dwnd.w = w;
    fd.db.ctl = fd.ctl;

    /* name row: label above a full-width edit box */
    FDCTL(TEXT, "~Name:", M, 1, 1, 8, ID_FILENAME);
    FDCTL(EDITBOX, NULL, ex, 1, 1, ew, ID_FILENAME);
    /* directory row: inline label + edit box */
    FDCTL(TEXT, "~Look in:", M, 3, 1, 9, ID_PATH);
    FDCTL(EDITBOX, NULL, px, 3, 1, pw, ID_PATH);
    /* file type filter */
    FDCTL(TEXT, "Files of ~type:", M, 5, 1, 15, ID_FILETYPE);
    FDCTL(COMBOBOX, NULL, cx2, 5, 1, cw2, ID_FILETYPE);
    /* list labels (row 7; row 6 is padding) */
    FDCTL(TEXT, "F~iles:", fx, 7, 1, 8, ID_FILES);
    FDCTL(TEXT, "~Directories:", dx, 7, 1, dw < 13 ? dw : 13, ID_DIRECTORY);
    /* the two lists (rows 8..7+listH; next row is padding) */
    FDCTL(LISTBOX, NULL, fx, 8, listH, fw, ID_FILES);
    FDCTL(LISTBOX, NULL, dx, 8, listH, dw, ID_DIRECTORY);
    /* buttons on the bottom row */
    FDCTL(BUTTON, fd.saveMode ? "  ~Save  " : "  ~Open  ", bx, by, 1, okw, ID_OK);
    FDCTL(BUTTON, " ~Cancel ", bx + okw + 2, by, 1, ckw, ID_CANCEL);
    FDCTL(BUTTON, "  ~Help  ", bx + okw + 2 + ckw + 2, by, 1, helpw, ID_HELP);
    /* Class == 0 sentinel (fd.ctl was memset) */
}

/* -------- helpers -------- */

/* modal error popup owned by the dialog (centers on it) */
static void DlgError(WINDOW wnd, const char *msg) {
    df_msgbox_generic(wnd, "Error", (char *)msg, 1, df_msgbox_error_proc, Ok, NULL, ID_OK, 0, true);
}

static void RefocusControl(WINDOW wnd, int cmd) {
    WINDOW cwnd = df_dial_control_window(wnd->extension, cmd);
    if (cwnd != NULL)
        df_msg_send(cwnd, SETFOCUS, true, 0);
}

static void SyncFileName(WINDOW wnd) {
    WINDOW lwnd = df_dial_control_window(wnd->extension, ID_FILES);
    char nm[MAXFILE + 1];
    int sel;
    if (lwnd == NULL)
        return;
    sel = df_msg_send(lwnd, LB_CURRENTSELECTION, 0, 0);
    if (sel < 0)
        return;
    nm[0] = '\0';
    df_msg_send(lwnd, LB_GETTEXT, (PARAM)nm, sel);
    df_dial_put_text(wnd, ID_FILENAME, nm);
}

static void LoadFilters(WINDOW wnd) {
    static const char *deflt[] = {"*.*", NULL};
    int i;
    if (fd.filters == NULL)
        fd.filters = deflt;
    for (i = 0; fd.filters[i] != NULL; i++)
        df_combobox_put_list_text(wnd, ID_FILETYPE, (char *)fd.filters[i]);
    df_dial_put_text(wnd, ID_FILETYPE, fd.pattern);
}

static void TrimSpaces(char *s) {
    char *e;
    while (*s == ' ' || *s == '\t')
        memmove(s, s + 1, strlen(s));
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t'))
        *--e = '\0';
}

static void InitDlgBox(WINDOW wnd) {
    char cur[MAXFILE + 1];

    if (!fd.filtersLoaded) {
        LoadFilters(wnd);
        fd.filtersLoaded = true;
    }
    if (!df_path_build_file_list(wnd, fd.curdir, fd.pattern))
        DlgError(wnd, "Cannot open directory");
    df_path_build_dir_list(wnd, fd.curdir);
    df_path_build_display(wnd, fd.curdir);

    if (!fd.nameInit) {
        fd.nameInit = true;
        if (fd.suggest[0] != '\0')
            df_dial_put_text(wnd, ID_FILENAME, fd.suggest);
    }
    /* fill the name box from the selection only while it is empty —
       a typed or suggested name survives directory changes */
    cur[0] = '\0';
    df_dial_get_text(wnd, ID_FILENAME, cur, MAXFILE);
    if (!*cur)
        SyncFileName(wnd);
}

/* "Files of type" changed (dropdown pick or Enter in the box) */
static bool ApplyFilter(WINDOW wnd) {
    char pat[MAXFILE + 1];
    df_dial_get_text(wnd, ID_FILETYPE, pat, MAXFILE);
    TrimSpaces(pat);
    if (!*pat)
        strcpy(pat, "*.*");
    if (strcmp(pat, fd.pattern) != 0) {
        strncpy(fd.pattern, pat, sizeof fd.pattern - 1);
        fd.pattern[sizeof fd.pattern - 1] = '\0';
        InitDlgBox(wnd);
    }
    return true;
}

/* Enter in the "Look in" box: resolve the typed path */
static bool PathBoxEnter(WINDOW wnd) {
    char ptext[MAXPATH + 1];
    char nd[MAXPATH + 1];

    df_dial_get_text(wnd, ID_PATH, ptext, MAXPATH);
    if (!*ptext) {
        DlgError(wnd, "Enter a directory path");
        return true;
    }
    if (!df_path_resolve(fd.curdir, ptext, nd, sizeof nd) || !DirExists(nd)) {
        DlgError(wnd, "Directory not found");
        return true;
    }
    snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
    InitDlgBox(wnd);
    RefocusControl(wnd, ID_FILES);
    return true;
}

/* directory list selection ("..", "/", "X:", or a subdirectory) */
static void ChooseDirectory(WINDOW wnd) {
    WINDOW lwnd = df_dial_control_window(wnd->extension, ID_DIRECTORY);
    char dd[MAXPATH + 1];
    char nd[MAXPATH + 1];
    int sel;

    if (lwnd == NULL)
        return;
    sel = df_msg_send(lwnd, LB_CURRENTSELECTION, 0, 0);
    if (sel < 0)
        return;
    dd[0] = '\0';
    df_msg_send(lwnd, LB_GETTEXT, (PARAM)dd, sel);
    if (df_path_resolve(fd.curdir, dd, nd, sizeof nd) && DirExists(nd)) {
        snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
        InitDlgBox(wnd);
    } else {
        DlgError(wnd, "Cannot open directory");
    }
}

/* name box contains a path: navigate into it, or split it into
   directory + base name (two-step: dir first, confirm second) */
static bool AcceptPathedName(WINDOW wnd, const char *text) {
    const char *last = strrchr(text, '/');
    const char *bslash = strrchr(text, '\\');
    char dirpart[MAXPATH + 1];
    char base[MAXFILE + 1];
    char nd[MAXPATH + 1];
    size_t dl;

    if (bslash != NULL && (last == NULL || bslash > last))
        last = bslash;

    if (last == NULL) {
        /* "." or ".." — plain directory navigation */
        if (df_path_resolve(fd.curdir, text, nd, sizeof nd) && DirExists(nd)) {
            snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
            InitDlgBox(wnd);
            RefocusControl(wnd, ID_FILES);
        } else {
            DlgError(wnd, "Directory not found");
        }
        return true;
    }

    dl = (size_t)(last - text);
    if (dl == 0) {
        /* "/name" or "\name": the separator itself is the dir */
        dirpart[0] = *last;
        dirpart[1] = '\0';
    } else {
        if (dl >= sizeof dirpart)
            dl = sizeof dirpart - 1;
        memcpy(dirpart, text, dl);
        dirpart[dl] = '\0';
    }
    snprintf(base, sizeof base, "%s", last + 1);

    if (!*base) {
        /* trailing separator: pure directory navigation */
        if (df_path_resolve(fd.curdir, text, nd, sizeof nd) && DirExists(nd)) {
            snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
            InitDlgBox(wnd);
            RefocusControl(wnd, ID_FILES);
        } else {
            DlgError(wnd, "Directory not found");
        }
        return true;
    }

    if (strpbrk(base, "*?") != NULL) {
        DlgError(wnd, "Wildcards are not allowed in a file name");
        return true;
    }

    /* change to the typed directory and leave the base name in the
       box — the user confirms with a second Enter/OK */
    if (!df_path_resolve(fd.curdir, dirpart, nd, sizeof nd) || !DirExists(nd)) {
        DlgError(wnd, "Directory not found");
        return true;
    }
    snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
    df_dial_put_text(wnd, ID_FILENAME, base);
    InitDlgBox(wnd);
    RefocusControl(wnd, ID_FILENAME);
    return true;
}

/* OK / file-list choose: resolve the name box into a full path.
   Returns true when the dialog must stay open (navigation, error,
   overwrite declined); false lets the ID_OK command complete. */
static bool AcceptName(WINDOW wnd) {
    char text[MAXPATH + 1];
    char full[MAXPATH + 1];
    struct stat st;

    df_dial_get_text(wnd, ID_FILENAME, text, MAXPATH);
    if (!*text) {
        DlgError(wnd, "Enter a file name");
        RefocusControl(wnd, ID_FILENAME);
        return true;
    }

    if (!strcmp(text, ".") || !strcmp(text, "..") || strchr(text, '/') != NULL || strchr(text, '\\') != NULL)
        return AcceptPathedName(wnd, text);

    if (strpbrk(text, "*?") != NULL) {
        DlgError(wnd, "Wildcards are not allowed in a file name");
        return true;
    }

    df_path_join(full, sizeof full, fd.curdir, text);
    df_path_normalize(full);
    if (stat(full, &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            /* directories are navigated into, not accepted */
            snprintf(fd.curdir, sizeof fd.curdir, "%s", full);
            InitDlgBox(wnd);
            RefocusControl(wnd, ID_FILES);
            return true;
        }
        if (fd.saveMode && !df_msgbox_yes_no("File already exists.\nOverwrite it?")) {
            RefocusControl(wnd, ID_FILENAME);
            return true;
        }
    }
    snprintf(fd.result, sizeof fd.result, "%s", full);
    fd.haveResult = true;
    return false;
}

/* -------- dialog box message processor -------- */
static bool FileDlgCommand(WINDOW wnd, int cmd, int p2) {
    switch (cmd) {
    case ID_OK:
        if (p2 == 0) {
            /* Enter in the path or filter box navigates/filters
               instead of accepting */
            CTLWINDOW *fct = df_window_state()->focus != NULL ? df_dial_window_control(wnd->extension, df_window_state()->focus) : NULL;
            if (fct != NULL && fct->command == ID_PATH) {
                PathBoxEnter(wnd);
                return true;
            }
            if (fct != NULL && fct->command == ID_FILETYPE) {
                ApplyFilter(wnd);
                RefocusControl(wnd, ID_FILES);
                return true;
            }
            return AcceptName(wnd);
        }
        break;
    case ID_FILES:
        switch (p2) {
        case ENTERFOCUS:
        case LB_SELECTION:
        case LB_CHILDSELECTION:
            SyncFileName(wnd);
            break;
        case LB_CHOOSE:
            SyncFileName(wnd);
            df_msg_send(wnd, COMMAND, ID_OK, 0);
            break;
        default:
            break;
        }
        return true;
    case ID_DIRECTORY:
        if (p2 == LB_CHOOSE)
            ChooseDirectory(wnd);
        return true;
    case ID_FILETYPE:
        if (p2 == LB_CHOOSE) {
            ApplyFilter(wnd);
            RefocusControl(wnd, ID_FILES);
        }
        return true;
    default:
        break;
    }
    return false;
}

static int DlgFnOpen(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    switch (msg) {
    case INITIATE_DIALOG:
        InitDlgBox(wnd);
        break;
    case COMMAND:
        if (FileDlgCommand(wnd, (int)p1, (int)p2))
            return true;
        break;
    default:
        break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

/* -------- public API -------- */

bool df_file_dialog(const FILEDLGOPTS *o) {
    char dirpart[MAXPATH + 1];
    const char *pattern;
    char cwd[MAXPATH + 1];
    bool rtn;

    memset(&fd, 0, sizeof fd);
    fd.saveMode = o->SaveMode;
    fd.filters = o->Filters;
    fd.title = o->Title;

    /* initial directory + file filter from FileSpec */
    if (o->FileSpec != NULL && *o->FileSpec != '\0')
        df_path_split_spec(o->FileSpec, dirpart, sizeof dirpart, &pattern);
    else {
        snprintf(dirpart, sizeof dirpart, ".");
        pattern = "*.*";
    }
    if (pattern == NULL || !*pattern || !strcmp(pattern, "."))
        pattern = "*.*";
    strncpy(fd.pattern, pattern, sizeof fd.pattern - 1);
    fd.pattern[sizeof fd.pattern - 1] = '\0';

    getcwd(cwd, sizeof cwd);
    df_path_normalize(cwd);

    if (strcmp(dirpart, ".") != 0) {
        /* FileSpec carried a directory: start there */
        char nd[MAXPATH + 1];
        if (df_path_resolve(cwd, dirpart, nd, sizeof nd) && DirExists(nd))
            snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
        else
            snprintf(fd.curdir, sizeof fd.curdir, "%s", cwd);
    } else if (o->Suggest != NULL) {
        /* Suggest may carry a directory ("dir/name.txt") */
        char sd[MAXPATH + 1];
        const char *sp;
        char nd[MAXPATH + 1];
        df_path_split_spec(o->Suggest, sd, sizeof sd, &sp);
        if (strcmp(sd, ".") != 0 && df_path_resolve(cwd, sd, nd, sizeof nd) && DirExists(nd))
            snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
        else
            snprintf(fd.curdir, sizeof fd.curdir, "%s", cwd);
        /* prefill the name box with the suggested base name */
        if (sp != NULL && *sp != '\0') {
            strncpy(fd.suggest, sp, sizeof fd.suggest - 1);
            fd.suggest[sizeof fd.suggest - 1] = '\0';
        }
    } else {
        snprintf(fd.curdir, sizeof fd.curdir, "%s", cwd);
    }

    BuildDlgBox();
    rtn = df_dial_dialog(NULL, &fd.db, true, DlgFnOpen);
    if (rtn && o->Result != NULL && o->ResultLen > 0) {
        strncpy(o->Result, fd.result, o->ResultLen - 1);
        o->Result[o->ResultLen - 1] = '\0';
    }
    return rtn;
}
