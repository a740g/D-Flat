/* filedlg_test.c - headless tests for the modernized file dialogs:
   the path helpers (NormalizePath, IsAbsolutePath, JoinPath,
   ResolveTypedPath, split_spec, path_is_root) and the directory
   listing functions (BuildFileList, BuildDirectoryList,
   BuildPathDisplay) against a real temporary directory tree. */
#include "dflat.h"
#include "vga_emu.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#endif

BOOL BuildFileList(WINDOW, const char *, const char *);
void BuildDirectoryList(WINDOW, const char *);
void BuildPathDisplay(WINDOW, const char *);

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

/* expected strings are written with '/'; on Windows they are
   translated to the native separator before comparing */
static void expect_norm(const char *in, const char *want, const char *msg)
{
    char b[MAXPATH+1], w[MAXPATH+1];
#ifdef _WIN32
    char *c;
#endif
    snprintf(b, sizeof b, "%s", in);
    NormalizePath(b);
    snprintf(w, sizeof w, "%s", want);
#ifdef _WIN32
    for (c = w; *c; c++)
        if (*c == '/') *c = '\\';
#endif
    CHECK(strcmp(b, w) == 0, msg);
    if (strcmp(b, w) != 0)
        printf("     got '%s' want '%s'\n", b, w);
}

DIALOGBOX(FileDlgDB)
    DB_TITLE("Test", -1, -1, 16, 60)
    CONTROL(LISTBOX, NULL, 2,  2, 8, 30, ID_FILES)
    CONTROL(LISTBOX, NULL, 34, 2, 8, 24, ID_DIRECTORY)
    CONTROL(EDITBOX, NULL, 2, 11, 1, 50, ID_PATH)
    CONTROL(COMBOBOX, NULL, 2, 13, 1, 30, ID_FILETYPE)
ENDDB

static void pump(int n)
{
    int i;
    for (i = 0; i < n; i++)
        dispatch_message();
}

static WINDOW last_dlg(void)
{
    WINDOW w = FirstWindow(ApplicationWindow), d = NULL;
    while (w != NULL) { d = w; w = NextWindow(w); }
    return d;
}

static void mkfile(const char *path)
{
    FILE *f = fopen(path, "w");
    if (f != NULL) { fputs("x\n", f); fclose(f); }
}

static void mkd(const char *path)
{
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0777);
#endif
}

static int lb_has(WINDOW lwnd, const char *name)
{
    int i;
    for (i = 0; i < lwnd->wlines; i++) {
        char *t = TextLine(lwnd, i);
        char buf[300];
        snprintf(buf, sizeof buf, "%s", t != NULL ? t : "");
        char *nl = strchr(buf, '\n');
        if (nl != NULL) *nl = '\0';
        if (strcmp(buf, name) == 0)
            return 1;
    }
    return 0;
}

static int cellch(int row, int col)
{
    return (int)(vga_read_char((uint16_t)row, (uint16_t)col) & 0xFF);
}

int main(void)
{
    WINDOW app, dlg, lwf, lwd, pw;
    char tmp[MAXPATH+1], cwd[MAXPATH+1], absdir[MAXPATH+1];
    char buf[MAXPATH+1];
    const char *pat;

    if (!vga_init("filedlg_test")) return 1;
    if (!init_messages()) return 1;

    /* ---------- path helper tests ---------- */
    expect_norm("a//b/./c/../d", "a/b/d", "normalize collapses and resolves");
    expect_norm("/a/b/../c/", "/a/c", "normalize absolute + trailing sep");
    expect_norm("a/b/../../c", "c", "normalize relative .. pops");
    expect_norm("../a/./b", "../a/b", "normalize keeps leading ..");
    expect_norm("/..", "/", "normalize .. at root stays root");
    expect_norm("", ".", "normalize empty -> .");
    expect_norm("a/", "a", "normalize strips trailing sep");
    expect_norm("a\\b", "a/b", "backslash is a separator");
#ifdef _WIN32
    expect_norm("c:/a/../b", "C:/b", "normalize drive prefix");
    expect_norm("C:\\\\srv\\share\\dir\\..\\x",
                "C:/srv/share/x", "normalize UNC keeps anchor");
#endif

    CHECK(IsAbsolutePath("/") && IsAbsolutePath("/a/b"),
          "IsAbsolutePath posix roots");
    CHECK(!IsAbsolutePath("a/b") && !IsAbsolutePath("a") &&
          !IsAbsolutePath(""), "IsAbsolutePath relative");
#ifdef _WIN32
    CHECK(IsAbsolutePath("C:\\x") && IsAbsolutePath("C:x") &&
          IsAbsolutePath("C:"), "IsAbsolutePath drive forms");
#endif

    {
        char j[MAXPATH+1];
        JoinPath(j, sizeof j, "/a/b", "c.txt");
        expect_norm(j, "/a/b/c.txt", "JoinPath simple");
        JoinPath(j, sizeof j, "/", "c.txt");
        expect_norm(j, "/c.txt", "JoinPath at root");
        JoinPath(j, sizeof j, "/a/", "c.txt");
        expect_norm(j, "/a/c.txt", "JoinPath no double sep");
        JoinPath(j, sizeof j, "/a", "/abs/c.txt");
        expect_norm(j, "/abs/c.txt", "JoinPath absolute name wins");
    }

    {
        char r[MAXPATH+1];
        CHECK(ResolveTypedPath("/a/b", "../c", r, sizeof r),
              "ResolveTypedPath relative");
        expect_norm(r, "/a/c", "ResolveTypedPath ../c");
        CHECK(ResolveTypedPath("/a/b", "/x/y", r, sizeof r),
              "ResolveTypedPath absolute");
        expect_norm(r, "/x/y", "ResolveTypedPath /x/y");
        CHECK(ResolveTypedPath("/a/b", "c/d", r, sizeof r),
              "ResolveTypedPath subdir");
        expect_norm(r, "/a/b/c/d", "ResolveTypedPath c/d");
        CHECK(ResolveTypedPath("/a", ".", r, sizeof r),
              "ResolveTypedPath .");
        expect_norm(r, "/a", "ResolveTypedPath . result");
        CHECK(ResolveTypedPath("/", "..", r, sizeof r),
              "ResolveTypedPath .. at root");
        expect_norm(r, "/", "ResolveTypedPath .. at root result");
        CHECK(!ResolveTypedPath(NULL, "x", r, sizeof r),
              "ResolveTypedPath NULL curdir rejected");
        CHECK(!ResolveTypedPath("/a", "", r, sizeof r),
              "ResolveTypedPath empty rejected");
    }

    /* split_spec */
    split_spec("*.txt", buf, sizeof buf, &pat);
    CHECK(strcmp(buf, ".") == 0 && strcmp(pat, "*.txt") == 0,
          "split_spec bare pattern");
    split_spec("dir/sub/*.c", buf, sizeof buf, &pat);
    CHECK(strcmp(buf, "dir/sub/") == 0 && strcmp(pat, "*.c") == 0,
          "split_spec dir + pattern");
    split_spec("/a/b/", buf, sizeof buf, &pat);
    CHECK(strcmp(buf, "/a/b/") == 0 && *pat == '\0',
          "split_spec trailing sep empty pattern");

    /* path_is_root */
    CHECK(path_is_root("/") && !path_is_root("/a") &&
          !path_is_root("a"), "path_is_root posix");
#ifdef _WIN32
    CHECK(path_is_root("C:\\") && path_is_root("C:") &&
          !path_is_root("C:\\x"), "path_is_root drive");
#endif

    /* ---------- directory listing tests ---------- */
    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    if (!app) { printf("FAIL create app\n"); return 1; }
    pump(2);

    /* fixture: filedlg_tmp/{alpha.txt,beta.c,gamma.txt,notes.md,subdir} */
    getcwd(cwd, sizeof cwd);
    NormalizePath(cwd);
    snprintf(tmp, sizeof tmp, "%s/filedlg_tmp", cwd);
    snprintf(absdir, sizeof absdir, "%s", tmp);
#ifdef _WIN32
    { char *c; for (c = absdir; *c; c++) if (*c == '/') *c = '\\'; }
#endif
    mkd(tmp);
    snprintf(buf, sizeof buf, "%s/subdir", tmp);
    mkd(buf);
    snprintf(buf, sizeof buf, "%s/alpha.txt", tmp); mkfile(buf);
    snprintf(buf, sizeof buf, "%s/beta.c", tmp);   mkfile(buf);
    snprintf(buf, sizeof buf, "%s/gamma.txt", tmp); mkfile(buf);
    snprintf(buf, sizeof buf, "%s/notes.md", tmp); mkfile(buf);

    DialogBox(app, &FileDlgDB, FALSE, DialogProc);
    pump(3);
    dlg = last_dlg();
    CHECK(dlg != NULL, "test dialog created");
    if (!dlg) return 1;
    lwf = ControlWindow(&FileDlgDB, ID_FILES);
    lwd = ControlWindow(&FileDlgDB, ID_DIRECTORY);
    pw  = ControlWindow(&FileDlgDB, ID_PATH);
    CHECK(lwf && lwd && pw, "list and path controls exist");
    if (!lwf || !lwd || !pw) return 1;

    BuildFileList(dlg, absdir, "*.txt");
    CHECK(lwf->wlines == 2, "file list *.txt count");
    CHECK(lb_has(lwf, "alpha.txt") && lb_has(lwf, "gamma.txt") &&
          !lb_has(lwf, "beta.c"), "file list *.txt contents");

    BuildFileList(dlg, absdir, "*.*");
    CHECK(lwf->wlines == 4, "file list *.* count");
    CHECK(lb_has(lwf, "alpha.txt") && lb_has(lwf, "beta.c") &&
          lb_has(lwf, "gamma.txt") && lb_has(lwf, "notes.md"),
          "file list *.* contents");

    BuildFileList(dlg, absdir, "*.zzz");
    CHECK(lwf->wlines == 0, "file list no-match empty");

    BuildFileList(dlg, absdir, "*.txt;*.md");
    CHECK(lwf->wlines == 3, "file list multi-pattern count");
    CHECK(lb_has(lwf, "alpha.txt") && lb_has(lwf, "gamma.txt") &&
          lb_has(lwf, "notes.md") && !lb_has(lwf, "beta.c"),
          "file list multi-pattern contents");

    BuildFileList(dlg, absdir, " *.txt ; *.md ; ");
    CHECK(lwf->wlines == 3, "file list multi-pattern spaces");

    BuildFileList(dlg, absdir, "*.zzz;*.c");
    CHECK(lwf->wlines == 1 && lb_has(lwf, "beta.c"),
          "file list multi-pattern second alt");

    BuildDirectoryList(dlg, absdir);
    CHECK(lb_has(lwd, "..") && lb_has(lwd, "subdir"),
          "dir list has .. and subdir");
#ifdef _WIN32
    CHECK(lwd->wlines >= 3, "dir list has drive nav entries");
#else
    CHECK(lwd->wlines == 3 && lb_has(lwd, "/"),
          "dir list count (nav + subdir)");
#endif

    BuildPathDisplay(dlg, absdir);
    buf[0] = '\0';
    GetItemText(dlg, ID_PATH, buf, MAXPATH);
    {
        char want[MAXPATH+1];
        snprintf(want, sizeof want, "%s", absdir);
        CHECK(strcmp(buf, want) == 0, "path display shows dir");
        if (strcmp(buf, want) != 0)
            printf("     got '%s' want '%s'\n", buf, want);
    }

    /* ---------- combobox drop-down ---------- */
    {
        WINDOW cbox = ControlWindow(&FileDlgDB, ID_FILETYPE);
        WINDOW dl = cbox != NULL ? (WINDOW) cbox->extension : NULL;
        CHECK(cbox != NULL && dl != NULL, "combobox control exists");
        if (dl != NULL) {
            SendMessage(dl, ADDTEXT, (PARAM) "*.txt", 0);
            SendMessage(dl, ADDTEXT, (PARAM) "*.md", 0);
            CHECK(dl->wlines == 2, "combo drop-down has 2 items");
            SendMessage(dl, SETFOCUS, TRUE, 0);
            pump(2);
            CHECK(isVisible(dl), "combo drop-down shown on focus");
            CHECK(dl->ht == 4,
                  "combo drop-down sized to items + borders");
            CHECK(GetBottom(dl) <= SCREENHEIGHT - 1,
                  "combo drop-down stays on screen");
            /* the dialog is 16 rows centered on 25: its bottom is
               row 19, so rows 20-21 of the drop-down (top=19,ht=4)
               draw BELOW the dialog - NOCLIP must allow it */
            CHECK(GetBottom(dlg) < GetTop(dl) + 2,
                  "combo drop-down extends past dialog bottom");
            CHECK(cellch(GetTop(dl) + 1, GetLeft(dl) + 3) == 't' &&
                  cellch(GetTop(dl) + 2, GetLeft(dl) + 3) == 'm',
                  "combo drop-down draws outside the dialog");
            /* focus back to the combobox edit row hides it */
            SendMessage(cbox, SETFOCUS, TRUE, 0);
            pump(2);
            CHECK(!isVisible(dl), "combo drop-down hides on focus loss");
        }
    }

    /* cleanup fixture */
    snprintf(buf, sizeof buf, "%s/alpha.txt", tmp); unlink(buf);
    snprintf(buf, sizeof buf, "%s/beta.c", tmp);   unlink(buf);
    snprintf(buf, sizeof buf, "%s/gamma.txt", tmp); unlink(buf);
    snprintf(buf, sizeof buf, "%s/notes.md", tmp); unlink(buf);
    snprintf(buf, sizeof buf, "%s/subdir", tmp);   rmdir(buf);
    rmdir(tmp);

    usleep(100000);
    if (fails == 0)
        printf("all filedlg tests passed\n");
    return fails ? 1 : 0;
}
