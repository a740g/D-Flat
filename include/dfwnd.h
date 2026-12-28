/* ----------- dfwnd.h ------------ */
/* DFWrap: C++ window wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp, modernized for this
   library's message/command model) */
#ifndef DFWND_H
#define DFWND_H

#ifndef __cplusplus
#    error "dfwnd.h is a C++ header - include it from C++ only"
#endif

#include <cassert>
#include <string>

#include "dflat.h"
#include "dfrect.h"

// -------------------------------------------------------------
/* Message-map plumbing. A class puts MAPDEF(Base) in its body to
   declare its DispatchDFMessage override and the
   DispatchBaseDFMessage forwarder, then defines the override
   out-of-class with MSGMAP(Class) ... MSG(msg,handler) ... ENDMAP.
   Handlers are bool OnX(void) members; they see the current
   message in m_Message and its parameters in m_Param1/m_Param2. */
#define MAPDEF(base)                                                                                                                                           \
    virtual bool DispatchDFMessage(MESSAGE msg) override;                                                                                                      \
    bool DispatchBaseDFMessage(MESSAGE msg) {                                                                                                                  \
        MESSAGE sm = m_Message;                                                                                                                                \
        PARAM s1 = m_Param1, s2 = m_Param2;                                                                                                                    \
        bool rtn = base::DispatchDFMessage(msg);                                                                                                               \
        if (rtn && msg == CLOSE_WINDOW)                                                                                                                        \
            m_Window = nullptr;                                                                                                                                \
        m_Message = sm;                                                                                                                                        \
        m_Param1 = s1;                                                                                                                                         \
        m_Param2 = s2;                                                                                                                                         \
        return rtn;                                                                                                                                            \
    }
// -------------------------------------------------------------
#define MSGMAP(ap)                                                                                                                                             \
    bool ap::DispatchDFMessage(MESSAGE msg) {                                                                                                                  \
        MESSAGE sm = m_Message;                                                                                                                                \
        PARAM s1 = m_Param1, s2 = m_Param2;                                                                                                                    \
        bool rtn = true;                                                                                                                                       \
        switch (msg) {
// -------------------------------------------------------------
#define MSG(id, fn)                                                                                                                                            \
case id:                                                                                                                                                       \
    rtn = fn();                                                                                                                                                \
    break;
// -------------------------------------------------------------
#define ENDMAP                                                                                                                                                 \
default:                                                                                                                                                       \
    break;                                                                                                                                                     \
    }                                                                                                                                                          \
    m_Message = sm;                                                                                                                                            \
    m_Param1 = s1;                                                                                                                                             \
    m_Param2 = s2;                                                                                                                                             \
    /* a matched handler consumed the message (it called                                                                                                       \
       DispatchBaseDFMessage itself or deliberately skipped                                                                                                    \
       the class proc): report true so df_msg_send still runs                                                                                                  \
       system-level handling (KEYBOARD_CURSOR positions the                                                                                                    \
       VGA cursor only when the wndproc returns non-false) */                                                                                                  \
    return rtn ? DispatchBaseDFMessage(msg) : true;                                                                                                            \
    }
// -------------------------------------------------------------
/* Command-map plumbing: same shape as the message map, but for
   COMMAND messages. m_Param1 holds the command id, m_Param2 the modifier
   (LB_CHOOSE, LB_SELECTION, ...). Keeping commands on their own
   path avoids confusing command ids with MESSAGE enum values. */
#define CMDDEF(base)                                                                                                                                           \
    virtual bool DispatchDFCommand(int cmd) override;                                                                                                          \
    bool DispatchBaseDFCommand(int cmd) {                                                                                                                      \
        MESSAGE sm = m_Message;                                                                                                                                \
        PARAM s1 = m_Param1, s2 = m_Param2;                                                                                                                    \
        bool rtn = base::DispatchDFCommand(cmd);                                                                                                               \
        m_Message = sm;                                                                                                                                        \
        m_Param1 = s1;                                                                                                                                         \
        m_Param2 = s2;                                                                                                                                         \
        return rtn;                                                                                                                                            \
    }
// -------------------------------------------------------------
#define CMDMAP(ap)                                                                                                                                             \
    bool ap::DispatchDFCommand(int cmd) {                                                                                                                      \
        MESSAGE sm = m_Message;                                                                                                                                \
        PARAM s1 = m_Param1, s2 = m_Param2;                                                                                                                    \
        bool rtn = true;                                                                                                                                       \
        switch (cmd) {
// -------------------------------------------------------------
#define CMD(id, fn)                                                                                                                                            \
case id:                                                                                                                                                       \
    rtn = fn();                                                                                                                                                \
    break;
// -------------------------------------------------------------
#define ENDCMD                                                                                                                                                 \
default:                                                                                                                                                       \
    break;                                                                                                                                                     \
    }                                                                                                                                                          \
    m_Message = sm;                                                                                                                                            \
    m_Param1 = s1;                                                                                                                                             \
    m_Param2 = s2;                                                                                                                                             \
    return rtn ? DispatchBaseDFCommand(cmd) : true;                                                                                                            \
    }

// -------------------------------------------------------------
class dfWindow {
  protected:
    static dfWindow *s_pPendingWindow;
    WINDOW m_Window;
    MESSAGE m_Message;
    PARAM m_Param1, m_Param2;
    dfWindow();
    dfWindow(CLASS cl, const std::string &ttl, const Rect &rc = Rect(0, 0, -1, -1), void *ext = nullptr, int attrib = 0);
    void CommonConstructor();
    /* Create the underlying D-Flat window. Separated from the
       constructor so dfApplication can run LoadConfig() first -
       CREATE_WINDOW reads cfg (colors, zoom, cell size) synchronously. */
    void Create(CLASS cl, const std::string &ttl, const Rect &rc, void *ext, int attrib);

    virtual ~dfWindow() {}

    static int WindowProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);

    virtual bool DispatchDFMessage(MESSAGE) {
        return df_window_default_wndproc(m_Window, m_Message, m_Param1, m_Param2);
    }

    virtual bool DispatchDFCommand(int) {
        return df_window_default_wndproc(m_Window, m_Message, m_Param1, m_Param2);
    }

  public:
    void Show() {
        SendMessage(SHOW_WINDOW);
    }

    void Hide() {
        SendMessage(HIDE_WINDOW);
    }

    void CloseWindow() {
        SendMessage(CLOSE_WINDOW);
    }

    void Paint() {
        SendMessage(PAINT);
    }

    void Move(int x, int y) {
        SendMessage(MOVE, x, y);
    }

    void Size(int h, int w) {
        SendMessage(SIZE, df_window_top(m_Window) + h - 1, df_window_right(m_Window) + w - 1);
    }

    bool HasAttribute(int attrib) const {
        return df_window_test_attrib(m_Window, attrib);
    }

    void SetAttribute(int attrib) {
        df_window_add_attrib(m_Window, attrib);
    }

    void ResetAttribute(int attrib) {
        df_window_clear_attrib(m_Window, attrib);
    }

    int SendMessage(MESSAGE msg, PARAM p1 = 0, PARAM p2 = 0) {
        return ::df_msg_send(m_Window, msg, p1, p2);
    }

    void PostMessage(MESSAGE msg, PARAM p1 = 0, PARAM p2 = 0) {
        ::df_msg_post(m_Window, msg, p1, p2);
    }

    int SendCommand(PARAM cmd, PARAM p2 = 0) {
        return ::df_msg_send(m_Window, COMMAND, cmd, p2);
    }

    void PostCommand(PARAM cmd, PARAM p2 = 0) {
        ::df_msg_post(m_Window, COMMAND, cmd, p2);
    }

    int Top() const {
        return df_window_top(m_Window);
    }

    int Bottom() const {
        return df_window_bottom(m_Window);
    }

    int Left() const {
        return df_window_left(m_Window);
    }

    int Right() const {
        return df_window_right(m_Window);
    }

    int Height() const {
        return df_window_height(m_Window);
    }

    int Width() const {
        return df_window_width(m_Window);
    }

    int ClientTop() const {
        return df_window_client_top(m_Window);
    }

    int ClientBottom() const {
        return df_window_client_bottom(m_Window);
    }

    int ClientLeft() const {
        return df_window_client_left(m_Window);
    }

    int ClientRight() const {
        return df_window_client_right(m_Window);
    }

    int ClientHeight() const {
        return df_window_client_height(m_Window);
    }

    int ClientWidth() const {
        return df_window_client_width(m_Window);
    }

    void Minimize() {
        SendMessage(MINIMIZE);
    }

    bool IsMinimized() const {
        return m_Window->condition == ISMINIMIZED;
    }

    void Maximize() {
        SendMessage(MAXIMIZE);
    }

    bool IsMaximized() const {
        return m_Window->condition == ISMAXIMIZED;
    }

    void Restore() {
        SendMessage(RESTORE);
    }

    bool IsRestored() const {
        return m_Window->condition == ISRESTORED;
    }

    Rect RestoredRect() const {
        return m_Window->RestoredRC;
    }

    void SetRestoredRect(Rect rc) {
        m_Window->RestoredRC = rc;
    }

    Rect WindowRectangle() const {
        return df_window_rect(m_Window);
    }

    void SetWindowRectangle(Rect rc);

    void SetCondition(enum Condition cnd) {
        m_Window->condition = cnd;
    }

    Rect ClientRectangle() const {
        return Rect(ClientLeft(), ClientTop(), ClientHeight(), ClientWidth());
    }

    void SetForeground(char fg) {
        df_window_set_std_fg(m_Window, fg);
    }

    void SetBackground(char bg) {
        df_window_set_std_bg(m_Window, bg);
    }

    void ShowCursor() {
        ::df_msg_send(nullptr, SHOW_CURSOR, 0, 0);
    }

    void HideCursor() {
        ::df_msg_send(nullptr, HIDE_CURSOR, 0, 0);
    }

    void SetCursor() {
        int col = ClientLeft() + Column();
        int row = ClientTop() + Row();
        df_screen_set_cursor((uint16_t)row, (uint16_t)col);
        df_screen_set_cursor_blocked(!df_video_cursor_in_view(m_Window, col, row));
    }

    void CursorHome() {
        m_Window->CurrCol = 0;
        SetCursor();
    }

    void CursorUp(int ct = 1);
    void CursorDown(int ct = 1);
    void CursorRight(int ct = 1);
    void CursorLeft(int ct = 1);
    void WriteChar(int ch);

    int Row() const {
        return m_Window->WndRow;
    }

    int Column() const {
        return m_Window->CurrCol;
    }

    void SetRow(int y) {
        m_Window->WndRow = y;
    }

    void SetColumn(int x) {
        m_Window->CurrCol = x;
    }

    void PositionCursor(int x, int y);

    void ScrollUp() {
        df_video_scroll_window(m_Window, ClientRectangle(), true);
    }

    void ClearScreen();
    void ClearToEndOfLine();

    void SetFocus() {
        SendMessage(SETFOCUS, true);
    }

    void SetRestoredAttribute(int attr) {
        m_Window->restored_attrib = attr;
    }

    int GetRestoredAttribute() const {
        return m_Window->restored_attrib;
    }

    /* ---- title ---- */
    const char *Title() const {
        return df_window_title(m_Window);
    }

    void SetTitle(const char *ttl);

    /* ---- client-area text output ---- */
    void WriteLine(const char *str, int x, int y, bool pad);
    void PutChar(int c, int x, int y);

    /* ---- text accessors ---- */
    char *Text() const {
        return df_window_text(m_Window);
    }

    bool IsMultiline() const {
        return df_window_is_multiline(m_Window);
    }

    bool TextBlockMarked() const {
        return df_window_text_block_marked(m_Window);
    }

    /* ---- clipboard ---- */
    void CopyToClipboard();
    bool PasteFromClipboard();
    static void CopyTextToClipboard(const char *text);
    bool PasteText(char *buf, unsigned len);
    static bool HasClipboardText();

    /* ---- help ---- */
    void ShowHelp(const char *topic);
    static char *HelpComment(const char *topic);

    /* ---- search/replace (EDITBOX windows) ---- */
    void SearchText();
    void SearchNext();
    void ReplaceText();

    /* Wrapped parent window, or nullptr when there is no parent or
       the parent is not DFWrap-managed (raw C window). */
    dfWindow *Parent() const {
        WINDOW p = df_window_parent(m_Window);
        return p != nullptr ? static_cast<dfWindow *>(p->wrapper) : nullptr;
    }

    /* Raw window handle for interop with the C API (child-window
       scans, df_window_state()->focus->wrapper lookups, etc.). */
    WINDOW Handle() const {
        return m_Window;
    }
};
#endif
