/* ----------- dfwnd.h ------------ */
/* DFWrap: C++ window wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp, modernized for this
   library's message/command model) */
#ifndef DFWND_H
#define DFWND_H

#include <cassert>
#include <string>

extern "C" {
#include "dflat.h"
}
#include "dfrect.h"

// -------------------------------------------------------------
/* Message-map plumbing. A class puts MAPDEF(Base) in its body to
   declare its DispatchDFMessage override and the
   DispatchBaseDFMessage forwarder, then defines the override
   out-of-class with MSGMAP(Class) ... MSG(msg,handler) ... ENDMAP.
   Handlers are bool OnX(void) members; they see the current
   message in m_msg and its parameters in p1/p2. */
#define MAPDEF(base) \
virtual bool DispatchDFMessage(MESSAGE msg) override; \
bool DispatchBaseDFMessage(MESSAGE msg)      \
{                                            \
    MESSAGE sm=m_msg;PARAM s1=p1,s2=p2;      \
    bool rtn = base::DispatchDFMessage(msg); \
    if (rtn&&msg==CLOSE_WINDOW)m_Wnd=nullptr;\
    m_msg=sm;p1=s1;p2=s2;                    \
    return rtn;                              \
}
// -------------------------------------------------------------
#define MSGMAP(ap) \
bool ap::DispatchDFMessage(MESSAGE msg) \
{MESSAGE sm=m_msg;PARAM s1=p1,s2=p2;bool rtn=true;switch(msg){
// -------------------------------------------------------------
#define MSG(id,fn) case id:rtn=fn();break;
// -------------------------------------------------------------
#define ENDMAP  default:break;}         \
                m_msg=sm;p1=s1;p2=s2;   \
                /* a matched handler consumed the message (it called\
                   DispatchBaseDFMessage itself or deliberately skipped\
                   the class proc): report TRUE so SendMessage still runs\
                   system-level handling (KEYBOARD_CURSOR positions the\
                   VGA cursor only when the wndproc returns non-FALSE) */\
                return rtn?DispatchBaseDFMessage(msg):true; \
}
// -------------------------------------------------------------
/* Command-map plumbing: same shape as the message map, but for
   COMMAND messages. p1 holds the command id, p2 the modifier
   (LB_CHOOSE, LB_SELECTION, ...). Keeping commands on their own
   path avoids confusing command ids with MESSAGE enum values. */
#define CMDDEF(base) \
virtual bool DispatchDFCommand(int cmd) override; \
bool DispatchBaseDFCommand(int cmd)      \
{                                            \
    MESSAGE sm=m_msg;PARAM s1=p1,s2=p2;      \
    bool rtn = base::DispatchDFCommand(cmd); \
    m_msg=sm;p1=s1;p2=s2;                    \
    return rtn;                              \
}
// -------------------------------------------------------------
#define CMDMAP(ap) \
bool ap::DispatchDFCommand(int cmd) \
{MESSAGE sm=m_msg;PARAM s1=p1,s2=p2;bool rtn=true;switch(cmd){
// -------------------------------------------------------------
#define CMD(id,fn) case id:rtn=fn();break;
// -------------------------------------------------------------
#define ENDCMD  default:break;}         \
                m_msg=sm;p1=s1;p2=s2;   \
                return rtn?DispatchBaseDFCommand(cmd):true; \
}
// -------------------------------------------------------------
class dfWindow {
protected:
    static dfWindow *mp_cwindow;
    WINDOW m_Wnd;
    MESSAGE m_msg;
    PARAM p1, p2;
    dfWindow();
    dfWindow(CLASS cl, const std::string& ttl,
            const Rect& rc = Rect(0,0,-1,-1),
            void *ext = nullptr, int attrib = 0);
    void CommonConstructor();
    /* Create the underlying D-Flat window. Separated from the
       constructor so dfApplication can run LoadConfig() first -
       CREATE_WINDOW reads cfg (colors, zoom, cell size) synchronously. */
    void Create(CLASS cl, const std::string& ttl, const Rect& rc,
            void *ext, int attrib);
    virtual ~dfWindow()
        { }
    static int mf_WndProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
    virtual bool DispatchDFMessage(MESSAGE)
        { return DefaultWndProc(m_Wnd, m_msg, p1, p2); }
    virtual bool DispatchDFCommand(int)
        { return DefaultWndProc(m_Wnd, m_msg, p1, p2); }
public:
    void Show()
        { SendMessage(SHOW_WINDOW);}
    void Hide()
        { SendMessage(HIDE_WINDOW); }
    void CloseWindow()
        { SendMessage(CLOSE_WINDOW); }
    void Paint()
        { SendMessage(PAINT); }
    void Move(int x, int y)
        { SendMessage(MOVE, x, y); }
    void Size(int h, int w)
        { SendMessage(SIZE,
            GetTop(m_Wnd)+h-1, GetRight(m_Wnd)+w-1); }
    bool isAttributeSet(int attrib)
        { return TestAttribute(m_Wnd, attrib); }
    void SetAttribute(int attrib)
        { AddAttribute(m_Wnd, attrib); }
    void ResetAttribute(int attrib)
        { ClearAttribute(m_Wnd, attrib); }
    int SendMessage(MESSAGE msg, PARAM p1 = 0, PARAM p2 = 0)
        { return ::SendMessage(m_Wnd, msg, p1, p2); }
    void PostMessage(MESSAGE msg, PARAM p1 = 0, PARAM p2 = 0)
        { ::PostMessage(m_Wnd, msg, p1, p2); }
    int SendCommand(PARAM cmd, PARAM p2 = 0)
        { return ::SendMessage(m_Wnd, COMMAND, cmd, p2); }
    void PostCommand(PARAM cmd, PARAM p2 = 0)
        { ::PostMessage(m_Wnd, COMMAND, cmd, p2); }
    int Top()
        { return GetTop(m_Wnd); }
    int Bottom()
        { return GetBottom(m_Wnd); }
    int Left()
        { return GetLeft(m_Wnd); }
    int Right()
        { return GetRight(m_Wnd); }
    int Height()
        { return WindowHeight(m_Wnd); }
    int Width()
        { return WindowWidth(m_Wnd); }
    int ClientTop()
        { return GetClientTop(m_Wnd); }
    int ClientBottom()
        { return GetClientBottom(m_Wnd); }
    int ClientLeft()
        { return GetClientLeft(m_Wnd); }
    int ClientRight()
        { return GetClientRight(m_Wnd); }
    int ClHeight()
        { return ClientHeight(m_Wnd); }
    int ClWidth()
        { return ClientWidth(m_Wnd); }
    void Minimize()
        { SendMessage(MINIMIZE); }
    bool isMinimized()
        { return m_Wnd->condition == ISMINIMIZED; }
    void Maximize()
        { SendMessage(MAXIMIZE); }
    bool isMaximized()
        { return m_Wnd->condition == ISMAXIMIZED; }
    void Restore()
        { SendMessage(RESTORE); }
    bool isRestored()
        { return m_Wnd->condition == ISRESTORED; }
    Rect RestoredRect()
        { return m_Wnd->RestoredRC; }
    void SetRestoredRect(Rect rc)
        { m_Wnd->RestoredRC = rc; }
    Rect WndRectangle()
        { return WindowRect(m_Wnd); }
    void SetWndRectangle(Rect rc);
    void SetWndCondition(enum Condition cnd)
        { m_Wnd->condition = cnd; }
    Rect ClientRectangle()
        { return Rect(ClientLeft(), ClientTop(), ClHeight(), ClWidth()); }
    void SetForeground(char fg)
        { WndForeground(m_Wnd) = fg; }
    void SetBackground(char bg)
        { WndBackground(m_Wnd) = bg; }
    void ShowCursor()
        { ::SendMessage(nullptr, SHOW_CURSOR, 0, 0); }
    void HideCursor()
        { ::SendMessage(nullptr, HIDE_CURSOR, 0, 0); }
    void SetCursor()
        { df_screen_set_cursor((uint16_t)(ClientTop()+Row()),(uint16_t)(ClientLeft()+Column())); }
    void CursorHome()
        { m_Wnd->CurrCol = 0; SetCursor(); }
    void CursorUp(int ct = 1);
    void CursorDown(int ct = 1);
    void CursorRight(int ct = 1);
    void CursorLeft(int ct = 1);
    void WriteChar(int ch);
    int Row()
        { return m_Wnd->WndRow; }
    int Column()
        { return m_Wnd->CurrCol; }
    void SetRow(int y)
        { m_Wnd->WndRow = y; }
    void SetColumn(int x)
        { m_Wnd->CurrCol = x; }
    void PositionCursor(int x, int y);
    void ScrollUp()
        { scroll_window(m_Wnd, ClientRectangle(), TRUE); }
    void ClearScreen();
    void ClearToEOL();
    void SetFocus()
        { SendMessage(SETFOCUS, TRUE); }
    void SetRestoredAttrib(int attr)
        { m_Wnd->restored_attrib = attr; }
    int GetRestoredAttrib() const
        { return m_Wnd->restored_attrib; }
    /* Raw window handle for interop with the C API (child-window
       scans, inFocus->wrapper lookups, etc.). */
    WINDOW Wnd() const
        { return m_Wnd; }
};
#endif
