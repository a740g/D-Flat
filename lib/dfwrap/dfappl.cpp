/* ----------- dfappl.cpp ------------ */
/* DFWrap: C++ application wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#include "dfwrap.h"

MSGMAP(dfApplication)
    MSG(OPEN_WINDOW,  OnOpen)
    MSG(CLOSE_WINDOW, OnClose)
ENDMAP

dfApplication::dfApplication(const std::string& ttl, MBAR& mnu,
        const Rect& rc) :
        dfWindow(), menu(mnu)
{
    /* LoadConfig must run before Create(): CREATE_WINDOW reads cfg
       (colors, zoom, cell size, display options) synchronously. */
    LoadConfig();
    Create(APPLICATION, ttl, rc, &mnu, HASSTATUSBAR);
    curr_cursor(&m_currx, &m_curry);
    LoadHelpFile(DFlatApplication);
    ResetAttribute(CONTROLBOX);
    m_Wnd->condition = ISMAXIMIZED;
}
dfApplication::~dfApplication()
{
    cursor(m_currx, m_curry);
}
bool dfApplication::OnOpen()
{
    LoadConfig();
    return true;
}
bool dfApplication::OnClose()
{
    DispatchBaseDFMessage(CLOSE_WINDOW);
    m_Wnd = 0;
    SaveConfig();
    return false;
}
void dfApplication::Run()
{
    SendMessage(SETFOCUS, TRUE, 0);
    while (dispatch_message())
        ;
}
void dfApplication::WriteStatus(const std::string& tx)
{
    ::SendMessage(m_Wnd->StatusBar, SETTEXT, (PARAM) tx.c_str(), 0);
    ::SendMessage(m_Wnd->StatusBar, PAINT, 0, 0);
}
void dfApplication::ClearStatus()
{
    ::SendMessage(m_Wnd->StatusBar, CLEARTEXT, 0, 0);
    ::SendMessage(m_Wnd->StatusBar, PAINT, 0, 0);
}
