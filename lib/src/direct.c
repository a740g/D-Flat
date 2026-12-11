/* ---------- direct.c --------- */

#include "dflat.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>

#ifndef BCPP
#define FA_DIREC 0x10
#endif

/* Path component flags */
#define DIRECTORY 0x02
#define FILENAME  0x04
#define EXTENSION 0x08

static char path[MAXPATH];
static char drive[MAXDRIVE];
static char dir[MAXDIR];
static char name[MAXFILE];
static char ext[MAXEXT];

/* POSIX-compatible replacement for DOS fnsplit */
void posix_fnsplit(const char *path, char *drive, char *dir, char *name, char *ext)
{
    const char *p;
    const char *last_slash;
    const char *last_dot;

    /* Initialize outputs */
    if (drive) *drive = '\0';
    if (dir) *dir = '\0';
    if (name) *name = '\0';
    if (ext) *ext = '\0';

    if (!path || !*path)
        return;

    /* Find last slash and last dot */
    last_slash = strrchr(path, '/');
    if (!last_slash) last_slash = strrchr(path, '\\');
    last_dot = strrchr(path, '.');

    /* Extract directory */
    if (last_slash) {
        if (dir) {
            size_t len = last_slash - path + 1;
            strncpy(dir, path, len);
            dir[len] = '\0';
        }
        p = last_slash + 1;
    } else {
        if (dir) strcpy(dir, "");
        p = path;
    }

    /* Extract extension */
    if (last_dot && last_dot > last_slash) {
        if (ext) strcpy(ext, last_dot);
        /* Extract name (without extension) */
        if (name) {
            size_t len = last_dot - p;
            strncpy(name, p, len);
            name[len] = '\0';
        }
    } else {
        if (ext) strcpy(ext, "");
        if (name) strcpy(name, p);
    }

    /* Extract drive (no-op on POSIX systems) */
    if (drive) strcpy(drive, "");
}

/* POSIX-compatible replacement for DOS fnmerge */
void posix_fnmerge(char *path, const char *drive, const char *dir, const char *name, const char *ext)
{
    if (!path) return;

    *path = '\0';

    /* Ignore drive on POSIX systems */
    (void)drive;

    if (dir && *dir) {
        strcat(path, dir);
        /* Ensure trailing slash */
        size_t len = strlen(path);
        if (len > 0 && path[len-1] != '/' && path[len-1] != '\\')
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
void CreatePath(char *spath,char *fspec,int InclName,int Change)
{
    int cm = 0;
    char currdir[MAXPATH+1];
    char *cp;

    if (!Change)    {
        /* ---- save the current directory ---- */
        getcwd(currdir, sizeof currdir);
        cp = currdir+strlen(currdir)-1;
        if (*cp == '/' || *cp == '\\')
            *cp = '\0';
    }
    *drive = *dir = *name = *ext = '\0';
    posix_fnsplit(fspec, drive, dir, name, ext);
    if (!InclName)
        *name = *ext = '\0';
    if (*ext)
        cm |= EXTENSION;
    if (InclName && *name)
        cm |= FILENAME;
    if (*dir)
        cm |= DIRECTORY;
    if (cm & DIRECTORY)    {
        cp = dir+strlen(dir)-1;
        if (*cp == '/' || *cp == '\\')
            *cp = '\0';
        chdir(dir);
    }
    getcwd(dir, sizeof dir);
    if (InclName)    {
        if (!(cm & FILENAME))
            strcpy(name, "*");
        if (!(cm & EXTENSION) && strchr(fspec, '.') != NULL)
            strcpy(ext, ".*");
    }
    else
        *name = *ext = '\0';
    if (dir[strlen(dir)-1] != '/' && dir[strlen(dir)-1] != '\\')
        strcat(dir, "/");
	if (spath != NULL)
    	posix_fnmerge(spath, drive, dir, name, ext);
    if (!Change)    {
        chdir(currdir);
    }
}

/* DOS-style wildcard match: '*' any sequence, '?' one char,
   case-insensitive. A trailing ".*" in the spec also matches a
   bare name with no extension (DOS "*.*" semantics). */
static BOOL specmatch(const char *spec, const char *name)
{
    const char *sp = spec, *np = name;
    const char *star = NULL, *retry = NULL;
    while (*np) {
        if (*sp == '?' || tolower((unsigned char)*sp) ==
                tolower((unsigned char)*np)) {
            sp++; np++;
        } else if (*sp == '*') {
            star = sp++; retry = np;
        } else if (star) {
            sp = star + 1; np = ++retry;
        } else
            return FALSE;
    }
    while (*sp == '*')
        sp++;
    if (*sp == '\0')
        return TRUE;
    return sp[0] == '.' && sp[1] == '*' && sp[2] == '\0';
}

/* split a file spec into its directory part (opened for listing)
   and the file-name pattern that entries are matched against */
static void split_spec(const char *fspec, char *dirpart,
                       size_t dirlen, const char **pattern)
{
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

static int dircmp(const void *c1, const void *c2)
{
    return strcasecmp(*(char **)c1, *(char **)c2);
}

/* is the given absolute path a filesystem root?
   "/" on POSIX; "X:\" (or "X:") on Windows; "\\srv\share\"
   for UNC paths */
static BOOL path_is_root(const char *p)
{
    size_t len = strlen(p);
    while (len > 1 && (p[len-1] == '/' || p[len-1] == '\\'))
        len--;
    if (len == 1 && p[0] == '/')
        return TRUE;
#ifdef _WIN32
    if (len == 3 && p[1] == ':' &&
            (p[2] == '/' || p[2] == '\\') &&
            isalpha((unsigned char)p[0]))
        return TRUE;
    if (len == 2 && p[1] == ':' && isalpha((unsigned char)p[0]))
        return TRUE;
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
    return FALSE;
}

/* navigation entries pinned to the top of the directory list:
   drive letters on Windows ("C:", "D:", ...) which chdir() resolves
   to that drive's stored current directory (per-drive cwd, like
   DOS), "/" on POSIX, then ".." unless the working directory is
   the filesystem root. Only valid when the listed directory is
   the cwd. */
static void BuildDirNavEntries(WINDOW lwnd)
{
#ifdef _WIN32
    /* probe each drive letter; opendir fails for missing drives
       and for empty removable-media drives. The list entry is the
       bare "X:" form: chdir("X:") switches to that drive's stored
       current directory rather than its root. */
    int d;
    for (d = 0; d < 26; d++) {
        char probe[4] = { (char)('A' + d), ':', '/', '\0' };
        DIR *dp = opendir(probe);
        if (dp != NULL) {
            char dr[3] = { (char)('A' + d), ':', '\0' };
            closedir(dp);
            SendMessage(lwnd, ADDTEXT, (PARAM)dr, 0);
        }
    }
#else
    SendMessage(lwnd, ADDTEXT, (PARAM)"/", 0);
#endif
    {
        char cwd[MAXPATH+1];
        if (getcwd(cwd, sizeof cwd) != NULL && !path_is_root(cwd))
            SendMessage(lwnd, ADDTEXT, (PARAM)"..", 0);
    }
}

static BOOL BuildList(WINDOW wnd, char *fspec, BOOL dirs)
{
    DIR *dirp;
    struct dirent *dp;
    int i = 0;
    CTLWINDOW *ct = FindCommand(wnd->extension,
							dirs ? ID_DIRECTORY : ID_FILES,LISTBOX);
    WINDOW lwnd;
    char **dirlist = NULL;
    char dirpart[MAXPATH+1];
    const char *pattern;

    if (ct == NULL)
        return FALSE;

    lwnd = ct->wnd;
    SendMessage(lwnd, CLEARTEXT, 0, 0);

    if (fspec == NULL || !*fspec)
        fspec = "*.*";
    split_spec(fspec, dirpart, sizeof dirpart, &pattern);
    if (!*pattern)
        pattern = "*.*";

    /* drive/root/".." navigation entries only make sense when the
       listbox is showing the process working directory */
    if (dirs && strcmp(dirpart, ".") == 0)
        BuildDirNavEntries(lwnd);

    dirp = opendir(dirpart);
    if (dirp == NULL)
        return FALSE;

    while ((dp = readdir(dirp)) != NULL) {
        struct stat statbuf;
        char full_path[MAXPATH*2+2];
        snprintf(full_path, sizeof(full_path), "%s/%s",
                 dirpart, dp->d_name);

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

        dirlist = DFrealloc(dirlist, sizeof(char *)*(i+1));
        dirlist[i] = DFmalloc(strlen(dp->d_name)+1);
        strcpy(dirlist[i++], dp->d_name);
    }

    closedir(dirp);

    if (dirlist != NULL) {
        int j;
        /* -- sort file or directory list box data -- */
        qsort(dirlist, i, sizeof(void *), dircmp);
        /* ---- send sorted list to list box ---- */
        for (j = 0; j < i; j++) {
            SendMessage(lwnd,ADDTEXT,(PARAM)dirlist[j],0);
            free(dirlist[j]);
        }
        free(dirlist);
    }
    SendMessage(lwnd, SHOW_WINDOW, 0, 0);
    return TRUE;
}

BOOL BuildFileList(WINDOW wnd, char *fspec)
{
	return BuildList(wnd, fspec, FALSE);
}

void BuildDirectoryList(WINDOW wnd, char *fspec)
{
	BuildList(wnd, fspec, TRUE);
}

void BuildPathDisplay(WINDOW wnd)
{
    CTLWINDOW *ct = FindCommand(wnd->extension, ID_PATH,TEXT);
	if (ct != NULL)	{
		int len;
	    WINDOW lwnd = ct->wnd;
		CreatePath(path, "*.*", FALSE, FALSE);
		len = strlen(path);
		if (len > 3)
			path[len-1] = '\0';
       	SendMessage(lwnd,SETTEXT,(PARAM)path,0);
        SendMessage(lwnd, PAINT, 0, 0);
	}
}
