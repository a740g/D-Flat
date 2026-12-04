/* ---------- direct.c --------- */

#include "dflat.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>

#ifndef BCPP
#define FA_DIREC 0x10
#endif

/* Path component flags (DOS compatibility) */
#define DRIVE     0x01
#define DIRECTORY 0x02
#define FILENAME  0x04
#define EXTENSION 0x08

static char path[MAXPATH];
static char drive[MAXDRIVE] = " :";
static char dir[MAXDIR];
static char name[MAXFILE];
static char ext[MAXEXT];

/* POSIX-compatible replacement for DOS fnsplit */
static void posix_fnsplit(const char *path, char *drive, char *dir, char *name, char *ext)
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
static void posix_fnmerge(char *path, const char *drive, const char *dir, const char *name, const char *ext)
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
    unsigned currdrive;
    char currdir[MAXPATH+1];
    char *cp;

    if (!Change)    {
        /* ---- save the current drive and subdirectory ---- */
        currdrive = getdisk();
        getcwd(currdir, sizeof currdir);
        /* Remove drive letter if present (DOS-style path) */
        if (strlen(currdir) > 2 && currdir[1] == ':') {
            memmove(currdir, currdir+2, strlen(currdir+1));
        }
        cp = currdir+strlen(currdir)-1;
        if (*cp == '/' || *cp == '\\')
            *cp = '\0';
    }
    *drive = *dir = *name = *ext = '\0';
    posix_fnsplit(fspec, drive, dir, name, ext);
    if (!InclName)
        *name = *ext = '\0';
    *drive = toupper(*drive);
    if (*ext)
        cm |= EXTENSION;
    if (InclName && *name)
        cm |= FILENAME;
    if (*dir)
        cm |= DIRECTORY;
    if (*drive)
        cm |= DRIVE;
    if (cm & DRIVE)
        setdisk(*drive - 'A');
    else     {
        *drive = getdisk();
        *drive += 'A';
    }
    if (cm & DIRECTORY)    {
        cp = dir+strlen(dir)-1;
        if (*cp == '/' || *cp == '\\')
            *cp = '\0';
        chdir(dir);
    }
    getcwd(dir, sizeof dir);
    /* Remove drive letter if present */
    if (strlen(dir) > 2 && dir[1] == ':') {
        memmove(dir, dir+2, strlen(dir+1));
    }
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
        setdisk(currdrive);
        chdir(currdir);
    }
}

static int dircmp(const void *c1, const void *c2)
{
    return strcasecmp(*(char **)c1, *(char **)c2);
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

    if (ct == NULL)
        return FALSE;

    lwnd = ct->wnd;
    SendMessage(lwnd, CLEARTEXT, 0, 0);

    dirp = opendir(fspec ? fspec : ".");
    if (dirp == NULL)
        return FALSE;

    while ((dp = readdir(dirp)) != NULL) {
        struct stat statbuf;
        char full_path[MAXPATH];
        snprintf(full_path, sizeof(full_path), "%s/%s", fspec ? fspec : ".", dp->d_name);

        if (stat(full_path, &statbuf) != 0)
            continue;

        if (dirs) {
            /* Only directories, skip "." and ".." */
            if (!S_ISDIR(statbuf.st_mode))
                continue;
            if (strcmp(dp->d_name, ".") == 0 || strcmp(dp->d_name, "..") == 0)
                continue;
        } else {
            /* Only files */
            if (S_ISDIR(statbuf.st_mode))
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

void BuildDirectoryList(WINDOW wnd)
{
	BuildList(wnd, "*.*", TRUE);
}

void BuildDriveList(WINDOW wnd)
{
    CTLWINDOW *ct = FindCommand(wnd->extension, ID_DRIVE,LISTBOX);
    if (ct != NULL) {
        WINDOW lwnd = ct->wnd;
        SendMessage(lwnd, CLEARTEXT, 0, 0);

        /* On POSIX systems, we don't have drive letters.
           Just show the current directory as "C:" for compatibility */
        SendMessage(lwnd, ADDTEXT, (PARAM)"C:", 0);
        SendMessage(lwnd, SHOW_WINDOW, 0, 0);
    }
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
