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
    /* df_config_load must run before Create(): CREATE_WINDOW reads cfg
       (colors, zoom, cell size, display options) synchronously. */
    df_config_load();
    Create(APPLICATION, ttl, rc, &mnu, HASSTATUSBAR);
    df_help_load(df_app_state()->name);
    SetWndCondition(ISMAXIMIZED);
}
dfApplication::~dfApplication()
{
}
bool dfApplication::OnClose()
{
    DispatchBaseDFMessage(CLOSE_WINDOW);
    m_Wnd = nullptr;
    df_config_save();
    return false;
}
void dfApplication::Run()
{
    SendMessage(SETFOCUS, true, 0);
    /* Same exit conditions as the C examples: ENDDIALOG/STOP unwind
       the loop, and df_screen_should_close covers OS close requests that
       did not route through df_msg_request_close. */
    while (df_msg_dispatch() && !df_screen_should_close())
        ;
}
void dfApplication::WriteStatus(const std::string& tx)
{
    ::df_msg_send(m_Wnd->StatusBar, SETTEXT,
                  reinterpret_cast<PARAM>(tx.c_str()), 0);
    ::df_msg_send(m_Wnd->StatusBar, PAINT, 0, 0);
}
void dfApplication::ClearStatus()
{
    ::df_msg_send(m_Wnd->StatusBar, CLEARTEXT, 0, 0);
    ::df_msg_send(m_Wnd->StatusBar, PAINT, 0, 0);
}
