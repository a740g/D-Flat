/* ----------- dfwnd.cpp ------------ */
/* DFWrap: C++ window wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#include "dfwrap.h"

dfWindow *dfWindow::mp_cwindow;

void dfWindow::CommonConstructor()
{
    m_Wnd = nullptr;
    p1 = 0;
    p2 = 0;
}
dfWindow::dfWindow()
{
    CommonConstructor();
}
dfWindow::dfWindow(CLASS cl, const std::string& ttl, const Rect& rc,
        void *ext, int attrib)
{
    CommonConstructor();
    Create(cl, ttl, rc, ext, attrib);
}
void dfWindow::Create(CLASS cl, const std::string& ttl, const Rect& rc,
        void *ext, int attrib)
{
    if (cl == APPLICATION)
        init_messages();
    mp_cwindow = this;
    m_Wnd = CreateWindow(cl, ttl.c_str(),
                rc.Left(),rc.Top(),rc.Height(),rc.Width(),
                ext,nullptr,&dfWindow::mf_WndProc,attrib);
    assert(m_Wnd != nullptr);
}
int dfWindow::mf_WndProc(WINDOW wnd, MESSAGE msg, PARAM pr1, PARAM pr2)
{
    bool rtn = false;
    dfWindow *This;
    if (wnd->wrapper == nullptr)  {
        assert(mp_cwindow != nullptr);
        wnd->wrapper = mp_cwindow;
        mp_cwindow->m_Wnd = wnd;
        mp_cwindow = nullptr;
    }
    This = static_cast<dfWindow*>(wnd->wrapper);
    This->p1 = pr1;
    This->p2 = pr2;
    This->m_msg = msg;
    if (msg == COMMAND)
        rtn = This->DispatchDFCommand(static_cast<enum commands>(pr1));
    else
        rtn = This->DispatchDFMessage(msg);
    // --- done again because of reentrant calls
    This->p1 = pr1;
    This->p2 = pr2;
    This->m_msg = msg;
    if (rtn && msg == CLOSE_WINDOW)
        This->m_Wnd = nullptr;
    return rtn;
}
void dfWindow::SetWndRectangle(Rect rc)
{
    m_Wnd->rc = rc;
    m_Wnd->ht = rc.Height();
    m_Wnd->wd = rc.Width();
}
void dfWindow::WriteChar(int ch)
{
    SetStandardColor(m_Wnd);
    PutWindowChar(m_Wnd, ch, m_Wnd->CurrCol, m_Wnd->WndRow);
}
void dfWindow::PositionCursor(int x, int y)
{
    SetColumn(x);
    SetRow(y);
    SetCursor();
}
void dfWindow::CursorUp(int ct)
{
    while (ct-- && m_Wnd->WndRow) {
        m_Wnd->WndRow--;
        SetCursor();
    }
}
void dfWindow::CursorDown(int ct)
{
    while (ct-- && m_Wnd->WndRow < ClHeight())  {
        m_Wnd->WndRow++;
        SetCursor();
    }
}
void dfWindow::CursorRight(int ct)
{
    while (ct-- && m_Wnd->CurrCol < ClWidth()) {
        m_Wnd->CurrCol++;
        SetCursor();
    }
}
void dfWindow::CursorLeft(int ct)
{
    while (ct-- && m_Wnd->CurrCol) {
        m_Wnd->CurrCol--;
        SetCursor();
    }
}
void dfWindow::ClearScreen()
{
    SendMessage(CLEARTEXT);
    Paint();
    PositionCursor(0, 0);
}
void dfWindow::ClearToEOL()
{
    int col = m_Wnd->CurrCol;
    SetStandardColor(m_Wnd);
    while (col < ClWidth())
        PutWindowChar(m_Wnd, ' ', col++, m_Wnd->WndRow);
}
