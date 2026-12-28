/* ----------- dfdial.h ------------ */
/* DFWrap: C++ dialog wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#ifndef DFDIAL_H
#define DFDIAL_H

#ifndef __cplusplus
#    error "dfdial.h is a C++ header - include it from C++ only"
#endif

#include "dfwnd.h"

/* Upper bound for the per-control rectangles remembered by
   DialogConfig (the DBOX control list itself is sentinel-
   terminated; this only caps the saved geometry). */
#define DFWRAP_MAX_CONTROLS 32

class dfDialog : public dfWindow {
    DBOX m_DBox;
    bool OnClose();
    bool OnSize();
    bool OnMove();
    bool OnListBoxChoose();

  protected:
    MAPDEF(dfWindow)
    bool KeepListBoxSelectionInView(int id);
    bool m_IsRunning;

  public:
    dfDialog(DBOX &db) : m_DBox(db), m_IsRunning(false) {}

    virtual ~dfDialog() {}

    bool RunModal();
    void ShowModeless();

    bool IsRunning() const {
        return m_IsRunning;
    }

    void SetTitle(const char *title);
    void SetControlFocus(int id);
    void SetControlText(int id, const char *t, CLASS cl = static_cast<CLASS>(-1));
    const char *GetControlText(int id, CLASS cl = static_cast<CLASS>(-1));
    int SendControlMessage(int id, MESSAGE msg, PARAM pr1 = 0, PARAM pr2 = 0);

    void SetWindowText(int id, const char *t) {
        SendControlMessage(id, SETTEXT, reinterpret_cast<PARAM>(t));
    }

    char *GetWindowText(int id) const;

    void AddWindowText(int id, const char *t) {
        SendControlMessage(id, ADDTEXT, reinterpret_cast<PARAM>(t));
    }

    bool HasTextChanged(int id) const;

    void ClearWindowText(int id) {
        SendControlMessage(id, CLEARTEXT);
    }

    int GetLineCount(int id) const;

    int GetListBoxSelection(int id) {
        return SendControlMessage(id, LB_CURRENTSELECTION);
    }

    void SetListBoxSelection(int id, int sel) {
        SendControlMessage(id, LB_SETSELECTION, sel);
    }

    void GetListBoxTextLine(int id, int lno, char *t) {
        SendControlMessage(id, LB_GETTEXT, reinterpret_cast<PARAM>(t), lno);
    }

    void GetSelectedListBoxText(int id, char *t);
    int DeleteSelectedListBoxLine(int id, char *prompt = 0);

    void InsertTextLine(int id, int lno, char *t) {
        SendControlMessage(id, INSERTTEXT, reinterpret_cast<PARAM>(t), lno);
    }

    void DeleteTextLine(int id, int lno) {
        SendControlMessage(id, DELETETEXT, lno);
    }

    void PaintControl(int id) {
        SendControlMessage(id, PAINT);
    }

    void MoveControl(int id, int x, int y);
    void SizeControl(int id, int h, int w);
    void SetControlOn(int id);
    void SetControlOff(int id);
    bool IsControlOn(int id);

    void EnableCommandButton(int id) {
        df_dial_enable_button(&m_DBox, id);
    }

    void DisableCommandButton(int id) {
        df_dial_disable_button(&m_DBox, id);
    }

    void SetProtection(int id);
    void SetControlAttribute(int id, int attrib);
    void ResetControlAttribute(int id, int attrib);
    bool IsEmpty(int id) const;

    /* ---- VALUEBOX numeric accessors (live dialog window) ---- */
    void PutRange(int id, const VALUERANGE &range);
    bool GetRange(int id, VALUERANGE &range);
    bool PutValue(int id, double value);
    bool GetValue(int id, double &out);
    bool CheckValue(int id);

    /* Place the text cursor in the dialog's focused control. */
    void SetFocusCursor();

    /* ---- control lookup ---- */
    CTLWINDOW *FindControl(int id, int cl = -1);
    CTLWINDOW *ControlFromWindow(WINDOW cwnd);

    const DBOX &DBox() const {
        return m_DBox;
    }

    void DialogTextCopy(char *s1, int id, int len) const;

    /* Release text buffers held by all dialog resources. */
    static void ClearAll();

    /* ---- standard dialog resources ---- */
    static DBOX *SearchDialog() {
        return df_search_dialog();
    }

    static DBOX *ReplaceDialog() {
        return df_replace_dialog();
    }

    static DBOX *MsgDialog() {
        return df_msg_dialog();
    }

    static DBOX *InputDialog() {
        return df_input_dialog();
    }

    static DBOX *SliderDialog() {
        return df_slider_dialog();
    }

    static DBOX *DisplayDialog() {
        return df_display_dialog();
    }

    static DBOX *WindowsDialog() {
        return df_windows_dialog();
    }

    static DBOX *LogDialog() {
        return df_log_dialog();
    }

    static DBOX *HelpDialog() {
        return df_help_dialog();
    }

    friend class DialogConfig;
};

class DialogConfig {
    bool m_Maximized;                         // true if DB was maximized
    Rect m_Rect;                              // DB position, size
    Rect m_RestoredRect;                      // DB restored configuration
    Rect m_ControlRects[DFWRAP_MAX_CONTROLS]; // control positions, sizes
    int m_NumControls;                        // number of saved control rects
    int m_RestoredAttrib;                     // restored attribute
  public:
    DialogConfig() : m_Maximized(false), m_Rect(0, 0, -1, -1), m_RestoredRect(0, 0, -1, -1), m_NumControls(0) {}

    void SaveDialog(dfDialog &db);
    void RestoreDialog(dfDialog &db);
};
#endif
