/* ----------- dfwnd.h ------------ */
/* DFWrap: C++ window wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp, modernized for this
   library's message/command model) */
#ifndef DFWND_H
#define DFWND_H

#ifndef __cplusplus
#error "dfwnd.h is a C++ header - include it from C++ only"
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
   message in m_msg and its parameters in p1/p2. */
#define MAPDEF(base)                                                                                                                                           \
    virtual bool DispatchDFMessage(MESSAGE msg) override;                                                                                                      \
    bool DispatchBaseDFMessage(MESSAGE msg) {                                                                                                                  \
        MESSAGE sm = m_msg;                                                                                                                                    \
        PARAM s1 = p1, s2 = p2;                                                                                                                                \
        bool rtn = base::DispatchDFMessage(msg);                                                                                                               \
        if (rtn && msg == CLOSE_WINDOW)                                                                                                                        \
            m_Wnd = nullptr;                                                                                                                                   \
        m_msg = sm;                                                                                                                                            \
        p1 = s1;                                                                                                                                               \
        p2 = s2;                                                                                                                                               \
        return rtn;                                                                                                                                            \
    }
// -------------------------------------------------------------
#define MSGMAP(ap)                                                                                                                                             \
    bool ap::DispatchDFMessage(MESSAGE msg) {                                                                                                                  \
        MESSAGE sm = m_msg;                                                                                                                                    \
        PARAM s1 = p1, s2 = p2;                                                                                                                                \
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
    m_msg = sm;                                                                                                                                                \
    p1 = s1;                                                                                                                                                   \
    p2 = s2;                                                                                                                                                   \
    /* a matched handler consumed the message (it called                                                                                                       \
       DispatchBaseDFMessage itself or deliberately skipped                                                                                                    \
       the class proc): report true so df_msg_send still runs                                                                                                  \
       system-level handling (KEYBOARD_CURSOR positions the                                                                                                    \
       VGA cursor only when the wndproc returns non-false) */                                                                                                  \
    return rtn ? DispatchBaseDFMessage(msg) : true;                                                                                                            \
    }
// -------------------------------------------------------------
/* Command-map plumbing: same shape as the message map, but for
   COMMAND messages. p1 holds the command id, p2 the modifier
   (LB_CHOOSE, LB_SELECTION, ...). Keeping commands on their own
   path avoids confusing command ids with MESSAGE enum values. */
#define CMDDEF(base)                                                                                                                                           \
    virtual bool DispatchDFCommand(int cmd) override;                                                                                                          \
    bool DispatchBaseDFCommand(int cmd) {                                                                                                                      \
        MESSAGE sm = m_msg;                                                                                                                                    \
        PARAM s1 = p1, s2 = p2;                                                                                                                                \
        bool rtn = base::DispatchDFCommand(cmd);                                                                                                               \
        m_msg = sm;                                                                                                                                            \
        p1 = s1;                                                                                                                                               \
        p2 = s2;                                                                                                                                               \
        return rtn;                                                                                                                                            \
    }
// -------------------------------------------------------------
#define CMDMAP(ap)                                                                                                                                             \
    bool ap::DispatchDFCommand(int cmd) {                                                                                                                      \
        MESSAGE sm = m_msg;                                                                                                                                    \
        PARAM s1 = p1, s2 = p2;                                                                                                                                \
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
    m_msg = sm;                                                                                                                                                \
    p1 = s1;                                                                                                                                                   \
    p2 = s2;                                                                                                                                                   \
    return rtn ? DispatchBaseDFCommand(cmd) : true;                                                                                                            \
    }

// -------------------------------------------------------------
class dfWindow {
  protected:
    static dfWindow *mp_cwindow;
    WINDOW m_Wnd;
    MESSAGE m_msg;
    PARAM p1, p2;
    dfWindow();
    dfWindow(CLASS cl, const std::string &ttl, const Rect &rc = Rect(0, 0, -1, -1), void *ext = nullptr, int attrib = 0);
    void CommonConstructor();
    /* Create the underlying D-Flat window. Separated from the
       constructor so dfApplication can run df_config_load() first -
       CREATE_WINDOW reads cfg (colors, zoom, cell size) synchronously. */
    void Create(CLASS cl, const std::string &ttl, const Rect &rc, void *ext, int attrib);

    virtual ~dfWindow() {}

    static int mf_WndProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);

    virtual bool DispatchDFMessage(MESSAGE) {
        return df_window_default_wndproc(m_Wnd, m_msg, p1, p2);
    }

    virtual bool DispatchDFCommand(int) {
        return df_window_default_wndproc(m_Wnd, m_msg, p1, p2);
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
        SendMessage(SIZE, df_window_top(m_Wnd) + h - 1, df_window_right(m_Wnd) + w - 1);
    }

    bool isAttributeSet(int attrib) {
        return df_window_test_attrib(m_Wnd, attrib);
    }

    void SetAttribute(int attrib) {
        df_window_add_attrib(m_Wnd, attrib);
    }

    void ResetAttribute(int attrib) {
        df_window_clear_attrib(m_Wnd, attrib);
    }

    int SendMessage(MESSAGE msg, PARAM p1 = 0, PARAM p2 = 0) {
        return ::df_msg_send(m_Wnd, msg, p1, p2);
    }

    void PostMessage(MESSAGE msg, PARAM p1 = 0, PARAM p2 = 0) {
        ::df_msg_post(m_Wnd, msg, p1, p2);
    }

    int SendCommand(PARAM cmd, PARAM p2 = 0) {
        return ::df_msg_send(m_Wnd, COMMAND, cmd, p2);
    }

    void PostCommand(PARAM cmd, PARAM p2 = 0) {
        ::df_msg_post(m_Wnd, COMMAND, cmd, p2);
    }

    int Top() {
        return df_window_top(m_Wnd);
    }

    int Bottom() {
        return df_window_bottom(m_Wnd);
    }

    int Left() {
        return df_window_left(m_Wnd);
    }

    int Right() {
        return df_window_right(m_Wnd);
    }

    int Height() {
        return df_window_height(m_Wnd);
    }

    int Width() {
        return df_window_width(m_Wnd);
    }

    int ClientTop() {
        return df_window_client_top(m_Wnd);
    }

    int ClientBottom() {
        return df_window_client_bottom(m_Wnd);
    }

    int ClientLeft() {
        return df_window_client_left(m_Wnd);
    }

    int ClientRight() {
        return df_window_client_right(m_Wnd);
    }

    int ClHeight() {
        return df_window_client_height(m_Wnd);
    }

    int ClWidth() {
        return df_window_client_width(m_Wnd);
    }

    void Minimize() {
        SendMessage(MINIMIZE);
    }

    bool isMinimized() {
        return m_Wnd->condition == ISMINIMIZED;
    }

    void Maximize() {
        SendMessage(MAXIMIZE);
    }

    bool isMaximized() {
        return m_Wnd->condition == ISMAXIMIZED;
    }

    void Restore() {
        SendMessage(RESTORE);
    }

    bool isRestored() {
        return m_Wnd->condition == ISRESTORED;
    }

    Rect RestoredRect() {
        return m_Wnd->RestoredRC;
    }

    void SetRestoredRect(Rect rc) {
        m_Wnd->RestoredRC = rc;
    }

    Rect WndRectangle() {
        return df_window_rect(m_Wnd);
    }

    void SetWndRectangle(Rect rc);

    void SetWndCondition(enum Condition cnd) {
        m_Wnd->condition = cnd;
    }

    Rect ClientRectangle() {
        return Rect(ClientLeft(), ClientTop(), ClHeight(), ClWidth());
    }

    void SetForeground(char fg) {
        df_window_set_std_fg(m_Wnd, fg);
    }

    void SetBackground(char bg) {
        df_window_set_std_bg(m_Wnd, bg);
    }

    void ShowCursor() {
        ::df_msg_send(nullptr, SHOW_CURSOR, 0, 0);
    }

    void HideCursor() {
        ::df_msg_send(nullptr, HIDE_CURSOR, 0, 0);
    }

    void SetCursor() {
        df_screen_set_cursor((uint16_t)(ClientTop() + Row()), (uint16_t)(ClientLeft() + Column()));
    }

    void CursorHome() {
        m_Wnd->CurrCol = 0;
        SetCursor();
    }

    void CursorUp(int ct = 1);
    void CursorDown(int ct = 1);
    void CursorRight(int ct = 1);
    void CursorLeft(int ct = 1);
    void WriteChar(int ch);

    int Row() {
        return m_Wnd->WndRow;
    }

    int Column() {
        return m_Wnd->CurrCol;
    }

    void SetRow(int y) {
        m_Wnd->WndRow = y;
    }

    void SetColumn(int x) {
        m_Wnd->CurrCol = x;
    }

    void PositionCursor(int x, int y);

    void ScrollUp() {
        df_video_scroll_window(m_Wnd, ClientRectangle(), true);
    }

    void ClearScreen();
    void ClearToEOL();

    void SetFocus() {
        SendMessage(SETFOCUS, true);
    }

    void SetRestoredAttrib(int attr) {
        m_Wnd->restored_attrib = attr;
    }

    int GetRestoredAttrib() const {
        return m_Wnd->restored_attrib;
    }

    /* Raw window handle for interop with the C API (child-window
       scans, df_window_state()->focus->wrapper lookups, etc.). */
    WINDOW Wnd() const {
        return m_Wnd;
    }
};
#endif
