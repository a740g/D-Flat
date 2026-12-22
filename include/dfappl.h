/* ----------- dfappl.h ------------ */
/* DFWrap: C++ application wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#ifndef DFAPPL_H
#define DFAPPL_H

#ifndef __cplusplus
#error "dfappl.h is a C++ header - include it from C++ only"
#endif

#include "dfwnd.h"

class dfApplication : public dfWindow {
    MBAR &menu;

  protected:
    MAPDEF(dfWindow)

    virtual bool df_config_load() {
        return ::df_config_load();
    }

    virtual void df_config_save() {
        ::df_config_save();
    }

    bool OnClose();

  public:
    dfApplication(const std::string &ttl, MBAR &mnu, const Rect &rc = Rect(0, 0, -1, -1));
    virtual ~dfApplication();
    void Run();
    void WriteStatus(const std::string &tx);
    void ClearStatus();

    bool df_menu_get_toggle(int id) {
        return static_cast<bool>(::df_menu_get_toggle(&menu, static_cast<int>(id)));
    }

    void df_menu_set_toggle(int id) {
        ::df_menu_set_toggle(&menu, static_cast<int>(id));
    }

    void df_menu_clear_toggle(int id) {
        ::df_menu_clear_toggle(&menu, static_cast<int>(id));
    }
};
#endif
