/* ---------- direct.c --------- */

#include "dflat.h"
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

/* Path component flags */
#define DIRECTORY 0x02
#define FILENAME 0x04
#define EXTENSION 0x08

static char drive[MAXDRIVE];
static char dir[MAXDIR];
static char name[MAXFILE];
static char ext[MAXEXT];

/* POSIX-compatible replacement for DOS fnsplit */
static void df_path_fnsplit(const char *path, char *drive, char *dir, char *name, char *ext) {
    const char *p;
    const char *last_slash;
    const char *last_dot;

    /* Initialize outputs */
    if (drive)
        *drive = '\0';
    if (dir)
        *dir = '\0';
    if (name)
        *name = '\0';
    if (ext)
        *ext = '\0';

    if (!path || !*path)
        return;

    /* Find last slash and last dot */
    last_slash = strrchr(path, '/');
    if (!last_slash)
        last_slash = strrchr(path, '\\');
    last_dot = strrchr(path, '.');

    /* Extract directory (bounded to the standard MAXDIR-sized
       caller buffers; longer paths are truncated) */
    if (last_slash) {
        if (dir) {
            size_t len = last_slash - path + 1;
            if (len > MAXDIR - 1)
                len = MAXDIR - 1;
            memcpy(dir, path, len);
            dir[len] = '\0';
        }
        p = last_slash + 1;
    } else {
        if (dir)
            strcpy(dir, "");
        p = path;
    }

    /* Extract extension */
    if (last_dot && last_dot > last_slash) {
        if (ext) {
            strncpy(ext, last_dot, MAXEXT - 1);
            ext[MAXEXT - 1] = '\0';
        }
        /* Extract name (without extension) */
        if (name) {
            size_t len = last_dot - p;
            if (len > MAXFILE - 1)
                len = MAXFILE - 1;
            memcpy(name, p, len);
            name[len] = '\0';
        }
    } else {
        if (ext)
            strcpy(ext, "");
        if (name) {
            strncpy(name, p, MAXFILE - 1);
            name[MAXFILE - 1] = '\0';
        }
    }

    /* Extract drive (no-op on POSIX systems) */
    if (drive)
        strcpy(drive, "");
}

/* POSIX-compatible replacement for DOS fnmerge */
static void df_path_fnmerge(char *path, const char *drive, const char *dir, const char *name, const char *ext) {
    if (!path)
        return;

    *path = '\0';

    /* Ignore drive on POSIX systems */
    (void)drive;

    if (dir && *dir) {
        strcat(path, dir);
        /* Ensure trailing slash */
        size_t len = strlen(path);
        if (len > 0 && path[len - 1] != '/' && path[len - 1] != '\\')
            strcat(path, "/");
    }

    if (name && *name)
        strcat(path, name);

    if (ext && *ext)
        strcat(path, ext);
}

/* ----- Create unambiguous path from file spec, filling in the
     drive and directory if incomplete. Optionally change to
     the new drive and subdirectory ------ */
void df_path_create(char *spath, char *fspec, int InclName, int Change) {
    int cm = 0;
    char currdir[MAXPATH + 1];
    char *cp;

    if (!Change) {
        /* ---- save the current directory ---- */
        getcwd(currdir, sizeof currdir);
        cp = currdir + strlen(currdir) - 1;
        if (*cp == '/' || *cp == '\\')
            *cp = '\0';
    }
    *drive = *dir = *name = *ext = '\0';
    df_path_fnsplit(fspec, drive, dir, name, ext);
    if (!InclName)
        *name = *ext = '\0';
    if (*ext)
        cm |= EXTENSION;
    if (InclName && *name)
        cm |= FILENAME;
    if (*dir)
        cm |= DIRECTORY;
    if (cm & DIRECTORY) {
        cp = dir + strlen(dir) - 1;
        if (*cp == '/' || *cp == '\\')
            *cp = '\0';
        chdir(dir);
    }
    getcwd(dir, sizeof dir);
    if (InclName) {
        if (!(cm & FILENAME))
            strcpy(name, "*");
        if (!(cm & EXTENSION) && strchr(fspec, '.') != NULL)
            strcpy(ext, ".*");
    } else
        *name = *ext = '\0';
    if (dir[strlen(dir) - 1] != '/' && dir[strlen(dir) - 1] != '\\')
        strcat(dir, "/");
    if (spath != NULL)
        df_path_fnmerge(spath, drive, dir, name, ext);
    if (!Change) {
        chdir(currdir);
    }
}

/* DOS-style wildcard match over the spec segment [sp, send):
   '*' any sequence, '?' one char, case-insensitive. A trailing
   ".*" in the spec also matches a bare name with no extension
   (DOS "*.*" semantics). */
static bool specmatch_seg(const char *sp, const char *send, const char *name) {
    const char *np = name;
    const char *star = NULL, *retry = NULL;
    while (*np) {
        if (sp < send && (*sp == '?' || tolower((unsigned char)*sp) == tolower((unsigned char)*np))) {
            sp++;
            np++;
        } else if (sp < send && *sp == '*') {
            star = sp++;
            retry = np;
        } else if (star) {
            sp = star + 1;
            np = ++retry;
        } else
            return false;
    }
    while (sp < send && *sp == '*')
        sp++;
    if (sp == send)
        return true;
    return sp[0] == '.' && sp[1] == '*' && sp + 2 == send;
}

/* The spec may hold ';'-separated alternatives ("*.txt; *.md"):
   a name matching ANY alternative is accepted. Spaces adjacent to
   the separators are ignored; empty alternatives are skipped. */
static bool specmatch(const char *spec, const char *name) {
    const char *sp = spec;
    for (;;) {
        const char *sep = strchr(sp, ';');
        const char *send = sep ? sep : sp + strlen(sp);
        const char *a = sp, *b = send;
        while (a < b && (*a == ' ' || *a == '\t'))
            a++;
        while (b > a && (b[-1] == ' ' || b[-1] == '\t'))
            b--;
        if (a < b && specmatch_seg(a, b, name))
            return true;
        if (sep == NULL)
            return false;
        sp = sep + 1;
    }
}

/* split a file spec into its directory part and the file-name
   pattern that entries are matched against. Returns dirpart;
   *pattern points into fspec (do not free). */
void df_path_split_spec(const char *fspec, char *dirpart, size_t dirlen, const char **pattern) {
    const char *slash = strrchr(fspec, '/');
    const char *bslash = strrchr(fspec, '\\');
    const char *last = slash;
    if (bslash && (!last || bslash > last))
        last = bslash;
    if (last == NULL) {
        snprintf(dirpart, dirlen, ".");
        *pattern = fspec;
        return;
    }
    size_t len = (size_t)(last - fspec) + 1;
    if (len >= dirlen)
        len = dirlen - 1;
    memcpy(dirpart, fspec, len);
    dirpart[len] = '\0';
    *pattern = last + 1;
}

static int dircmp(const void *c1, const void *c2) {
    return strcasecmp(*(char **)c1, *(char **)c2);
}

/* is the given absolute path a filesystem root?
   "/" on POSIX; "X:\" (or "X:") on Windows; "\\srv\share\"
   for UNC paths */
bool df_path_is_root(const char *p) {
    size_t len = strlen(p);
    while (len > 1 && (p[len - 1] == '/' || p[len - 1] == '\\'))
        len--;
    if (len == 1 && p[0] == '/')
        return true;
#ifdef _WIN32
    if (len == 3 && p[1] == ':' && (p[2] == '/' || p[2] == '\\') && isalpha((unsigned char)p[0]))
        return true;
    if (len == 2 && p[1] == ':' && isalpha((unsigned char)p[0]))
        return true;
    /* UNC: \\server\share is a root when nothing follows it */
    if (len > 2 && p[0] == '\\' && p[1] == '\\') {
        const char *s = p + 2;
        int seps = 0;
        while (*s && seps < 2) {
            if (*s == '\\' || *s == '/')
                seps++;
            s++;
        }
        if (seps == 1)
            return *s == '\0';
    }
#endif
    return false;
}

/* navigation entries pinned to the top of the directory list:
   each available drive letter ("C:", "D:", ...) on Windows or
   "/" on POSIX, then ".." when the listed directory is not a
   filesystem root. Entries are plain strings; the caller resolves
   them against the listed directory (see df_path_resolve). */
static void BuildDirNavEntries(WINDOW lwnd, const char *dir) {
#ifdef _WIN32
    /* probe each drive letter; opendir fails for missing drives
       and for empty removable-media drives. The bare "X:" entry
       resolves to that drive's root. */
    int d;
    for (d = 0; d < 26; d++) {
        char probe[4] = {(char)('A' + d), ':', '/', '\0'};
        DIR *dp = opendir(probe);
        if (dp != NULL) {
            char dr[3] = {(char)('A' + d), ':', '\0'};
            closedir(dp);
            df_msg_send(lwnd, ADDTEXT, (PARAM)dr, 0);
        }
    }
#else
    df_msg_send(lwnd, ADDTEXT, (PARAM) "/", 0);
#endif
    if (!df_path_is_root(dir))
        df_msg_send(lwnd, ADDTEXT, (PARAM) "..", 0);
}

/* list the entries of directory 'dir' (absolute path) matching
   'pattern' (files) or all subdirectories (dirs) */
static bool BuildList(WINDOW wnd, const char *dir, const char *pattern, bool dirs) {
    DIR *dirp;
    struct dirent *dp;
    int i = 0;
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, dirs ? ID_DIRECTORY : ID_FILES, LISTBOX);
    WINDOW lwnd;
    char **dirlist = NULL;

    if (ct == NULL)
        return false;

    lwnd = ct->wnd;
    df_msg_send(lwnd, CLEARTEXT, 0, 0);

    if (dirs)
        BuildDirNavEntries(lwnd, dir);

    dirp = opendir(dir);
    if (dirp == NULL)
        return false;

    while ((dp = readdir(dirp)) != NULL) {
        struct stat statbuf;
        char full_path[MAXPATH * 2 + 2];
        size_t dl = strlen(dir);
        snprintf(full_path, sizeof(full_path), "%s%s%s", dir, (dl > 0 && dir[dl - 1] != '/' && dir[dl - 1] != '\\') ? "/" : "", dp->d_name);

        if (stat(full_path, &statbuf) != 0)
            continue;

        if (dirs) {
            /* Only directories, skip "." and ".." */
            if (!S_ISDIR(statbuf.st_mode))
                continue;
            if (strcmp(dp->d_name, ".") == 0 || strcmp(dp->d_name, "..") == 0)
                continue;
        } else {
            /* Only files matching the spec */
            if (S_ISDIR(statbuf.st_mode))
                continue;
            if (!specmatch(pattern, dp->d_name))
                continue;
        }

        dirlist = df_realloc(dirlist, sizeof(char *) * (i + 1));
        dirlist[i] = df_malloc(strlen(dp->d_name) + 1);
        strcpy(dirlist[i++], dp->d_name);
    }

    closedir(dirp);

    if (dirlist != NULL) {
        int j;
        /* -- sort file or directory list box data -- */
        qsort(dirlist, i, sizeof(void *), dircmp);
        /* ---- send sorted list to list box ---- */
        for (j = 0; j < i; j++) {
            df_msg_send(lwnd, ADDTEXT, (PARAM)dirlist[j], 0);
            free(dirlist[j]);
        }
        free(dirlist);
    }
    df_msg_send(lwnd, SHOW_WINDOW, 0, 0);
    return true;
}

bool df_path_build_file_list(WINDOW wnd, const char *dir, const char *pattern) {
    if (pattern == NULL || !*pattern)
        pattern = "*.*";
    return BuildList(wnd, dir, pattern, false);
}

void df_path_build_dir_list(WINDOW wnd, const char *dir) {
    BuildList(wnd, dir, NULL, true);
}

void df_path_build_display(WINDOW wnd, const char *dir) {
    df_dial_put_text(wnd, ID_PATH, (char *)dir);
}

/* ---------------- path helpers ---------------- */

#ifdef _WIN32
#    define NATIVE_SEP '\\'
#else
#    define NATIVE_SEP '/'
#endif

static bool is_sep_ch(char c) {
    return c == '/' || c == '\\';
}

/* is 'p' an absolute path? On Windows this includes drive-prefixed
   ("C:\\x", "C:x") and UNC ("\\\\srv\\share") forms; on POSIX a
   leading '/' (or '\\', treated as a separator throughout). */
bool df_path_is_absolute(const char *p) {
    if (p == NULL || !*p)
        return false;
    if (p[0] == '/' || p[0] == '\\')
        return true;
#ifdef _WIN32
    if (isalpha((unsigned char)p[0]) && p[1] == ':')
        return true;
#endif
    return false;
}

/* Canonicalize 'path' in place: collapse separator runs, resolve
   "." and ".." components, strip the trailing separator (except at
   a root), and emit native separators. On Windows handles "X:"
   drive prefixes (treated as drive-rooted, so "C:rel" becomes
   "C:\\rel") and "\\\\server\\share" UNC anchors. A relative path
   that would ascend past its start keeps leading ".." components.
   Both '/' and '\\' are accepted as input separators on all
   platforms (matching df_path_split_spec/df_path_fnsplit). */
void df_path_normalize(char *path) {
    /* output is clamped to MAXPATH chars so the result always
       fits a MAXPATH+1 caller buffer */
    char buf[MAXPATH + 64];
    char tmp[MAXPATH + 64];
    size_t anchor = 0, olen = 0;
    const char *p = path;
    char *out;

    if (path == NULL)
        return;
    strncpy(tmp, path, sizeof tmp - 1);
    tmp[sizeof tmp - 1] = '\0';
    p = tmp;

    /* ---- anchor: root/drive/UNC prefix ---- */
    if (p[0] == '/' || p[0] == '\\') {
#ifdef _WIN32
        if (is_sep_ch(p[0]) && is_sep_ch(p[1])) {
            /* UNC: \\server\share\... — keep server+share as root */
            const char *s = p;
            while (is_sep_ch(*s))
                s++;
            const char *srv = s;
            while (*s && !is_sep_ch(*s))
                s++;
            size_t sl = (size_t)(s - srv);
            while (is_sep_ch(*s))
                s++;
            const char *shr = s;
            while (*s && !is_sep_ch(*s))
                s++;
            size_t shl = (size_t)(s - shr);
            if (sl > 0 && shl > 0) {
                buf[olen++] = '\\';
                buf[olen++] = '\\';
                memcpy(buf + olen, srv, sl);
                olen += sl;
                buf[olen++] = '\\';
                memcpy(buf + olen, shr, shl);
                olen += shl;
                buf[olen++] = '\\';
                anchor = olen;
                p = s;
            } else {
                buf[olen++] = '\\';
                anchor = olen;
                p = tmp + 1;
            }
        } else {
            buf[olen++] = '\\';
            anchor = olen;
            p++;
            while (is_sep_ch(*p))
                p++;
        }
#else
        buf[olen++] = '/';
        anchor = olen;
        p++;
        while (is_sep_ch(*p))
            p++;
#endif
    }
#ifdef _WIN32
    else if (isalpha((unsigned char)p[0]) && p[1] == ':') {
        buf[olen++] = (char)toupper((unsigned char)p[0]);
        buf[olen++] = ':';
        buf[olen++] = '\\';
        anchor = olen;
        p += 2;
        while (is_sep_ch(*p))
            p++;
    }
#endif
    /* else: relative path, anchor = 0 */

    /* ---- components ---- */
    while (*p) {
        const char *cstart;
        size_t clen;
        while (is_sep_ch(*p))
            p++;
        if (!*p)
            break;
        cstart = p;
        while (*p && !is_sep_ch(*p))
            p++;
        clen = (size_t)(p - cstart);
        if (clen == 1 && cstart[0] == '.')
            continue;
        if (clen == 2 && cstart[0] == '.' && cstart[1] == '.') {
            /* pop the last component unless it is itself ".." or
               we are already at the anchor */
            if (olen > anchor) {
                size_t i = olen - 1, s;
                while (i > anchor && buf[i] != '\\' && buf[i] != '/')
                    i--;
                /* i is the separator before the last component,
                   or the anchor boundary when there is none */
                s = (buf[i] == '\\' || buf[i] == '/') ? i + 1 : i;
                if (olen - s == 2 && buf[s] == '.' && buf[s + 1] == '.')
                    goto append_dotdot;
                olen = s > 0 ? s - 1 : 0;
                if (olen < anchor)
                    olen = anchor;
                continue;
            }
            if (anchor > 0)
                continue; /* rooted: "/.." == "/" */
        append_dotdot:
            /* relative path escaping its start: keep ".." */
            if (olen > 0 && buf[olen - 1] != '\\' && buf[olen - 1] != '/')
                buf[olen++] = NATIVE_SEP;
            memcpy(buf + olen, "..", 2);
            olen += 2;
            continue;
        }
        /* stop appending once the MAXPATH bound is reached */
        if (olen + clen + 2 >= MAXPATH)
            break;
        if (olen > 0 && buf[olen - 1] != '\\' && buf[olen - 1] != '/')
            buf[olen++] = NATIVE_SEP;
        memcpy(buf + olen, cstart, clen);
        olen += clen;
    }

    if (olen > MAXPATH)
        olen = MAXPATH;
    buf[olen] = '\0';
    if (olen == 0)
        strcpy(buf, ".");
    out = path;
    strcpy(out, buf);
}

/* join 'dir' and 'name' into 'out' (bounded). If 'name' is itself
   absolute it is copied verbatim (not normalized). */
void df_path_join(char *out, size_t outsz, const char *dir, const char *name) {
    size_t dl;
    if (outsz == 0)
        return;
    if (name == NULL)
        name = "";
    if (df_path_is_absolute(name) || dir == NULL || !*dir) {
        snprintf(out, outsz, "%s", name);
        return;
    }
    dl = strlen(dir);
    if (dir[dl - 1] == '/' || dir[dl - 1] == '\\')
        snprintf(out, outsz, "%s%s", dir, name);
    else
        snprintf(out, outsz, "%s%c%s", dir, NATIVE_SEP, name);
}

/* resolve 'text' (typed path or list entry) against 'curdir' into
   a normalized absolute path in 'out'. Relative text is joined to
   curdir first; absolute text is used as-is. Returns false for
   empty input or a NULL/empty curdir with relative text. */
bool df_path_resolve(const char *curdir, const char *text, char *out, size_t outsz) {
    char tmp[MAXPATH + 1];
    if (text == NULL || !*text || outsz == 0)
        return false;
    if (df_path_is_absolute(text)) {
        snprintf(tmp, sizeof tmp, "%s", text);
    } else {
        if (curdir == NULL || !*curdir)
            return false;
        df_path_join(tmp, sizeof tmp, curdir, text);
    }
    df_path_normalize(tmp);
    snprintf(out, outsz, "%s", tmp);
    return true;
}
