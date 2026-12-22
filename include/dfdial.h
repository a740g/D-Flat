/* ----------- dfdial.h ------------ */
/* DFWrap: C++ dialog wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#ifndef DFDIAL_H
#define DFDIAL_H

#ifndef __cplusplus
#error "dfdial.h is a C++ header - include it from C++ only"
#endif

#include "dfwnd.h"

/* Upper bound for the per-control rectangles remembered by
   DialogConfig (the DBOX control list itself is sentinel-
   terminated; this only caps the saved geometry). */
#define DFWRAP_MAX_CONTROLS 32

class dfDialog : public dfWindow {
    DBOX m_dbox;
    bool OnClose();
    bool OnSize();
    bool OnMove();
    bool OnLBChoose();

  protected:
    MAPDEF(dfWindow)
    bool KeepLBSelectionInView(int id);
    bool m_isrunning;

  public:
    dfDialog(DBOX &db) : m_dbox(db), m_isrunning(false) {}

    virtual ~dfDialog() {}

    bool doModal();
    void doModeless();

    bool isRunning() const {
        return m_isrunning;
    }

    void SetTitle(const char *title);
    void SetControlFocus(int id);
    void SetControlText(int id, const char *t, CLASS cl = static_cast<CLASS>(-1));
    const char *GetControlText(int id, CLASS cl = static_cast<CLASS>(-1));
    int SendCtlMessage(int id, MESSAGE msg, PARAM pr1 = 0, PARAM pr2 = 0);

    void SetWindowText(int id, const char *t) {
        SendCtlMessage(id, SETTEXT, reinterpret_cast<PARAM>(t));
    }

    char *GetWindowText(int id) const;

    void AddWindowText(int id, const char *t) {
        SendCtlMessage(id, ADDTEXT, reinterpret_cast<PARAM>(t));
    }

    bool TextChanged(int id);

    void ClearWindowText(int id) {
        SendCtlMessage(id, CLEARTEXT);
    }

    int GetLineCount(int id);

    int GetLBSelection(int id) {
        return SendCtlMessage(id, LB_CURRENTSELECTION);
    }

    void SetLBSelection(int id, int sel) {
        SendCtlMessage(id, LB_SETSELECTION, sel);
    }

    void GetLBTextLine(int id, int lno, char *t) {
        SendCtlMessage(id, LB_GETTEXT, reinterpret_cast<PARAM>(t), lno);
    }

    void GetSelectedLBText(int id, char *t);
    int DeleteSelectedLBLine(int id, char *prompt = 0);

    void InsertTextLine(int id, int lno, char *t) {
        SendCtlMessage(id, INSERTTEXT, reinterpret_cast<PARAM>(t), lno);
    }

    void DeleteTextLine(int id, int lno) {
        SendCtlMessage(id, DELETETEXT, lno);
    }

    void PaintControl(int id) {
        SendCtlMessage(id, PAINT);
    }

    void MoveControl(int id, int x, int y);
    void SizeControl(int id, int h, int w);
    void SetControlOn(int id);
    void SetControlOff(int id);
    bool GetControlSetting(int id);

    void EnableCommandButton(int id) {
        df_dial_enable_button(&m_dbox, id);
    }

    void DisableCommandButton(int id) {
        df_dial_disable_button(&m_dbox, id);
    }

    void SetProtection(int id);
    void SetControlWindowAttribute(int id, int attrib);
    void ResetControlWindowAttribute(int id, int attrib);
    bool isEmpty(int id) const;

    const DBOX &DBox() const {
        return m_dbox;
    }

    void DialogTextCopy(char *s1, int id, int len);
    friend class DialogConfig;
};

class DialogConfig {
    bool maximized;                 // true if DB was maximized
    Rect rc;                        // DB position, size
    Rect rrc;                       // DB restored configuration
    Rect ctls[DFWRAP_MAX_CONTROLS]; // control positions, sizes
    int nctls;                      // number of saved control rects
    int restattrib;                 // restored attribute
  public:
    DialogConfig() : maximized(false), rc(0, 0, -1, -1), rrc(0, 0, -1, -1), nctls(0) {}

    void SaveDialog(dfDialog &db);
    void RestoreDialog(dfDialog &db);
};
#endif
