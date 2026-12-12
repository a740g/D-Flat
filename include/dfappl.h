/* ----------- dfappl.h ------------ */
/* DFWrap: C++ application wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#ifndef DFAPPL_H
#define DFAPPL_H

#include "dfwnd.h"

class dfApplication : public dfWindow {
    MBAR& menu;
protected:
    MAPDEF(dfWindow)
    virtual bool LoadConfig()
        { return ::LoadConfig(); }
    virtual void SaveConfig()
        { ::SaveConfig(); }
    bool OnClose();
public:
    dfApplication(const std::string& ttl, MBAR& mnu,
        const Rect& rc = Rect(0,0,-1,-1));
    virtual ~dfApplication();
    void Run();
    void WriteStatus(const std::string& tx);
    void ClearStatus();
    bool GetCommandToggle(enum commands id)
        { return static_cast<bool>(
            ::GetCommandToggle(&menu, static_cast<int>(id))); }
    void SetCommandToggle(enum commands id)
        { ::SetCommandToggle(&menu, static_cast<int>(id)); }
    void ClearCommandToggle(enum commands id)
        { ::ClearCommandToggle(&menu, static_cast<int>(id)); }
};
#endif
