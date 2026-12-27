/* filedlg_test.c - headless tests for the modernized file dialogs:
   the path helpers (df_path_normalize, df_path_is_absolute, df_path_join,
   df_path_resolve, df_path_split_spec, df_path_is_root) and the directory
   listing functions (df_path_build_file_list, df_path_build_dir_list,
   df_path_build_display) against a real temporary directory tree. */
#include "df_screen.h"
#include "dflat.h"
#include "greatest.h"
#include "testenv.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#    include <direct.h>
#    include <io.h>
#endif

bool df_path_build_file_list(WINDOW, const char *, const char *);
void df_path_build_dir_list(WINDOW, const char *);
void df_path_build_display(WINDOW, const char *);

/* expected strings are written with '/'; on Windows they are
   translated to the native separator before comparing.
   Returns the strcmp result so callers can ASSERT_EQ(0, ...). */
static int expect_norm(const char *in, const char *want) {
    char b[MAXPATH + 1], w[MAXPATH + 1];
#ifdef _WIN32
    char *c;
#endif
    snprintf(b, sizeof b, "%s", in);
    df_path_normalize(b);
    snprintf(w, sizeof w, "%s", want);
#ifdef _WIN32
    for (c = w; *c; c++)
        if (*c == '/')
            *c = '\\';
#endif
    if (strcmp(b, w) != 0)
        printf("     got '%s' want '%s'\n", b, w);
    return strcmp(b, w);
}

DIALOGBOX(FileDlgDB)
DB_TITLE("Test", -1, -1, 16, 60)
CONTROL(LISTBOX, NULL, 2, 2, 8, 30, ID_FILES)
CONTROL(LISTBOX, NULL, 34, 2, 8, 24, ID_DIRECTORY)
CONTROL(EDITBOX, NULL, 2, 11, 1, 50, ID_PATH)
CONTROL(COMBOBOX, NULL, 2, 13, 1, 30, ID_FILETYPE)
ENDDB

static void pump(int n) {
    int i;
    for (i = 0; i < n; i++)
        df_msg_dispatch();
}

static WINDOW last_dlg(void) {
    /* the status bar is kept topmost (last sibling), so skip the
       app-level bar windows when looking for the newest dialog */
    WINDOW w = df_window_first_child(df_app_state()->window), d = NULL;
    while (w != NULL) {
        if (df_window_class(w) != MENUBAR && df_window_class(w) != STATUSBAR)
            d = w;
        w = df_window_next_sibling(w);
    }
    return d;
}

static void mkfile(const char *path) {
    FILE *f = fopen(path, "w");
    if (f != NULL) {
        fputs("x\n", f);
        fclose(f);
    }
}

static void mkd(const char *path) {
#ifdef _WIN32
    mkdir(path);
#else
    mkdir(path, 0777);
#endif
}

/* join a fixed suffix onto a path; returns false rather than
   silently truncating if the result would not fit */
static bool path_join(char *dst, size_t dstsize, const char *base, const char *suffix) {
    int n = snprintf(dst, dstsize, "%s%s", base, suffix);
    return n >= 0 && (size_t)n < dstsize;
}

static int lb_has(WINDOW lwnd, const char *name) {
    int i;
    for (i = 0; i < lwnd->wlines; i++) {
        char *t = df_window_text_line(lwnd, i);
        char buf[300];
        snprintf(buf, sizeof buf, "%s", t != NULL ? t : "");
        char *nl = strchr(buf, '\n');
        if (nl != NULL)
            *nl = '\0';
        if (strcmp(buf, name) == 0)
            return 1;
    }
    return 0;
}

static int cellch(int row, int col) {
    return (int)(df_screen_read_char((uint16_t)row, (uint16_t)col) & 0xFF);
}

TEST normalize_path(void) {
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
    ASSERT_EQ(0, expect_norm("C:\\\\srv\\share\\dir\\..\\x", "C:/srv/share/x"));
#endif
    PASS();
}

TEST is_absolute_join_resolve(void) {
    char j[MAXPATH + 1];
    char r[MAXPATH + 1];

    ASSERT(df_path_is_absolute("/") && df_path_is_absolute("/a/b"));
    ASSERT(!df_path_is_absolute("a/b") && !df_path_is_absolute("a") && !df_path_is_absolute(""));
#ifdef _WIN32
    ASSERT(df_path_is_absolute("C:\\x") && df_path_is_absolute("C:x") && df_path_is_absolute("C:"));
#endif

    df_path_join(j, sizeof j, "/a/b", "c.txt");
    ASSERT_EQ(0, expect_norm(j, "/a/b/c.txt"));
    df_path_join(j, sizeof j, "/", "c.txt");
    ASSERT_EQ(0, expect_norm(j, "/c.txt"));
    df_path_join(j, sizeof j, "/a/", "c.txt");
    ASSERT_EQ(0, expect_norm(j, "/a/c.txt"));
    df_path_join(j, sizeof j, "/a", "/abs/c.txt");
    ASSERT_EQ(0, expect_norm(j, "/abs/c.txt"));

    ASSERT(df_path_resolve("/a/b", "../c", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/a/c"));
    ASSERT(df_path_resolve("/a/b", "/x/y", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/x/y"));
    ASSERT(df_path_resolve("/a/b", "c/d", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/a/b/c/d"));
    ASSERT(df_path_resolve("/a", ".", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/a"));
    ASSERT(df_path_resolve("/", "..", r, sizeof r));
    ASSERT_EQ(0, expect_norm(r, "/"));
    ASSERT_FALSE(df_path_resolve(NULL, "x", r, sizeof r));
    ASSERT_FALSE(df_path_resolve("/a", "", r, sizeof r));
    PASS();
}

TEST split_spec_and_path_is_root(void) {
    char buf[MAXPATH + 1];
    const char *pat;

    df_path_split_spec("*.txt", buf, sizeof buf, &pat);
    ASSERT_STR_EQ(".", buf);
    ASSERT_STR_EQ("*.txt", pat);
    df_path_split_spec("dir/sub/*.c", buf, sizeof buf, &pat);
    ASSERT_STR_EQ("dir/sub/", buf);
    ASSERT_STR_EQ("*.c", pat);
    df_path_split_spec("/a/b/", buf, sizeof buf, &pat);
    ASSERT_STR_EQ("/a/b/", buf);
    ASSERT_EQ('\0', *pat);

    ASSERT(df_path_is_root("/") && !df_path_is_root("/a") && !df_path_is_root("a"));
#ifdef _WIN32
    ASSERT(df_path_is_root("C:\\") && df_path_is_root("C:") && !df_path_is_root("C:\\x"));
#endif
    PASS();
}

TEST directory_listing_and_combobox(void) {
    WINDOW app, dlg, lwf, lwd, pw;
    /* composed paths can exceed MAXPATH: cwd (<= MAXPATH) plus a
       fixed suffix; +64 leaves headroom for the longest suffix */
    char tmp[MAXPATH + 64], cwd[MAXPATH + 1], absdir[MAXPATH + 64];
    char buf[MAXPATH + 64];

    ASSERT(testenv_init());

    app = testenv_app();
    ASSERT(app != NULL);
    pump(2);

    /* fixture: filedlg_tmp/{alpha.txt,beta.c,gamma.txt,notes.md,subdir} */
    getcwd(cwd, sizeof cwd);
    df_path_normalize(cwd);
    ASSERT(path_join(tmp, sizeof tmp, cwd, "/filedlg_tmp"));
    snprintf(absdir, sizeof absdir, "%s", tmp);
#ifdef _WIN32
    {
        char *c;
        for (c = absdir; *c; c++)
            if (*c == '/')
                *c = '\\';
    }
#endif
    mkd(tmp);
    ASSERT(path_join(buf, sizeof buf, tmp, "/subdir"));
    mkd(buf);
    ASSERT(path_join(buf, sizeof buf, tmp, "/alpha.txt"));
    mkfile(buf);
    ASSERT(path_join(buf, sizeof buf, tmp, "/beta.c"));
    mkfile(buf);
    ASSERT(path_join(buf, sizeof buf, tmp, "/gamma.txt"));
    mkfile(buf);
    ASSERT(path_join(buf, sizeof buf, tmp, "/notes.md"));
    mkfile(buf);

    df_dial_dialog(app, &FileDlgDB, false, df_dialog_wndproc);
    pump(3);
    dlg = last_dlg();
    ASSERT(dlg != NULL);
    lwf = df_dial_control_window(&FileDlgDB, ID_FILES);
    lwd = df_dial_control_window(&FileDlgDB, ID_DIRECTORY);
    pw = df_dial_control_window(&FileDlgDB, ID_PATH);
    ASSERT(lwf != NULL && lwd != NULL && pw != NULL);

    df_path_build_file_list(dlg, absdir, "*.txt");
    ASSERT_EQ(2, lwf->wlines);
    ASSERT(lb_has(lwf, "alpha.txt") && lb_has(lwf, "gamma.txt") && !lb_has(lwf, "beta.c"));

    df_path_build_file_list(dlg, absdir, "*.*");
    ASSERT_EQ(4, lwf->wlines);
    ASSERT(lb_has(lwf, "alpha.txt") && lb_has(lwf, "beta.c") && lb_has(lwf, "gamma.txt") && lb_has(lwf, "notes.md"));

    df_path_build_file_list(dlg, absdir, "*.zzz");
    ASSERT_EQ(0, lwf->wlines);

    df_path_build_file_list(dlg, absdir, "*.txt;*.md");
    ASSERT_EQ(3, lwf->wlines);
    ASSERT(lb_has(lwf, "alpha.txt") && lb_has(lwf, "gamma.txt") && lb_has(lwf, "notes.md") && !lb_has(lwf, "beta.c"));

    df_path_build_file_list(dlg, absdir, " *.txt ; *.md ; ");
    ASSERT_EQ(3, lwf->wlines);

    df_path_build_file_list(dlg, absdir, "*.zzz;*.c");
    ASSERT_EQ(1, lwf->wlines);
    ASSERT(lb_has(lwf, "beta.c"));

    df_path_build_dir_list(dlg, absdir);
    ASSERT(lb_has(lwd, "..") && lb_has(lwd, "subdir"));
#ifdef _WIN32
    ASSERT(lwd->wlines >= 3);
#else
    ASSERT_EQ(3, lwd->wlines);
    ASSERT(lb_has(lwd, "/"));
#endif

    df_path_build_display(dlg, absdir);
    buf[0] = '\0';
    df_dial_get_text(dlg, ID_PATH, buf, sizeof buf);
    {
        char want[MAXPATH + 64];
        snprintf(want, sizeof want, "%s", absdir);
        ASSERT_STR_EQ(want, buf);
    }

    /* ---------- combobox drop-down ---------- */
    {
        WINDOW cbox = df_dial_control_window(&FileDlgDB, ID_FILETYPE);
        WINDOW dl = cbox != NULL ? (WINDOW)cbox->extension : NULL;
        ASSERT(cbox != NULL);
        ASSERT(dl != NULL);
        df_msg_send(dl, ADDTEXT, (PARAM) "*.txt", 0);
        df_msg_send(dl, ADDTEXT, (PARAM) "*.md", 0);
        ASSERT_EQ(2, dl->wlines);
        df_msg_send(dl, SETFOCUS, true, 0);
        pump(2);
        ASSERT(df_window_is_visible(dl));
        ASSERT_EQ(4, dl->ht);
        ASSERT(df_window_bottom(dl) <= df_screen_get_height() - 1);
        /* the dialog is 16 rows centered on 25: its bottom is
           row 19, so rows 20-21 of the drop-down (top=19,ht=4)
           draw BELOW the dialog - NOCLIP must allow it */
        ASSERT(df_window_bottom(dlg) < df_window_top(dl) + 2);
        ASSERT_EQ('t', cellch(df_window_top(dl) + 1, df_window_left(dl) + 3));
        ASSERT_EQ('m', cellch(df_window_top(dl) + 2, df_window_left(dl) + 3));
        /* focus back to the combobox edit row hides it */
        df_msg_send(cbox, SETFOCUS, true, 0);
        pump(2);
        ASSERT_FALSE(df_window_is_visible(dl));
    }

    /* cleanup fixture */
    ASSERT(path_join(buf, sizeof buf, tmp, "/alpha.txt"));
    unlink(buf);
    ASSERT(path_join(buf, sizeof buf, tmp, "/beta.c"));
    unlink(buf);
    ASSERT(path_join(buf, sizeof buf, tmp, "/gamma.txt"));
    unlink(buf);
    ASSERT(path_join(buf, sizeof buf, tmp, "/notes.md"));
    unlink(buf);
    ASSERT(path_join(buf, sizeof buf, tmp, "/subdir"));
    rmdir(buf);
    rmdir(tmp);

    usleep(100000);
    PASS();
}

SUITE(filedlg) {
    RUN_TEST(normalize_path);
    RUN_TEST(is_absolute_join_resolve);
    RUN_TEST(split_spec_and_path_is_root);
    RUN_TEST(directory_listing_and_combobox);
}
