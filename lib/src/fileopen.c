/* ----------- fileopen.c ------------- */
/* Modern File Open / Save As dialogs.

   The dialog keeps its own current directory (fd.curdir) instead of
   chdir()'ing the process, accepts typed paths in the "Look in" box,
   and returns a full normalized path in the caller's buffer. The
   DBOX/CTLWINDOW resources are built at runtime so the dialog can
   size itself to the screen. */

#include "dflat.h"
#include <sys/stat.h>
#include <string.h>

BOOL BuildFileList(WINDOW, const char *, const char *);
void BuildDirectoryList(WINDOW, const char *);
void BuildPathDisplay(WINDOW, const char *);

/* -------- dialog state (modal: one instance at a time) -------- */
static struct {
    char curdir[MAXPATH+1];    /* dialog-local current directory */
    char pattern[MAXFILE+1];   /* active file-name filter spec */
    char suggest[MAXFILE+1];   /* prefilled file name (save mode) */
    const char *title;         /* dialog title override */
    const char **filters;      /* "Files of type" items, NULL -> "*.*" */
    BOOL saveMode;
    BOOL filtersLoaded;
    BOOL nameInit;
    char result[MAXPATH+1];
    BOOL haveResult;
    DBOX db;
    CTLWINDOW ctl[16];
} fd;

static BOOL DirExists(const char *path)
{
    struct stat st;
    return path != NULL && *path != '\0' &&
           stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* -------- runtime dialog resource -------- */

#define FDCTL(cls, txt, MX, MY, hh, ww, cmd) do {          \
    ct = &fd.ctl[i++];                                     \
    memset(ct, 0, sizeof *ct);                             \
    ct->dwnd.x = (MX); ct->dwnd.y = (MY);                  \
    ct->dwnd.h = (hh); ct->dwnd.w = (ww);                  \
    ct->Class = (cls);                                     \
    ct->itext = (char *)(txt);                             \
    ct->command = (cmd);                                   \
    ct->help = (char *)#cmd;                               \
    ct->isetting = ((cls) == BUTTON ? ON : OFF);           \
} while (0)

static void BuildDlgBox(void)
{
    int w = SCREENWIDTH - 4;
    int h = SCREENHEIGHT - 2;
    int cw, ch, listH;
    int ex, ew, px, pw, fx, fw, dx, dw, by;
    int bx, okw, ckw, helpw, cx2, cw2;
    int i = 0;
    CTLWINDOW *ct;
    const int M = 2;            /* left margin column */
    int RB;                     /* right margin bound */

    if (w > 76) w = 76;
    if (w < 64) w = 64;
    if (h > 23) h = 23;
    if (h < 16) h = 16;
    cw = w - 2;                 /* approx client width  (HASBORDER) */
    ch = h - 2;
    RB = cw - 2;                /* keep a margin on the right edge too */
    /* rows: top pad, name label, name box, look-in row, filter label,
       combo, pad, list labels, lists, pad, buttons, bottom pad
       = 11 fixed rows; the lists take the rest */
    listH = ch - 11;
    if (listH < 4) listH = 4;

    ex = M;                     /* name edit box: full width */
    ew = RB - M;
    px = M + 10;                /* look-in box after its inline label */
    pw = RB - px;
    fx = M;                     /* files list */
    fw = (RB - M - 4) * 55 / 100;
    dx = fx + fw + 4;           /* directories list */
    dw = RB - dx;
    by = 9 + listH;             /* button row (one pad row above) */

    /* right-aligned button cluster: OK / Cancel / Help */
    okw = 10; ckw = 10; helpw = 8;
    bx = RB - (okw + 2 + ckw + 2 + helpw);

    /* filter combo spans the full content width */
    cx2 = M;
    cw2 = RB - M;

    memset(&fd.db, 0, sizeof fd.db);
    memset(fd.ctl, 0, sizeof fd.ctl);
    fd.db.HelpName = fd.saveMode ? "SaveAs" : "FileOpen";
    fd.db.dwnd.title = (char *)(fd.title != NULL ? fd.title :
                                 (fd.saveMode ? "Save As" : "Open File"));
    fd.db.dwnd.x = -1;
    fd.db.dwnd.y = -1;
    fd.db.dwnd.h = h;
    fd.db.dwnd.w = w;
    fd.db.ctl = fd.ctl;

    /* name row: label above a full-width edit box */
    FDCTL(TEXT,    "~Name:",      M, 1, 1, 8, ID_FILENAME);
    FDCTL(EDITBOX, NULL,          ex, 2, 1, ew, ID_FILENAME);
    /* directory row: inline label + edit box */
    FDCTL(TEXT,    "~Look in:",    M, 3, 1, 9, ID_PATH);
    FDCTL(EDITBOX, NULL,          px, 3, 1, pw, ID_PATH);
    /* file type filter */
    FDCTL(TEXT,    "Files of ~type:", M, 4, 1, 15, ID_FILETYPE);
    FDCTL(COMBOBOX, NULL,         cx2, 5, 1, cw2, ID_FILETYPE);
    /* list labels (row 7; row 6 is padding) */
    FDCTL(TEXT,    "F~iles:",      fx, 7, 1, 8, ID_FILES);
    FDCTL(TEXT,    "~Directories:", dx, 7, 1, dw < 13 ? dw : 13,
          ID_DIRECTORY);
    /* the two lists (rows 8..7+listH; next row is padding) */
    FDCTL(LISTBOX, NULL,          fx, 8, listH, fw, ID_FILES);
    FDCTL(LISTBOX, NULL,          dx, 8, listH, dw, ID_DIRECTORY);
    /* buttons on the bottom row */
    FDCTL(BUTTON,  fd.saveMode ? "  ~Save  " : "  ~Open  ",
          bx, by, 1, okw, ID_OK);
    FDCTL(BUTTON,  " ~Cancel ",    bx + okw + 2, by, 1, ckw, ID_CANCEL);
    FDCTL(BUTTON,  "  ~Help  ",    bx + okw + 2 + ckw + 2, by, 1,
          helpw, ID_HELP);
    /* Class == 0 sentinel (fd.ctl was memset) */
}

/* -------- helpers -------- */

/* modal error popup owned by the dialog (centers on it) */
static void DlgError(WINDOW wnd, const char *msg)
{
    GenericMessage(wnd, "Error", (char *) msg, 1, ErrorBoxProc,
                   Ok, NULL, ID_OK, 0, TRUE);
}

static void RefocusControl(WINDOW wnd, int cmd)
{
    WINDOW cwnd = ControlWindow(wnd->extension, cmd);
    if (cwnd != NULL)
        SendMessage(cwnd, SETFOCUS, TRUE, 0);
}

static void SyncFileName(WINDOW wnd)
{
    WINDOW lwnd = ControlWindow(wnd->extension, ID_FILES);
    char nm[MAXFILE+1];
    int sel;
    if (lwnd == NULL)
        return;
    sel = SendMessage(lwnd, LB_CURRENTSELECTION, 0, 0);
    if (sel < 0)
        return;
    nm[0] = '\0';
    SendMessage(lwnd, LB_GETTEXT, (PARAM)nm, sel);
    PutItemText(wnd, ID_FILENAME, nm);
}

static void LoadFilters(WINDOW wnd)
{
    static const char *deflt[] = { "*.*", NULL };
    int i;
    if (fd.filters == NULL)
        fd.filters = deflt;
    for (i = 0; fd.filters[i] != NULL; i++)
        PutComboListText(wnd, ID_FILETYPE, (char *) fd.filters[i]);
    PutItemText(wnd, ID_FILETYPE, fd.pattern);
}

static void TrimSpaces(char *s)
{
    char *e;
    while (*s == ' ' || *s == '\t')
        memmove(s, s+1, strlen(s));
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t'))
        *--e = '\0';
}

static void InitDlgBox(WINDOW wnd)
{
    char cur[MAXFILE+1];

    if (!fd.filtersLoaded) {
        LoadFilters(wnd);
        fd.filtersLoaded = TRUE;
    }
    if (!BuildFileList(wnd, fd.curdir, fd.pattern))
        DlgError(wnd, "Cannot open directory");
    BuildDirectoryList(wnd, fd.curdir);
    BuildPathDisplay(wnd, fd.curdir);

    if (!fd.nameInit) {
        fd.nameInit = TRUE;
        if (fd.suggest[0] != '\0')
            PutItemText(wnd, ID_FILENAME, fd.suggest);
    }
    /* fill the name box from the selection only while it is empty —
       a typed or suggested name survives directory changes */
    cur[0] = '\0';
    GetItemText(wnd, ID_FILENAME, cur, MAXFILE);
    if (!*cur)
        SyncFileName(wnd);
}

/* "Files of type" changed (dropdown pick or Enter in the box) */
static BOOL ApplyFilter(WINDOW wnd)
{
    char pat[MAXFILE+1];
    GetItemText(wnd, ID_FILETYPE, pat, MAXFILE);
    TrimSpaces(pat);
    if (!*pat)
        strcpy(pat, "*.*");
    if (strcmp(pat, fd.pattern) != 0) {
        strncpy(fd.pattern, pat, sizeof fd.pattern - 1);
        fd.pattern[sizeof fd.pattern - 1] = '\0';
        InitDlgBox(wnd);
    }
    return TRUE;
}

/* Enter in the "Look in" box: resolve the typed path */
static BOOL PathBoxEnter(WINDOW wnd)
{
    char ptext[MAXPATH+1];
    char nd[MAXPATH+1];

    GetItemText(wnd, ID_PATH, ptext, MAXPATH);
    if (!*ptext) {
        DlgError(wnd, "Enter a directory path");
        return TRUE;
    }
    if (!ResolveTypedPath(fd.curdir, ptext, nd, sizeof nd) ||
        !DirExists(nd)) {
        DlgError(wnd, "Directory not found");
        return TRUE;
    }
    snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
    InitDlgBox(wnd);
    RefocusControl(wnd, ID_FILES);
    return TRUE;
}

/* directory list selection ("..", "/", "X:", or a subdirectory) */
static void ChooseDirectory(WINDOW wnd)
{
    WINDOW lwnd = ControlWindow(wnd->extension, ID_DIRECTORY);
    char dd[MAXPATH+1];
    char nd[MAXPATH+1];
    int sel;

    if (lwnd == NULL)
        return;
    sel = SendMessage(lwnd, LB_CURRENTSELECTION, 0, 0);
    if (sel < 0)
        return;
    dd[0] = '\0';
    SendMessage(lwnd, LB_GETTEXT, (PARAM)dd, sel);
    if (ResolveTypedPath(fd.curdir, dd, nd, sizeof nd) && DirExists(nd)) {
        snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
        InitDlgBox(wnd);
    } else {
        DlgError(wnd, "Cannot open directory");
    }
}

/* name box contains a path: navigate into it, or split it into
   directory + base name (two-step: dir first, confirm second) */
static BOOL AcceptPathedName(WINDOW wnd, const char *text)
{
    const char *last = strrchr(text, '/');
    const char *bslash = strrchr(text, '\\');
    char dirpart[MAXPATH+1];
    char base[MAXFILE+1];
    char nd[MAXPATH+1];
    size_t dl;

    if (bslash != NULL && (last == NULL || bslash > last))
        last = bslash;

    if (last == NULL) {
        /* "." or ".." — plain directory navigation */
        if (ResolveTypedPath(fd.curdir, text, nd, sizeof nd) &&
            DirExists(nd)) {
            snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
            InitDlgBox(wnd);
            RefocusControl(wnd, ID_FILES);
        } else {
            DlgError(wnd, "Directory not found");
        }
        return TRUE;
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
        if (ResolveTypedPath(fd.curdir, text, nd, sizeof nd) &&
            DirExists(nd)) {
            snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
            InitDlgBox(wnd);
            RefocusControl(wnd, ID_FILES);
        } else {
            DlgError(wnd, "Directory not found");
        }
        return TRUE;
    }

    if (strpbrk(base, "*?") != NULL) {
        DlgError(wnd, "Wildcards are not allowed in a file name");
        return TRUE;
    }

    /* change to the typed directory and leave the base name in the
       box — the user confirms with a second Enter/OK */
    if (!ResolveTypedPath(fd.curdir, dirpart, nd, sizeof nd) ||
        !DirExists(nd)) {
        DlgError(wnd, "Directory not found");
        return TRUE;
    }
    snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
    PutItemText(wnd, ID_FILENAME, base);
    InitDlgBox(wnd);
    RefocusControl(wnd, ID_FILENAME);
    return TRUE;
}

/* OK / file-list choose: resolve the name box into a full path.
   Returns TRUE when the dialog must stay open (navigation, error,
   overwrite declined); FALSE lets the ID_OK command complete. */
static BOOL AcceptName(WINDOW wnd)
{
    char text[MAXPATH+1];
    char full[MAXPATH+1];
    struct stat st;

    GetItemText(wnd, ID_FILENAME, text, MAXPATH);
    if (!*text) {
        DlgError(wnd, "Enter a file name");
        RefocusControl(wnd, ID_FILENAME);
        return TRUE;
    }

    if (!strcmp(text, ".") || !strcmp(text, "..") ||
        strchr(text, '/') != NULL || strchr(text, '\\') != NULL)
        return AcceptPathedName(wnd, text);

    if (strpbrk(text, "*?") != NULL) {
        DlgError(wnd, "Wildcards are not allowed in a file name");
        return TRUE;
    }

    JoinPath(full, sizeof full, fd.curdir, text);
    NormalizePath(full);
    if (stat(full, &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            /* directories are navigated into, not accepted */
            snprintf(fd.curdir, sizeof fd.curdir, "%s", full);
            InitDlgBox(wnd);
            RefocusControl(wnd, ID_FILES);
            return TRUE;
        }
        if (fd.saveMode &&
            !YesNoBox("File already exists.\nOverwrite it?")) {
            RefocusControl(wnd, ID_FILENAME);
            return TRUE;
        }
    }
    snprintf(fd.result, sizeof fd.result, "%s", full);
    fd.haveResult = TRUE;
    return FALSE;
}

/* -------- dialog box message processor -------- */
static BOOL FileDlgCommand(WINDOW wnd, int cmd, int p2)
{
    switch (cmd) {
        case ID_OK:
            if (p2 == 0) {
                /* Enter in the path or filter box navigates/filters
                   instead of accepting */
                CTLWINDOW *fct = inFocus != NULL ?
                    WindowControl(wnd->extension, inFocus) : NULL;
                if (fct != NULL && fct->command == ID_PATH) {
                    PathBoxEnter(wnd);
                    return TRUE;
                }
                if (fct != NULL && fct->command == ID_FILETYPE) {
                    ApplyFilter(wnd);
                    RefocusControl(wnd, ID_FILES);
                    return TRUE;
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
                    SendMessage(wnd, COMMAND, ID_OK, 0);
                    break;
                default:
                    break;
            }
            return TRUE;
        case ID_DIRECTORY:
            if (p2 == LB_CHOOSE)
                ChooseDirectory(wnd);
            return TRUE;
        case ID_FILETYPE:
            if (p2 == LB_CHOOSE) {
                ApplyFilter(wnd);
                RefocusControl(wnd, ID_FILES);
            }
            return TRUE;
        default:
            break;
    }
    return FALSE;
}

static int DlgFnOpen(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg) {
        case INITIATE_DIALOG:
            InitDlgBox(wnd);
            break;
        case COMMAND:
            if (FileDlgCommand(wnd, (int)p1, (int)p2))
                return TRUE;
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

/* -------- public API -------- */

BOOL FileDialogBox(const FILEDLGOPTS *o)
{
    char dirpart[MAXPATH+1];
    const char *pattern;
    char cwd[MAXPATH+1];
    BOOL rtn;

    memset(&fd, 0, sizeof fd);
    fd.saveMode = o->SaveMode;
    fd.filters = o->Filters;
    fd.title = o->Title;

    /* initial directory + file filter from FileSpec */
    if (o->FileSpec != NULL && *o->FileSpec != '\0')
        split_spec(o->FileSpec, dirpart, sizeof dirpart, &pattern);
    else {
        snprintf(dirpart, sizeof dirpart, ".");
        pattern = "*.*";
    }
    if (pattern == NULL || !*pattern || !strcmp(pattern, "."))
        pattern = "*.*";
    strncpy(fd.pattern, pattern, sizeof fd.pattern - 1);
    fd.pattern[sizeof fd.pattern - 1] = '\0';

    getcwd(cwd, sizeof cwd);
    NormalizePath(cwd);

    if (strcmp(dirpart, ".") != 0) {
        /* FileSpec carried a directory: start there */
        char nd[MAXPATH+1];
        if (ResolveTypedPath(cwd, dirpart, nd, sizeof nd) &&
            DirExists(nd))
            snprintf(fd.curdir, sizeof fd.curdir, "%s", nd);
        else
            snprintf(fd.curdir, sizeof fd.curdir, "%s", cwd);
    } else if (o->Suggest != NULL) {
        /* Suggest may carry a directory ("dir/name.txt") */
        char sd[MAXPATH+1];
        const char *sp;
        char nd[MAXPATH+1];
        split_spec(o->Suggest, sd, sizeof sd, &sp);
        if (strcmp(sd, ".") != 0 &&
            ResolveTypedPath(cwd, sd, nd, sizeof nd) && DirExists(nd))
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
    rtn = DialogBox(NULL, &fd.db, TRUE, DlgFnOpen);
    if (rtn && o->Result != NULL && o->ResultLen > 0) {
        strncpy(o->Result, fd.result, o->ResultLen - 1);
        o->Result[o->ResultLen - 1] = '\0';
    }
    return rtn;
}

/*
 * Dialog Box to select a file to open.
 * Fname receives the full normalized path; the process working
 * directory is left unchanged.
 */
BOOL OpenFileDialogBox(char *Fspec, char *Fname)
{
    FILEDLGOPTS o;
    memset(&o, 0, sizeof o);
    o.FileSpec = Fspec;
    o.Result = Fname;
    o.ResultLen = MAXPATH;
    return FileDialogBox(&o);
}

/*
 * Dialog Box to select a file to save as.
 * Fspec was the name-box initializer and Sspec the list filter in
 * the old API; with no name box the filter is all that remains.
 */
BOOL SaveAsDialogBox(char *Fspec, char *Sspec, char *Fname)
{
    FILEDLGOPTS o;
    memset(&o, 0, sizeof o);
    o.FileSpec = Sspec != NULL ? Sspec : Fspec;
    o.SaveMode = TRUE;
    o.Result = Fname;
    o.ResultLen = MAXPATH;
    return FileDialogBox(&o);
}
