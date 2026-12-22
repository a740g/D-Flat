/* --------------- edit.cpp ------------
   D-Flat Edit - FreeDOS-Edit-style multi-document editor built on
   the DFWrap wrapper classes (include/dfwrap.h): multiple document
   EDITBOX windows under one application
   window, with File/Edit/Search/Utilities/Options/Window/Help
   menus.

   Differences from the C version:
   - EditApp : dfApplication, EditDoc : dfWindow (message/command
     dispatch through the wrapper's virtual overrides)
   - document windows are tracked in a list so their wrapper
     objects can be reclaimed after CLOSE_WINDOW frees the window
   - SelectFile skips non-document children and NULL extensions
     (the C version could dereference NULL ->extension)
   - NameComponent also treats '/' as a separator (POSIX paths)
   - file I/O uses std::string buffers instead of raw char* math
   ---------------------------------------------------- */

/* Standard C++ headers come first: system.h defines a df_swap(&a, &b)
   macro that collides with std::vector's member functions if the
   C headers are seen first. */
#include "df_screen.h"
#include "dfwrap.h"
#include <dirent.h>
#include <string>
#include <strings.h>
#include <sys/stat.h>
#include <vector>

static const char Untitled[] = "Untitled";
static int wndpos;

/* File-dialog "Files of type" list; the first entry also becomes
   the initial filter. ";" separates alternatives matched by
   specmatch. */
static const char *FileFilters[] = {"*.txt;*.md;*.log", "*.*", nullptr};
extern MBAR EditMenu;
extern "C" void df_calendar_open(WINDOW);
extern "C" void df_ascii_table(WINDOW);

static char UsageText[] = "D-Flat Edit " VERSION ".\n\n"
                          "Syntax: edit [/B] [/I] [/R] [/?] [file(s)]\n"
                          "  /B     Force monochrome mode\n"
                          "  /I     Use inverse color scheme\n"
                          "  /R     Open all files read-only (viewer mode)\n"
                          "  /?     Display this help message\n"
                          "  [file] Specify file(s) to load.\n"
                          "         Wildcards can be used here.\n"
                          "         A name that does not exist opens a new\n"
                          "         untitled document bound to that name.\n";

/* the Tabs cascade label is updated in place by FixTabMenu */
static char EditTabsTitle[] = "~Tabs ( )";

/* Several dflat.h prototypes still take char*; the library does not
   write through these arguments, so casting literals is safe. */
static char *cx(const char *s) {
    return const_cast<char *>(s);
}

/* -- point to the name component of a file specification -- */
static std::string NameComponent(const std::string &path) {
    size_t p = path.find_last_of("\\/:");
    return (p == std::string::npos) ? path : path.substr(p + 1);
}

/* ---------------- the document window ----------------
   One EditDoc per open document. The underlying D-Flat window is
   an EDITBOX; m_Wnd->extension holds the document's file path
   (NULL for untitled buffers), exactly like the C version. */
class EditDoc : public dfWindow {
  public:
    EditDoc(const std::string &title, int x, int y);
    const char *FilePath() const;
    void SetFilePath(const std::string &path);

    bool IsModified() const {
        return m_Wnd != nullptr && m_Wnd->TextChanged;
    }

    void MarkSaved() {
        if (m_Wnd != nullptr)
            m_Wnd->TextChanged = false;
    }

    void Load();
    void ShowPosition();

  protected:
    MAPDEF(dfWindow)
    CMDDEF(dfWindow)
  private:
    bool OnSetFocus();
    bool OnCursor();
    bool OnCloseWindow();
    bool OnHelp();
    bool OnWrapCmd();
    bool OnInsertCmd();
};

/* ---------------- the application window ---------------- */
class EditApp : public dfApplication {
  public:
    explicit EditApp(const std::string &ttl);
    ~EditApp() override;
    void NewFile(const std::string &name);
    void SelectFile();
    void PadWindow(const std::string &path);
    void DropFile(const std::string &path);

  protected:
    MAPDEF(dfApplication)
    CMDDEF(dfApplication)
  private:
    std::vector<EditDoc *> m_docs;
    EditDoc *FocusedDoc();
    void OpenPadWindow(const std::string &fileName, const std::string &newName);
    void SaveFile(EditDoc *doc, bool saveAs);
    void CloseFocusedDoc();
    void SweepDocs();
    void FixTabMenu();
    bool OnScreenResized();
    /* DispatchDFMessage/DispatchDFCommand are defined manually
       (not via MSGMAP/CMDMAP) so SweepDocs() can run before every
       dispatch: closed document wrappers are reclaimed as soon as
       their CLOSE_WINDOW dispatch has fully unwound. */
};

MSGMAP(EditDoc)
MSG(SETFOCUS, OnSetFocus)
MSG(KEYBOARD_CURSOR, OnCursor)
MSG(CLOSE_WINDOW, OnCloseWindow)
ENDMAP

CMDMAP(EditDoc)
CMD(ID_HELP, OnHelp)
CMD(ID_WRAP, OnWrapCmd)
CMD(ID_INSERT, OnInsertCmd)
ENDCMD

EditDoc::EditDoc(const std::string &title, int x, int y)
    : dfWindow(EDITBOX, title, Rect(x, y, 10, 40), nullptr,
               SHADOW | MINMAXBOX | CONTROLBOX | VSCROLLBAR | HSCROLLBAR | MOVEABLE | HASBORDER | SIZEABLE | MULTILINE) {}

const char *EditDoc::FilePath() const {
    return m_Wnd != nullptr ? static_cast<const char *>(m_Wnd->extension) : nullptr;
}

void EditDoc::SetFilePath(const std::string &path) {
    if (m_Wnd->extension != nullptr) {
        free(m_Wnd->extension);
        m_Wnd->extension = nullptr;
    }
    if (!path.empty()) {
        m_Wnd->extension = df_malloc(path.size() + 1);
        strcpy(static_cast<char *>(m_Wnd->extension), path.c_str());
    }
}

/* --- Load the file into the editor text buffer,
       offering to expand tabs at the configured width --- */
void EditDoc::Load() {
    const char *path = FilePath();
    if (path == nullptr || strcmp(path, Untitled) == 0) {
        SendMessage(SETTEXT, reinterpret_cast<PARAM>(""), 0);
        return;
    }

    FILE *fp = fopen(path, "rt");
    if (fp == nullptr) {
        std::string shown = strlen(path) > 120 ? "file" : path;
        std::string msg = "Could not load " + shown;
        df_msgbox_error(cx(msg.c_str()));
        return;
    }

    WINDOW wwnd = df_watch_icon();
    std::string raw;
    char chunk[8192];
    size_t n;
    while ((n = fread(chunk, 1, sizeof chunk, fp)) > 0) {
        df_msg_handshake(); /* let messages flow */
        raw.append(chunk, n);
    }
    fclose(fp);

    /* The expand-tabs prompt is asked once, on the first file that
       contains a tab; the decision then applies to the whole file. */
    int expandTabs = -1;
    if (df_config()->Tabs > 1 && raw.find('\t') != std::string::npos) {
        std::string shown = strlen(path) > 120 ? "file" : path;
        ::df_msg_send(wwnd, CLOSE_WINDOW, 0, 0);
        std::string tMsg = "Tabs detected in\n" + shown + "\nExpand them at tab width " + std::to_string(df_config()->Tabs) + "?";
        expandTabs = df_msgbox_yes_no(cx(tMsg.c_str())) ? 1 : 0;
        wwnd = df_watch_icon();
    }

    std::string out;
    out.reserve(raw.size() + raw.size() / 4);
    int theColumn = 0;
    for (char ch : raw) {
        switch (ch) {
        case '\r':
        case '\n':
            out += ch;
            theColumn = 0;
            break;
        case '\t':
            if (expandTabs == 1) {
                /* pad with spaces out to the next tab stop */
                int j = df_config()->Tabs - (theColumn % df_config()->Tabs);
                out.append(static_cast<size_t>(j), ' ');
                theColumn += j;
            } else {
                out += ch;
                theColumn++;
            }
            break;
        default:
            out += ch;
            theColumn++;
        }
    }

    SendMessage(SETTEXT, reinterpret_cast<PARAM>(out.c_str()), 0);
    ::df_msg_send(wwnd, CLOSE_WINDOW, 0, 0);
}

/* ------ display the row and column in the statusbar ------ */
void EditDoc::ShowPosition() {
    char status[64];
    const char *ins = m_Wnd->InsertMode ? "INS " : "OVER";
    char mod = df_config()->ReadOnly ? 'R' : (m_Wnd->TextChanged ? '*' : ' ');

    if (df_window_width(m_Wnd) < 50) /* auto-condense */
        snprintf(status, sizeof status, "%c %c Li:%d Co:%d", mod, ins[0], m_Wnd->CurrLine + 1, m_Wnd->CurrCol + 1);
    else
        snprintf(status, sizeof status, "%c %4s  Line: %4d  Col: %3d ", mod, ins, m_Wnd->CurrLine + 1, m_Wnd->CurrCol + 1);
    ::df_msg_send(df_window_parent(m_Wnd), ADDSTATUS, reinterpret_cast<PARAM>(status), 0);
}

/* ----- window processing for the document editboxes ----- */
bool EditDoc::OnSetFocus() {
    if (p1) {
        m_Wnd->InsertMode = ::df_menu_get_toggle(&EditMenu, ID_INSERT);
        m_Wnd->WordWrapMode = ::df_menu_get_toggle(&EditMenu, ID_WRAP);
    }
    /* base dispatch must run between the pre- and post-work, so it
       is invoked here and the handler reports "handled" */
    DispatchBaseDFMessage(SETFOCUS);
    if (!p1)
        ::df_msg_send(df_window_parent(m_Wnd), ADDSTATUS, 0, 0);
    else
        ShowPosition();
    return false;
}

bool EditDoc::OnCursor() {
    DispatchBaseDFMessage(KEYBOARD_CURSOR);
    ShowPosition();
    return false;
}

bool EditDoc::OnCloseWindow() {
    if (m_Wnd->TextChanged) {
        std::string prompt = std::string("             The file\n            '") + (df_window_title(m_Wnd) != nullptr ? df_window_title(m_Wnd) : "") +
                             "'\nhas not been saved yet.  Save it now?";
        bool saveAs = false;
        for (;;) {
            SendMessage(SETFOCUS, true, 0);
            if (!df_msgbox_yes_no(cx(prompt.c_str())))
                break;
            ::df_msg_send(df_window_parent(m_Wnd), COMMAND, saveAs ? ID_SAVEAS : ID_SAVE, 0);
            if (!m_Wnd->TextChanged)
                break;
            df_msgbox_error(cx("File could not be saved! Try to save elsewhere."));
            saveAs = true;
        }
    }
    wndpos = 0;
    if (m_Wnd->extension != nullptr) {
        free(m_Wnd->extension);
        m_Wnd->extension = nullptr;
    }
    return true; /* map dispatches CLOSE_WINDOW to the class proc */
}

bool EditDoc::OnHelp() {
    df_help_display(m_Wnd, cx("MEMOPADDOC"));
    return false;
}

bool EditDoc::OnWrapCmd() {
    ::df_msg_send(df_window_parent(m_Wnd), COMMAND, ID_WRAP, 0);
    m_Wnd->WordWrapMode = df_config()->WordWrap;
    return false;
}

bool EditDoc::OnInsertCmd() {
    ::df_msg_send(df_window_parent(m_Wnd), COMMAND, ID_INSERT, 0);
    m_Wnd->InsertMode = df_config()->InsertMode;
    ::df_msg_send(nullptr, SHOW_CURSOR, m_Wnd->InsertMode, 0);
    return false;
}

EditApp::EditApp(const std::string &ttl) : dfApplication(ttl, EditMenu) {
    /* dfApplication already ran df_config_load() before df_window_create;
       main() has applied any /B /I /R command-line overrides to
       cfg by now, so the CREATE_WINDOW colors/options are right. */
    if (df_config()->InsertMode)
        df_menu_set_toggle(ID_INSERT);
    if (df_config()->WordWrap)
        df_menu_set_toggle(ID_WRAP);
    FixTabMenu();
    /* mirror the C examples' explicit post-creation priming */
    SendMessage(PAINT, 0, 0);
    SendMessage(SHOW_WINDOW, 0, 0);
}

EditApp::~EditApp() {
    for (EditDoc *d : m_docs)
        delete d;
}

/* Delete wrapper objects whose D-Flat windows have already been
   freed by CLOSE_WINDOW. Safe to run at any dispatch boundary:
   a document still inside its own wndproc always has a live m_Wnd,
   so it can never be swept mid-dispatch. */
void EditApp::SweepDocs() {
    for (auto it = m_docs.begin(); it != m_docs.end();) {
        if ((*it)->Wnd() == nullptr) {
            delete *it;
            it = m_docs.erase(it);
        } else
            ++it;
    }
}

bool EditApp::DispatchDFMessage(MESSAGE msg) {
    SweepDocs();
    if (msg == SCREEN_RESIZED)
        return OnScreenResized();
    return DispatchBaseDFMessage(msg);
}

bool EditApp::DispatchDFCommand(int cmd) {
    SweepDocs();
    switch (cmd) {
    case ID_NEW:
        NewFile("");
        break;
    case ID_OPEN:
        SelectFile();
        break;
    case ID_SAVE:
        SaveFile(FocusedDoc(), false);
        break;
    case ID_SAVEAS:
        SaveFile(FocusedDoc(), true);
        break;
    case ID_CLOSE:
        CloseFocusedDoc();
        break;
    case ID_WRAP:
        df_config()->WordWrap = df_menu_get_toggle(ID_WRAP) ? true : false;
        break;
    case ID_INSERT:
        df_config()->InsertMode = df_menu_get_toggle(ID_INSERT) ? true : false;
        break;
    case ID_TAB0:
        df_config()->Tabs = 1; /* raw tab type-through mode */
        FixTabMenu();
        break;
    case ID_TAB2:
        df_config()->Tabs = 2;
        FixTabMenu();
        break;
    case ID_TAB4:
        df_config()->Tabs = 4;
        FixTabMenu();
        break;
    case ID_TAB6:
        df_config()->Tabs = 6;
        FixTabMenu();
        break;
    case ID_TAB8:
        df_config()->Tabs = 8;
        FixTabMenu();
        break;
    case ID_CALENDAR:
        df_calendar_open(m_Wnd);
        break;
    case ID_ASCIITAB:
        df_ascii_table(m_Wnd);
        break;
    case ID_ABOUT:
        df_msgbox_show(cx("About D-Flat Edit"), cx("  \xDA\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xBF\n"
                                                   "  \xB3    \xDC\xDC\xDC   \xDC\xDC\xDC     \xDC    \xB3\n"
                                                   "  \xB3    \xDB  \xDB  \xDB  \xDB    \xDB    \xB3\n"
                                                   "  \xB3    \xDB  \xDB  \xDB  \xDB    \xDB    \xB3\n"
                                                   "  \xB3    \xDB  \xDB  \xDB  \xDB \xDB  \xDB    \xB3\n"
                                                   "  \xB3    \xDF\xDF\xDF   \xDF\xDF\xDF   \xDF\xDF     \xB3\n"
                                                   "  \xC0\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xD9\n"
                                                   "D-Flat Edit is a multiple\n"
                                                   "document text editor for the\n"
                                                   "D-Flat windowing library,\n"
                                                   "modeled on FreeDOS Edit."));
        break;
    case ID_ABOUTDFP:
        df_msgbox_show(cx("About D-Flat"), cx("D-Flat is a public domain C\n"
                                              "language library implementing\n"
                                              "the SAA/CUA interface,\n"
                                              "originally published in\n"
                                              "Dr. Dobb's Journal.\n"
                                              "This port runs on the D-Flat\n"
                                              "platform layer."));
        break;
    default:
        return DispatchBaseDFCommand(cmd);
    }
    return false; /* command consumed; do not reach df_application_wndproc */
}

/* The document window that currently has focus, as an EditDoc.
   Returns nullptr when focus is on a non-document window (menu
   bar, status bar, dialog) or a document not created through
   the wrapper. */
EditDoc *EditApp::FocusedDoc() {
    if (df_window_state()->focus == nullptr || df_window_class(df_window_state()->focus) != EDITBOX)
        return nullptr;
    return static_cast<EditDoc *>(df_window_state()->focus->wrapper);
}

/* canonicalize a possibly-relative path to a normalized absolute
   path, so document extensions match the full paths returned by
   the file dialogs */
static std::string CanonicalPath(const std::string &p) {
    char rp[MAXPATH + 1];
    if (!df_path_is_absolute(p.c_str())) {
        char cwd[MAXPATH + 1];
        getcwd(cwd, sizeof cwd);
        df_path_normalize(cwd);
        df_path_join(rp, sizeof rp, cwd, p.c_str());
    } else
        snprintf(rp, sizeof rp, "%s", p.c_str());
    df_path_normalize(rp);
    return rp;
}

/* --- open a document window and load a file --- */
void EditApp::OpenPadWindow(const std::string &fileName, const std::string &newName) {
    bool isUntitled = (fileName == Untitled);
    std::string title = fileName;
    std::string path = fileName;
    std::string newPath = newName;

    if (!isUntitled) {
        path = CanonicalPath(fileName);
        FILE *f = fopen(path.c_str(), "rb");
        if (f == nullptr) {
            std::string msg = "No such file:\n" + fileName;
            df_msgbox_error(cx(msg.c_str()));
            return;
        }
        fclose(f);
        title = NameComponent(path);
    }
    if (!newPath.empty()) {
        newPath = CanonicalPath(newPath);
        title = NameComponent(newPath);
    }

    WINDOW wwnd = df_watch_icon();
    wndpos += 2;
    if (wndpos == 20)
        wndpos = 2;

    EditDoc *doc = new EditDoc(title, (wndpos - 1) * 2, wndpos);
    m_docs.push_back(doc);

    if (df_config()->ReadOnly) /* viewer mode */
        doc->SetAttribute(READONLY);

    if (!newPath.empty()) {
        /* command-line new file: extension holds the target
           name but nothing is loaded */
        doc->SetFilePath(newPath);
    } else if (!isUntitled) {
        doc->SetFilePath(path);
        doc->Load();
    }

    ::df_msg_send(wwnd, CLOSE_WINDOW, 0, 0);
    doc->SetFocus();
    doc->Maximize();
}

/* The New command. Open an empty editor window; when name is
   given the document is untitled but bound to that name, so the
   first save writes there without a Save As dialog. */
void EditApp::NewFile(const std::string &name) {
    OpenPadWindow(Untitled, name);
}

/* Open a file dropped onto the OS window: focus it if a document
   for it is already open, otherwise open a new document window. */
void EditApp::DropFile(const std::string &fileName) {
    std::string path = CanonicalPath(fileName);
    for (WINDOW c = df_window_first_child(m_Wnd); c != nullptr; c = df_window_next_sibling(c)) {
        const char *ext = static_cast<const char *>(c->extension);
        if (ext != nullptr && df_window_class(c) == EDITBOX && strcasecmp(path.c_str(), ext) == 0) {
            ::df_msg_send(c, SETFOCUS, true, 0);
            ::df_msg_send(c, RESTORE, 0, 0);
            return;
        }
    }
    OpenPadWindow(fileName, "");
}

/* --- The Open... command. Select a file --- */
void EditApp::SelectFile() {
    char FileName[MAXPATH];
    FileName[0] = '\0';

    FILEDLGOPTS o = {};
    o.FileSpec = "*.txt;*.md;*.log";
    o.Filters = FileFilters;
    o.Result = FileName;
    o.ResultLen = sizeof FileName;
    if (!df_file_dialog(&o))
        return;

    /* See if the document is already in a window. Only EDITBOX
       children can match, and untitled documents have a NULL
       extension - the C version dereferenced it unconditionally. */
    for (WINDOW c = df_window_first_child(m_Wnd); c != nullptr; c = df_window_next_sibling(c)) {
        const char *ext = static_cast<const char *>(c->extension);
        if (ext != nullptr && df_window_class(c) == EDITBOX && strcasecmp(FileName, ext) == 0) {
            ::df_msg_send(c, SETFOCUS, true, 0);
            ::df_msg_send(c, RESTORE, 0, 0);
            return;
        }
    }

    OpenPadWindow(FileName, "");
}

/* ------ open text files and put them into editboxes ----- */
void EditApp::PadWindow(const std::string &fileName) {
    DIR *dirp;
    struct dirent *dp;
    struct stat statbuf;
    char path[MAXPATH + 1];
    char *cp;

    df_path_create(path, cx(fileName.c_str()), false, false);
    cp = path + strlen(path);
    df_path_create(path, cx(fileName.c_str()), true, false);

    /* a plain file argument opens that file directly */
    if (stat(fileName.c_str(), &statbuf) == 0 && S_ISREG(statbuf.st_mode)) {
        OpenPadWindow(fileName, "");
        return;
    }

    dirp = opendir(path);
    if (dirp == nullptr)
        return;

    while ((dp = readdir(dirp)) != nullptr) {
        char full_path[MAXPATH + 257];
        if (strlen(path) + strlen(dp->d_name) + 2 <= sizeof full_path)
            snprintf(full_path, sizeof full_path, "%s/%s", path, dp->d_name);
        else
            continue;

        if (stat(full_path, &statbuf) != 0)
            continue;
        if (!S_ISREG(statbuf.st_mode))
            continue;

        strcpy(cp, dp->d_name);
        OpenPadWindow(path, "");
    }

    closedir(dirp);
}

/* ---------- save a file to disk ------------ */
void EditApp::SaveFile(EditDoc *doc, bool saveAs) {
    if (doc == nullptr)
        return;
    WINDOW wnd = doc->Wnd();

    for (;;) {
        if (doc->FilePath() == nullptr || saveAs) {
            char FileName[MAXPATH];
            FileName[0] = '\0';

            FILEDLGOPTS o = {};
            o.FileSpec = "*.txt;*.md;*.log";
            o.Filters = FileFilters;
            o.SaveMode = true;
            o.Result = FileName;
            o.ResultLen = sizeof FileName;
            if (!df_file_dialog(&o)) {
                df_msgbox_error(cx("No name given - not saved."));
                return;
            }
            doc->SetFilePath(FileName);
            df_window_add_title(wnd, NameComponent(FileName).c_str());
            doc->SendMessage(BORDER);
        }

        const char *path = doc->FilePath();
        if (path == nullptr)
            return;

        WINDOW mwnd = df_msgbox_momentary(cx("Saving..."));
        FILE *fp = fopen(path, "wt");
        if (fp != nullptr) {
            const char *text = df_window_text(wnd);
            size_t howmuch = text != nullptr ? strlen(text) : 0;
            size_t written = fwrite(text != nullptr ? text : "", 1, howmuch, fp);
            fclose(fp);
            ::df_msg_send(mwnd, CLOSE_WINDOW, 0, 0);
            if (written == howmuch) {
                doc->MarkSaved();
                return;
            }
            if (!df_msgbox_yes_no(cx("Write error. Try again?")))
                return;
        } else {
            ::df_msg_send(mwnd, CLOSE_WINDOW, 0, 0);
            std::string shown = strlen(path) > 120 ? "file" : path;
            std::string fMsg = "Could not save " + shown + ", try again?";
            if (!df_msgbox_yes_no(cx(fMsg.c_str())))
                return;
        }
        saveAs = true; /* retry asks for a new place */
    }
}

void EditApp::CloseFocusedDoc() {
    if (df_window_state()->focus != nullptr)
        ::df_msg_send(df_window_state()->focus, CLOSE_WINDOW, 0, 0);
    df_list_skip_app_controls();
}

void EditApp::FixTabMenu() {
    char *cp = df_menu_get_command_text(&EditMenu, ID_TABS);
    if (cp != nullptr) {
        cp = strchr(cp, '(');
        if (cp != nullptr) {
            *(cp + 1) = df_config()->Tabs > 1 ? static_cast<char>(df_config()->Tabs + '0') : '-';
            if (df_window_state()->focus != nullptr && df_window_class(df_window_state()->focus) == POPDOWNMENU)
                ::df_msg_send(df_window_state()->focus, PAINT, 0, 0);
        }
    }
}

/* --------- SCREEN_RESIZED Message --------- */
bool EditApp::OnScreenResized() {
    /* let the application window resize first (menu/status bars
       are rebuilt by the library), then scale the document
       windows to the new client area */
    RECT oldcr = df_rect_client(m_Wnd);
    DispatchBaseDFMessage(SCREEN_RESIZED);
    RECT newcr = df_rect_client(m_Wnd);
    int ocw = df_rect_width(oldcr), och = df_rect_height(oldcr);
    int ncw = df_rect_width(newcr), nch = df_rect_height(newcr);
    if (ocw > 0 && och > 0 && (ocw != ncw || och != nch)) {
        for (WINDOW c = df_window_first_child(m_Wnd); c != nullptr; c = df_window_next_sibling(c)) {
            if (df_window_class(c) == EDITBOX) {
                int nl = df_rect_left(newcr) + (df_window_left(c) - df_rect_left(oldcr)) * ncw / ocw;
                int nt = df_rect_top(newcr) + (df_window_top(c) - df_rect_top(oldcr)) * nch / och;
                int nw = df_window_width(c) * ncw / ocw;
                int nh = df_window_height(c) * nch / och;
                if (nw < 10)
                    nw = 10;
                if (nh < 5)
                    nh = 5;
                if (nl < df_rect_left(newcr))
                    nl = df_rect_left(newcr);
                if (nt < df_rect_top(newcr))
                    nt = df_rect_top(newcr);
                if (nl + nw > df_rect_right(newcr) + 1)
                    nw = df_rect_right(newcr) + 1 - nl;
                if (nt + nh > df_rect_bottom(newcr) + 1)
                    nh = df_rect_bottom(newcr) + 1 - nt;
                if (nw >= 10 && nh >= 5) {
                    ::df_msg_send(c, MOVE, nl, nt);
                    ::df_msg_send(c, SIZE, nl + nw - 1, nt + nh - 1);
                }
            }
        }
    }
    return false; /* base dispatch already ran */
}

/* ---------------- the Edit menu bar ----------------
   Same layout as the C version's EditMenu. */
DEFMENU(EditMenu)
/* --------------- the File popdown menu ----------------*/
POPDOWN("~File", PrepFileMenu, "Read/write files")
SELECTION("~New", ID_NEW, CTRL_N, 0)
SELECTION("~Open...", ID_OPEN, CTRL_O, 0)
SEPARATOR
SELECTION("~Save", ID_SAVE, CTRL_S, INACTIVE)
SELECTION("Save ~as...", ID_SAVEAS, 0, INACTIVE)
SELECTION("~Close", ID_CLOSE, 0, INACTIVE)
SEPARATOR
SELECTION("E~xit", ID_EXIT, ALT_X, 0)
ENDPOPDOWN

/* --------------- the Edit popdown menu ----------------*/
POPDOWN("~Edit", PrepEditMenu, "Clipboard, delete text, paragraph")
SELECTION("~Undo", ID_UNDO, CTRL_Z, INACTIVE)
SEPARATOR
SELECTION("Cu~t", ID_CUT, CTRL_X, INACTIVE)
SELECTION("~Copy", ID_COPY, CTRL_C, INACTIVE)
SELECTION("~Paste", ID_PASTE, CTRL_V, INACTIVE)
SEPARATOR
SELECTION("Cl~ear", ID_CLEAR, 0, INACTIVE)
SELECTION("~Delete", ID_DELETETEXT, DEL, INACTIVE)
SEPARATOR
SELECTION("Pa~ragraph", ID_PARAGRAPH, CTRL_R, INACTIVE)
SELECTION("Upc~ase Block", ID_UPCASE, 0, INACTIVE)
SELECTION("Do~wncase Block", ID_DOWNCASE, 0, INACTIVE)
SELECTION("Stats of ~Block", ID_WORDCOUNT, 0, 0)
ENDPOPDOWN

/* --------------- the Search popdown menu ----------------*/
POPDOWN("~Search", PrepSearchMenu, "Search and replace")
SELECTION("~Search...", ID_SEARCH, CTRL_F, INACTIVE)
SELECTION("~Replace...", ID_REPLACE, 0, INACTIVE)
SELECTION("~Next", ID_SEARCHNEXT, F3, INACTIVE)
ENDPOPDOWN

/* ------------ the Utilities popdown menu --------------- */
POPDOWN("~Utilities", NULL, "Utility programs")
SELECTION("~Calendar", ID_CALENDAR, 0, 0)
SELECTION("~ASCII table", ID_ASCIITAB, 0, 0)
ENDPOPDOWN

/* ------------- the Options popdown menu ---------------*/
POPDOWN("~Options", NULL, "Editor and display options")
SELECTION("~Display...", ID_DISPLAY, 0, 0)
SEPARATOR
SELECTION("~Log messages", ID_LOG, ALT_L, 0)
SEPARATOR
SELECTION("~Insert", ID_INSERT, INS, TOGGLE)
SELECTION("~Word wrap", ID_WRAP, 0, TOGGLE)
SELECTION(EditTabsTitle, ID_TABS, 0, CASCADED)
SEPARATOR
SELECTION("~Save options", ID_SAVEOPTIONS, 0, 0)
ENDPOPDOWN

/* --------------- the Window popdown menu --------------*/
POPDOWN("~Window", df_app_prep_window_menu, "Select/close document windows")
SELECTION(NULL, ID_CLOSEALL, 0, 0)
SEPARATOR
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
SELECTION("~More Windows...", ID_MOREWINDOWS, 0, 0)
SELECTION(NULL, ID_WINDOW, 0, 0)
ENDPOPDOWN

/* --------------- the Help popdown menu ----------------*/
POPDOWN("~Help", NULL, "Get help")
SELECTION("~Help for help...", ID_HELPHELP, 0, 0)
SELECTION("~Extended help...", ID_EXTHELP, 0, 0)
SELECTION("~Keys help...", ID_KEYSHELP, 0, 0)
SELECTION("Help ~index...", ID_HELPINDEX, 0, 0)
SEPARATOR
SELECTION("~About Edit...", ID_ABOUT, 0, 0)
SELECTION("About ~D-Flat...", ID_ABOUTDFP, 0, 0)
ENDPOPDOWN

/* ----- cascaded pulldown from Tabs... above ----- */
CASCADED_POPDOWN(ID_TABS, NULL)
SELECTION("raw tabs ~0", ID_TAB0, 0, 0)
SELECTION("tab size ~2", ID_TAB2, 0, 0)
SELECTION("tab size ~4", ID_TAB4, 0, 0)
SELECTION("tab size ~6", ID_TAB6, 0, 0)
SELECTION("tab size ~8", ID_TAB8, 0, 0)
ENDPOPDOWN

ENDMENU

/* Prep....Menu are called to activate drop-downs in the main menu
   bar. They need C linkage to match the Menu::PrepMenu field. */
extern "C" void PrepFileMenu(void *w, struct Menu *mnu) {
    WINDOW wnd = static_cast<WINDOW>(w);

    if (mnu != nullptr) {
    }; /* unused parameter! */

    df_menu_deactivate(&EditMenu, ID_SAVE);
    df_menu_deactivate(&EditMenu, ID_SAVEAS);
    df_menu_deactivate(&EditMenu, ID_CLOSE);

    if (df_config()->ReadOnly) { /* viewer mode */
        df_menu_deactivate(&EditMenu, ID_NEW);
    }

    if (wnd != nullptr && df_window_class(wnd) == EDITBOX) {
        if (df_window_is_multiline(wnd)) {
            if (!df_config()->ReadOnly) {
                df_menu_activate(&EditMenu, ID_SAVE);
                df_menu_activate(&EditMenu, ID_SAVEAS);
            }
            df_menu_activate(&EditMenu, ID_CLOSE);
        }
    }
}

extern "C" void PrepSearchMenu(void *w, struct Menu *mnu) {
    WINDOW wnd = static_cast<WINDOW>(w);

    if (mnu != nullptr) {
    }; /* unused parameter! */

    df_menu_deactivate(&EditMenu, ID_SEARCH);
    df_menu_deactivate(&EditMenu, ID_REPLACE);
    df_menu_deactivate(&EditMenu, ID_SEARCHNEXT);

    if (wnd != nullptr && df_window_class(wnd) == EDITBOX) {
        if (df_window_is_multiline(wnd)) {
            df_menu_activate(&EditMenu, ID_SEARCH);
            if (!df_config()->ReadOnly) {
                df_menu_activate(&EditMenu, ID_REPLACE);
            }
            df_menu_activate(&EditMenu, ID_SEARCHNEXT);
        }
    }
}

extern "C" void PrepEditMenu(void *w, struct Menu *mnu) {
    WINDOW wnd = static_cast<WINDOW>(w);

    if (mnu != nullptr) {
    }; /* unused parameter! */

    df_menu_deactivate(&EditMenu, ID_CUT);
    df_menu_deactivate(&EditMenu, ID_COPY);
    df_menu_deactivate(&EditMenu, ID_CLEAR);
    df_menu_deactivate(&EditMenu, ID_DELETETEXT);
    df_menu_deactivate(&EditMenu, ID_PARAGRAPH);
    df_menu_deactivate(&EditMenu, ID_PASTE);
    df_menu_deactivate(&EditMenu, ID_UNDO);
    df_menu_deactivate(&EditMenu, ID_UPCASE);
    df_menu_deactivate(&EditMenu, ID_DOWNCASE);
    df_menu_deactivate(&EditMenu, ID_WORDCOUNT);
    if (wnd != nullptr && df_window_class(wnd) == EDITBOX) {
        if (df_window_is_multiline(wnd)) {
            df_menu_activate(&EditMenu, ID_WORDCOUNT);
            if (!df_config()->ReadOnly) { /* viewer mode */

                if (df_window_text_block_marked(wnd)) {
                    df_menu_activate(&EditMenu, ID_CUT);
                    df_menu_activate(&EditMenu, ID_COPY);
                    df_menu_activate(&EditMenu, ID_CLEAR);
                    df_menu_activate(&EditMenu, ID_DELETETEXT);
                    df_menu_activate(&EditMenu, ID_UPCASE);
                    df_menu_activate(&EditMenu, ID_DOWNCASE);
                }
                df_menu_activate(&EditMenu, ID_PARAGRAPH);
                if (!df_window_test_attrib(wnd, READONLY) && df_clipboard_has_text())
                    df_menu_activate(&EditMenu, ID_PASTE);
                if (wnd->DeletedText != nullptr)
                    df_menu_activate(&EditMenu, ID_UNDO);
            }
        } /* editable non-empty EDITBOX */
    }
}

/* df_screen drop callback trampoline: routes native file drops to
   the single application instance */
static EditApp *s_dropApp = nullptr;

static void OnDropFile(const char *path) {
    if (s_dropApp != nullptr && path != nullptr)
        s_dropApp->DropFile(path);
}

int main(int argc, char *argv[]) {
    std::vector<char *> fileargs(argc > 0 ? argc : 1);
    std::vector<char *> optargs(argc > 0 ? argc : 1);
    int nopts, nfiles, i;

    /* Initialize VGA emulation first */
    if (!df_screen_init("D-Flat Edit"))
        return 1;

    if (!df_msg_init())
        return 1;

    df_app_state()->args = argv;
    strcpy(df_app_state()->name, "edit");
    ::df_config_load();

    /* split /options from file arguments and apply them */
    nopts = df_app_classify_args(argc, argv, fileargs.data(), optargs.data());
    nfiles = argc - 1 - nopts;
    for (i = 0; i < nopts; i++) {
        char optmsg[512];
        switch (toupper(static_cast<unsigned char>(optargs[i][0]))) {
        case 'R':
            df_config()->ReadOnly = true;
            df_editbox_state()->global_readonly = true;
            break;
        case 'B':
            df_config()->mono = 1;
            memcpy(df_config()->clr, df_mono_table(), sizeof df_config()->clr);
            break;
        case 'I':
            df_config()->mono = 2;
            memcpy(df_config()->clr, df_reverse_table(), sizeof df_config()->clr);
            break;
        case '?':
            df_msg_set_initializing(false);
            df_msgbox_show(cx("Edit"), cx(UsageText));
            df_screen_shutdown();
            return 0;
        default:
            snprintf(optmsg, sizeof optmsg, "Invalid option - /%s\n\n%s", optargs[i], UsageText);
            df_msg_set_initializing(false);
            df_msgbox_show(cx("Edit"), cx(optmsg));
            df_screen_shutdown();
            return 1;
        }
    }

    /* Prevent event processing during window creation */
    df_msg_set_initializing(true);

    {
        std::string wtitle = std::string("D-Flat Edit ") + VERSION + (df_config()->ReadOnly ? " [viewer]" : "");
        EditApp app(wtitle);

        /* Re-enable event processing after window creation */
        df_msg_set_initializing(false);

        s_dropApp = &app;
        df_screen_set_drop_callback(OnDropFile);

        /* load the files from args - a name that does not exist
           and has no wildcards opens a new untitled document
           bound to that name */
        for (i = 0; i < nfiles; i++) {
            std::string arg = fileargs[i];
            FILE *fp = nullptr;
            if (arg.find_first_of("*?") == std::string::npos && (fp = fopen(arg.c_str(), "rt")) == nullptr)
                app.NewFile(arg);
            else {
                if (fp != nullptr)
                    fclose(fp);
                app.PadWindow(arg);
            }
        }

        app.Run();
    }

    df_screen_shutdown();
    return 0;
}
