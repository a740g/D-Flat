/* filedlg_test.c - headless tests for the modernized file dialogs:
   the path helpers (NormalizePath, IsAbsolutePath, JoinPath,
   ResolveTypedPath, split_spec, path_is_root) and the directory
   listing functions (BuildFileList, BuildDirectoryList,
   BuildPathDisplay) against a real temporary directory tree. */
#include "dflat.h"
#include "vga_emu.h"
#include "greatest.h"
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

/* expected strings are written with '/'; on Windows they are
   translated to the native separator before comparing.
   Returns the strcmp result so callers can ASSERT_EQ(0, ...). */
static int expect_norm(const char *in, const char *want)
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
    if (strcmp(b, w) != 0)
        printf("     got '%s' want '%s'\n", b, w);
    return strcmp(b, w);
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

TEST normalize_path(void)
{
    ASSERT_EQ(0, expect_norm("a//b/./c/../d", "a/b/d"));
    ASSERT_EQ(0, expect_norm("/a/b/../c/", "/a/c"));
    ASSERT_EQ(0, expect_norm("a/b/../../c", "c"));
    ASSERT_EQ(0, expect_norm("../a/./b", "../a/b"));
    ASSERT_EQ(0, expect_norm("/..", "/"));
    ASSERT_EQ(0, expect_norm("", "."));
    ASSERT_EQ(0, expect_norm("a/", "a"));
    ASSERT_EQ(0, expect_norm("a\\b", "a/b"));
#ifdef _WIN32
    ASSERT_EQ(0, expect_norm("c:/a/../b", "C:/b"));
    ASSERT_EQ(0, expect_norm("C:\\\\srv\\share\\dir\\..\\x",
                             "C:/srv/share/x"));
#endif
    PASS();
}

TEST is_absolute_join_resolve(void)
{
    char j[MAXPATH+1];
    char r[MAXPATH+1];

    ASSERT(IsAbsolutePath("/") && IsAbsolutePath("/a/b"));
    ASSERT(!IsAbsolutePath("a/b") && !IsAbsolutePath("a") &&
           !IsAbsolutePath(""));
#ifdef _WIN32
    ASSERT(IsAbsolutePath("C:\\x") && IsAbsolutePath("C:x") &&
           IsAbsolutePath("C:"));
#endif

    JoinPath(j, sizeof j, "/a/b", "c.txt");
    ASSERT_EQ(0, expect_norm(j, "/a/b/c.txt"));
    JoinPath(j, sizeof j, "/", "c.txt");
    ASSERT_EQ(0, expect_norm(j, "/c.txt"));
    JoinPath(j, sizeof j, "/a/", "c.txt");
    ASSERT_EQ(0, expect_norm(j, "/a/c.txt"));
    JoinPath(j, sizeof j, "/a", "/abs/c.txt");
    ASSERT_EQ(0, expect_norm(j, "/abs/c.txt"));

    ASSERT(ResolveTypedPath("/a/b", "../c", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/a/c"));
    ASSERT(ResolveTypedPath("/a/b", "/x/y", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/x/y"));
    ASSERT(ResolveTypedPath("/a/b", "c/d", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/a/b/c/d"));
    ASSERT(ResolveTypedPath("/a", ".", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/a"));
    ASSERT(ResolveTypedPath("/", "..", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/"));
    ASSERT_FALSE(ResolveTypedPath(NULL, "x", r, sizeof r));
    ASSERT_FALSE(ResolveTypedPath("/a", "", r, sizeof r));
    PASS();
}

TEST split_spec_and_path_is_root(void)
{
    char buf[MAXPATH+1];
    const char *pat;

    split_spec("*.txt", buf, sizeof buf, &pat);
    ASSERT_STR_EQ(".", buf);
    ASSERT_STR_EQ("*.txt", pat);
    split_spec("dir/sub/*.c", buf, sizeof buf, &pat);
    ASSERT_STR_EQ("dir/sub/", buf);
    ASSERT_STR_EQ("*.c", pat);
    split_spec("/a/b/", buf, sizeof buf, &pat);
    ASSERT_STR_EQ("/a/b/", buf);
    ASSERT_EQ('\0', *pat);

    ASSERT(path_is_root("/") && !path_is_root("/a") &&
           !path_is_root("a"));
#ifdef _WIN32
    ASSERT(path_is_root("C:\\") && path_is_root("C:") &&
           !path_is_root("C:\\x"));
#endif
    PASS();
}

TEST directory_listing_and_combobox(void)
{
    WINDOW app, dlg, lwf, lwd, pw;
    char tmp[MAXPATH+1], cwd[MAXPATH+1], absdir[MAXPATH+1];
    char buf[MAXPATH+1];

    ASSERT(vga_init("filedlg_test"));
    ASSERT(init_messages());

    set_initializing(TRUE);
    app = CreateWindow(APPLICATION, NULL, 0, 0, -1, -1,
                       NULL, NULL, NULL, VISIBLE);
    set_initializing(FALSE);
    ASSERT(app != NULL);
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
    ASSERT(dlg != NULL);
    lwf = ControlWindow(&FileDlgDB, ID_FILES);
    lwd = ControlWindow(&FileDlgDB, ID_DIRECTORY);
    pw  = ControlWindow(&FileDlgDB, ID_PATH);
    ASSERT(lwf != NULL && lwd != NULL && pw != NULL);

    BuildFileList(dlg, absdir, "*.txt");
    ASSERT_EQ(2, lwf->wlines);
    ASSERT(lb_has(lwf, "alpha.txt") && lb_has(lwf, "gamma.txt") &&
           !lb_has(lwf, "beta.c"));

    BuildFileList(dlg, absdir, "*.*");
    ASSERT_EQ(4, lwf->wlines);
    ASSERT(lb_has(lwf, "alpha.txt") && lb_has(lwf, "beta.c") &&
           lb_has(lwf, "gamma.txt") && lb_has(lwf, "notes.md"));

    BuildFileList(dlg, absdir, "*.zzz");
    ASSERT_EQ(0, lwf->wlines);

    BuildFileList(dlg, absdir, "*.txt;*.md");
    ASSERT_EQ(3, lwf->wlines);
    ASSERT(lb_has(lwf, "alpha.txt") && lb_has(lwf, "gamma.txt") &&
           lb_has(lwf, "notes.md") && !lb_has(lwf, "beta.c"));

    BuildFileList(dlg, absdir, " *.txt ; *.md ; ");
    ASSERT_EQ(3, lwf->wlines);

    BuildFileList(dlg, absdir, "*.zzz;*.c");
    ASSERT_EQ(1, lwf->wlines);
    ASSERT(lb_has(lwf, "beta.c"));

    BuildDirectoryList(dlg, absdir);
    ASSERT(lb_has(lwd, "..") && lb_has(lwd, "subdir"));
#ifdef _WIN32
    ASSERT(lwd->wlines >= 3);
#else
    ASSERT_EQ(3, lwd->wlines);
    ASSERT(lb_has(lwd, "/"));
#endif

    BuildPathDisplay(dlg, absdir);
    buf[0] = '\0';
    GetItemText(dlg, ID_PATH, buf, MAXPATH);
    {
        char want[MAXPATH+1];
        snprintf(want, sizeof want, "%s", absdir);
        ASSERT_STR_EQ(want, buf);
    }

    /* ---------- combobox drop-down ---------- */
    {
        WINDOW cbox = ControlWindow(&FileDlgDB, ID_FILETYPE);
        WINDOW dl = cbox != NULL ? (WINDOW) cbox->extension : NULL;
        ASSERT(cbox != NULL);
        ASSERT(dl != NULL);
        SendMessage(dl, ADDTEXT, (PARAM) "*.txt", 0);
        SendMessage(dl, ADDTEXT, (PARAM) "*.md", 0);
        ASSERT_EQ(2, dl->wlines);
        SendMessage(dl, SETFOCUS, TRUE, 0);
        pump(2);
        ASSERT(isVisible(dl));
        ASSERT_EQ(4, dl->ht);
        ASSERT(GetBottom(dl) <= SCREENHEIGHT - 1);
        /* the dialog is 16 rows centered on 25: its bottom is
           row 19, so rows 20-21 of the drop-down (top=19,ht=4)
           draw BELOW the dialog - NOCLIP must allow it */
        ASSERT(GetBottom(dlg) < GetTop(dl) + 2);
        ASSERT_EQ('t', cellch(GetTop(dl) + 1, GetLeft(dl) + 3));
        ASSERT_EQ('m', cellch(GetTop(dl) + 2, GetLeft(dl) + 3));
        /* focus back to the combobox edit row hides it */
        SendMessage(cbox, SETFOCUS, TRUE, 0);
        pump(2);
        ASSERT_FALSE(isVisible(dl));
    }

    /* cleanup fixture */
    snprintf(buf, sizeof buf, "%s/alpha.txt", tmp); unlink(buf);
    snprintf(buf, sizeof buf, "%s/beta.c", tmp);   unlink(buf);
    snprintf(buf, sizeof buf, "%s/gamma.txt", tmp); unlink(buf);
    snprintf(buf, sizeof buf, "%s/notes.md", tmp); unlink(buf);
    snprintf(buf, sizeof buf, "%s/subdir", tmp);   rmdir(buf);
    rmdir(tmp);

    usleep(100000);
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_TEST(normalize_path);
    RUN_TEST(is_absolute_join_resolve);
    RUN_TEST(split_spec_and_path_is_root);
    RUN_TEST(directory_listing_and_combobox);
    GREATEST_MAIN_END();
}
