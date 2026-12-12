/* ----------- dfdial.h ------------ */
/* DFWrap: C++ dialog wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#ifndef DFDIAL_H
#define DFDIAL_H

#include "dfwnd.h"

/* Upper bound for the per-control rectangles remembered by
   DialogConfig (the DBOX control list itself is sentinel-
   terminated; this only caps the saved geometry). */
#define DFWRAP_MAX_CONTROLS 32

class dfDialog : public dfWindow    {
    DBOX m_dbox;
    bool OnClose();
    bool OnSize();
    bool OnMove();
    bool OnLBChoose();
protected:
    MAPDEF(dfWindow)
    bool KeepLBSelectionInView(enum commands id);
    bool m_isrunning;
public:
    dfDialog(DBOX& db) : m_dbox(db), m_isrunning(false)
        { }
    virtual ~dfDialog()
        { }
    bool doModal();
    void doModeless();
    bool isRunning() const
        { return m_isrunning; }
    void SetTitle(const char *title);
    void SetControlFocus(enum commands id);
    void SetControlText(enum commands id, const char *t,
                        CLASS cl = static_cast<CLASS>(-1));
    const char *GetControlText(enum commands id,
                               CLASS cl = static_cast<CLASS>(-1));
    int SendCtlMessage(enum commands id, MESSAGE msg,
                       PARAM pr1=0, PARAM pr2=0);
    void SetWindowText(enum commands id, const char *t)
        { SendCtlMessage(id, SETTEXT, reinterpret_cast<PARAM>(t)); }
    char *GetWindowText(enum commands id) const;
    void AddWindowText(enum commands id, const char *t)
        { SendCtlMessage(id, ADDTEXT, reinterpret_cast<PARAM>(t)); }
    bool TextChanged(enum commands id);
    void ClearWindowText(enum commands id)
        { SendCtlMessage(id, CLEARTEXT); }
    int GetLineCount(enum commands id);
    int GetLBSelection(enum commands id)
        { return SendCtlMessage(id, LB_CURRENTSELECTION); }
    void SetLBSelection(enum commands id, int sel)
        { SendCtlMessage(id, LB_SETSELECTION, sel); }
    void GetLBTextLine(enum commands id, int lno, char *t)
        { SendCtlMessage(id, LB_GETTEXT, reinterpret_cast<PARAM>(t), lno); }
    void GetSelectedLBText(enum commands id, char *t);
    int  DeleteSelectedLBLine(enum commands id, char *prompt = 0);
    void InsertTextLine(enum commands id, int lno, char *t)
        { SendCtlMessage(id, INSERTTEXT, reinterpret_cast<PARAM>(t), lno); }
    void DeleteTextLine(enum commands id, int lno)
        { SendCtlMessage(id, DELETETEXT, lno); }
    void PaintControl(enum commands id)
        { SendCtlMessage(id, PAINT); }
    void MoveControl(enum commands id, int x, int y);
    void SizeControl(enum commands id, int h, int w);
    void SetControlOn(enum commands id);
    void SetControlOff(enum commands id);
    bool GetControlSetting(enum commands id);
    void EnableCommandButton(enum commands id)
        { EnableButton(&m_dbox, id); }
    void DisableCommandButton(enum commands id)
        { DisableButton(&m_dbox, id); }
    void SetProtection(enum commands id);
    void SetControlWindowAttribute(enum commands id, int attrib);
    void ResetControlWindowAttribute(enum commands id, int attrib);
    bool isEmpty(enum commands id) const;
    const DBOX& DBox() const
        { return m_dbox; }
    void DialogTextCopy(char *s1, enum commands id, int len);
    friend class DialogConfig;
};
class DialogConfig  {
    bool maximized;               // true if DB was maximized
    Rect rc;                // DB position, size
    Rect rrc;               // DB restored configuration
    Rect ctls[DFWRAP_MAX_CONTROLS]; // control positions, sizes
    int nctls;              // number of saved control rects
    int restattrib;         // restored attribute
public:
    DialogConfig() : maximized(false),
        rc(0,0,-1,-1), rrc(0,0,-1,-1), nctls(0)
        { }
    void SaveDialog(dfDialog& db);
    void RestoreDialog(dfDialog& db);
};
#endif
