/* ----------- dfappl.h ------------ */
/* DFWrap: C++ application wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#ifndef DFAPPL_H
#define DFAPPL_H

#ifndef __cplusplus
#    error "dfappl.h is a C++ header - include it from C++ only"
#endif

#include "dfwnd.h"

class dfApplication : public dfWindow {
    MBAR &m_Menu;

  protected:
    MAPDEF(dfWindow)

    virtual bool LoadConfig() {
        return ::df_config_load();
    }

    virtual void SaveConfig() {
        ::df_config_save();
    }

    bool OnClose();

  public:
    dfApplication(const std::string &ttl, MBAR &mnu, const Rect &rc = Rect(0, 0, -1, -1));
    virtual ~dfApplication();
    void Run();
    void WriteStatus(const std::string &tx);
    void ClearStatus();

    bool GetMenuToggle(int id) {
        return static_cast<bool>(::df_menu_get_toggle(&m_Menu, static_cast<int>(id)));
    }

    void SetMenuToggle(int id) {
        ::df_menu_set_toggle(&m_Menu, static_cast<int>(id));
    }

    void ClearMenuToggle(int id) {
        ::df_menu_clear_toggle(&m_Menu, static_cast<int>(id));
    }

    void InvertMenuToggle(int id) {
        ::df_menu_invert_toggle(&m_Menu, static_cast<int>(id));
    }

    bool IsMenuCommandActive(int id) {
        return ::df_menu_is_active(&m_Menu, static_cast<int>(id));
    }

    bool IsMenuCommandCascaded(int id) {
        return ::df_menu_is_cascaded(&m_Menu, static_cast<int>(id));
    }

    char *GetMenuCommandText(int id) {
        return ::df_menu_get_command_text(&m_Menu, static_cast<int>(id));
    }

    void ActivateMenuCommand(int id) {
        ::df_menu_activate(&m_Menu, static_cast<int>(id));
    }

    void DeactivateMenuCommand(int id) {
        ::df_menu_deactivate(&m_Menu, static_cast<int>(id));
    }

    /* Whether the grid size and options are auto-saved to the app's
       .ini when the application window closes (default true). Apps
       that manage their own configuration call this with false —
       typically before Run(). */
    void SetConfigSaveOnExit(bool save) {
        ::df_app_state()->save_config_on_exit = save;
    }
};
#endif
