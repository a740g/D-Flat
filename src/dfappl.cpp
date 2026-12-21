/* ----------- dfappl.cpp ------------ */
/* DFWrap: C++ application wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#include "dfwrap.h"
#include "df_screen.h"

MSGMAP(dfApplication)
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
    LoadHelpFile(DFlatApplication);
    SetWndCondition(ISMAXIMIZED);
}
dfApplication::~dfApplication()
{
}
bool dfApplication::OnClose()
{
    DispatchBaseDFMessage(CLOSE_WINDOW);
    m_Wnd = nullptr;
    SaveConfig();
    return false;
}
void dfApplication::Run()
{
    SendMessage(SETFOCUS, TRUE, 0);
    /* Same exit conditions as the C examples: ENDDIALOG/STOP unwind
       the loop, and df_screen_should_close covers OS close requests that
       did not route through RequestApplicationClose. */
    while (dispatch_message() && !df_screen_should_close())
        ;
}
void dfApplication::WriteStatus(const std::string& tx)
{
    ::SendMessage(m_Wnd->StatusBar, SETTEXT,
                  reinterpret_cast<PARAM>(tx.c_str()), 0);
    ::SendMessage(m_Wnd->StatusBar, PAINT, 0, 0);
}
void dfApplication::ClearStatus()
{
    ::SendMessage(m_Wnd->StatusBar, CLEARTEXT, 0, 0);
    ::SendMessage(m_Wnd->StatusBar, PAINT, 0, 0);
}
