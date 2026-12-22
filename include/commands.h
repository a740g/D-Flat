/* ---------------- commands.h ----------------- */

/*
 * Command values sent as the first parameter
 * in the COMMAND message.
 *
 * This enum lists ONLY library-reserved command IDs. Applications
 * must NOT add their own IDs here: define them locally in the
 * application at or above DF_FIRST_APP_COMMAND, e.g.
 *
 *     enum mycommands { MY_FIRST = DF_FIRST_APP_COMMAND,
 *                       MY_CUSTOM_CMD, ... };
 *
 * Command IDs are plain ints throughout the API (menu ActionId,
 * CTLWINDOW.command, COMMAND's p1), so application IDs need no
 * casts when passed to lib or DFWrap functions. C++ applications
 * may equally use 'enum class' or 'constexpr int' constants.
 *
 * CAVEAT: the SELECTION and CONTROL resource macros '#'-stringize
 * the ID argument into the 'help' field, which df_help_display uses as
 * the .hlp topic name. Pass a bare identifier that matches the
 * help topic (e.g. ID_SAVE), not a qualified name (Cmd::Save) or
 * a cast expression, or F1 help lookups will silently miss.
 */

#ifndef COMMANDS_H
#define COMMANDS_H

#ifdef __cplusplus
extern "C" {
#endif

enum commands {
    /* --------------- File menu ---------------- */
    ID_OPEN,
    ID_NEW,
    ID_SAVE,
    ID_SAVEAS,
    ID_CLOSE,
    ID_DELETEFILE,
    ID_EXIT,
    /* --------------- Edit menu ---------------- */
    ID_UPCASE,
    ID_DOWNCASE,
    ID_WORDCOUNT,
    ID_UNDO,
    ID_CUT,
    ID_COPY,
    ID_PASTE,
    ID_PARAGRAPH,
    ID_CLEAR,
    ID_DELETETEXT,
    /* --------------- Search Menu -------------- */
    ID_SEARCH,
    ID_REPLACE,
    ID_SEARCHNEXT,
    /* --------------- Utilities Menu ------------- */
    ID_CALENDAR,
    ID_ASCIITAB,
    /* -------------- Options menu -------------- */
    ID_INSERT,
    ID_WRAP,
    ID_LOG,
    ID_TABS,
    ID_DISPLAY,
    ID_SAVEOPTIONS,
    /* --------------- Window menu -------------- */
    ID_CLOSEALL,
    ID_WINDOW,
    ID_MOREWINDOWS,
    /* --------------- Help menu ---------------- */
    ID_HELPHELP,
    ID_EXTHELP,
    ID_KEYSHELP,
    ID_HELPINDEX,
    ID_ABOUT,
    ID_ABOUTDFP,
    /* --------------- System menu -------------- */
    ID_SYSRESTORE,
    ID_SYSMOVE,
    ID_SYSSIZE,
    ID_SYSMINIMIZE,
    ID_SYSMAXIMIZE,
    ID_SYSCLOSE,
    /* ---- FileOpen and SaveAs dialog boxes ---- */
    ID_FILENAME,
    ID_FILES,
    ID_DIRECTORY,
    ID_PATH,
    ID_FILETYPE,
    /* ----- Search and Replace dialog boxes ---- */
    ID_SEARCHFOR,
    ID_REPLACEWITH,
    ID_MATCHCASE,
    ID_REPLACEALL,
    /* ----------- Windows dialog box ----------- */
    ID_WINDOWLIST,
    /* --------- generic command buttons -------- */
    ID_OK,
    ID_CANCEL,
    ID_HELP,
    /* -------------- TabStops menu ------------- */
    ID_TAB0,
    ID_TAB2,
    ID_TAB4,
    ID_TAB6,
    ID_TAB8,
    /* ------------ Display dialog box ---------- */
    ID_BORDER,
    ID_TITLE,
    ID_STATUSBAR,
    ID_TEXTURE,
    ID_RESIZABLE,
    ID_COLOR,
    ID_MONO,
    ID_REVERSE,
    /* ------------- Log dialog box ------------- */
    ID_LOGLIST,
    ID_LOGGING,
    /* ------------ HelpBox dialog box ---------- */
    ID_HELPTEXT,
    ID_BACK,
    ID_PREV,
    ID_NEXT,
    /* ----------- df_msgbox_input dialog box ------------ */
    ID_INPUTTEXT,
    /* ------------- Display dialog box zoom group ------------- */
    ID_ZOOM1,
    ID_ZOOM2,
    ID_ZOOM3
};

/* First command ID available to applications. Library IDs occupy
   the range below this value; keep app IDs at or above it. The
   value is far above the current library range and leaves room
   for library growth. */
#define DF_FIRST_APP_COMMAND 0x8000


#ifdef __cplusplus
}
#endif

#endif
