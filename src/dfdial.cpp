/* ----------- dfdial.cpp ------------ */
/* DFWrap: C++ dialog wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#include "dfwrap.h"

MSGMAP(dfDialog)
MSG(LB_CHOOSE, OnListBoxChoose)
MSG(SIZE, OnSize)
MSG(MOVE, OnMove)
MSG(CLOSE_WINDOW, OnClose)
ENDMAP

bool dfDialog::OnListBoxChoose() {
    PostCommand(ID_OK);
    return true;
}

bool dfDialog::OnClose() {
    m_IsRunning = false;
    return true;
}

bool dfDialog::RunModal() {
    s_pPendingWindow = this;
    m_IsRunning = true;
    return df_dial_dialog(nullptr, &m_DBox, true, WindowProc);
}

void dfDialog::ShowModeless() {
    s_pPendingWindow = this;
    m_IsRunning = true;
    df_dial_dialog(nullptr, &m_DBox, false, WindowProc);
}

void dfDialog::SetTitle(const char *title) {
    m_DBox.dwnd.title = const_cast<char *>(title);
    if (m_IsRunning)
        SendMessage(BORDER);
}

bool dfDialog::OnMove() {
    m_DBox.dwnd.x = static_cast<int>(m_Param1);
    m_DBox.dwnd.y = static_cast<int>(m_Param2);
    return true;
}

bool dfDialog::OnSize() {
    m_DBox.dwnd.x = Left();
    m_DBox.dwnd.y = Top();
    m_DBox.dwnd.w = static_cast<int>(m_Param1) - Left() + 1;
    m_DBox.dwnd.h = static_cast<int>(m_Param2) - Top() + 1;
    return true;
}

void dfDialog::SetControlText(int id, const char *t, CLASS cl) {
    df_dial_set_text(&m_DBox, id, const_cast<char *>(t), cl);
}

const char *dfDialog::GetControlText(int id, CLASS cl) {
    return df_dial_get_text_string(&m_DBox, id, cl);
}

void dfDialog::SetControlFocus(int id) {
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    if (cwnd != nullptr)
        ::df_msg_send(cwnd, SETFOCUS, true, 0);
}

int dfDialog::SendControlMessage(int id, MESSAGE msg, PARAM pr1, PARAM pr2) {
    int rtn = -1;
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    if (cwnd != nullptr) {
        MESSAGE svmsg = m_Message;
        PARAM svp1 = m_Param1;
        PARAM svp2 = m_Param2;
        rtn = ::df_msg_send(cwnd, msg, pr1, pr2);
        m_Param1 = svp1;
        m_Param2 = svp2;
        m_Message = svmsg;
    }
    return rtn;
}

char *dfDialog::GetWindowText(int id) const {
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    if (cwnd != nullptr)
        return df_window_text(cwnd);
    return nullptr;
}

bool dfDialog::HasTextChanged(int id) const {
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    if (cwnd != nullptr)
        return static_cast<bool>(cwnd->TextChanged);
    return false;
}

int dfDialog::GetLineCount(int id) const {
    int ct = 0;
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    if (cwnd != nullptr)
        ct = df_window_text_line_count(cwnd);
    return ct;
}

void dfDialog::GetSelectedListBoxText(int id, char *t) {
    int sel = GetListBoxSelection(id);
    if (sel != -1)
        GetListBoxTextLine(id, sel, t);
    else
        *t = '\0';
}

int dfDialog::DeleteSelectedListBoxLine(int id, char *prompt) {
    int count = GetLineCount(id);
    if (count > 0) {
        int sel = GetListBoxSelection(id);
        if (sel != -1) {
            if (prompt == nullptr || df_msgbox_yes_no(prompt)) {
                DeleteTextLine(id, sel);
                if (sel == count - 1)
                    SetListBoxSelection(id, sel - 1);
                KeepListBoxSelectionInView(id);
                PaintControl(id);
                SetControlFocus(id);
                return sel;
            }
        }
    }
    return -1;
}

void dfDialog::MoveControl(int id, int x, int y) {
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    CTLWINDOW *ct = df_dial_find_command(&m_DBox, id, -1);
    if (cwnd != nullptr && ct != nullptr) {
        int oldx = ct->dwnd.x;
        int oldy = ct->dwnd.y;
        x = x == -1 ? oldx : x;
        y = y == -1 ? oldy : y;
        int difx = x - oldx;
        int dify = y - oldy;
        if (difx || dify) {
            ct->dwnd.x = x;
            ct->dwnd.y = y;
            SendControlMessage(id, MOVE, df_window_left(cwnd) + difx, df_window_top(cwnd) + dify);
        }
    }
}

void dfDialog::SizeControl(int id, int h, int w) {
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    CTLWINDOW *ct = df_dial_find_command(&m_DBox, id, -1);
    if (cwnd != nullptr && ct != nullptr) {
        ct->dwnd.h = h;
        ct->dwnd.w = w;
        SendControlMessage(id, SIZE, df_window_left(cwnd) + w - 1, df_window_top(cwnd) + h - 1);
    }
}

void dfDialog::SetControlOn(int id) {
    CTLWINDOW *ct = df_dial_find_command(&m_DBox, id, RADIOBUTTON);
    if (ct != nullptr)
        df_radio_push(&m_DBox, id);
    else
        df_dial_set_check_box(&m_DBox, id);
    PaintControl(id);
}

void dfDialog::SetControlOff(int id) {
    df_dial_clear_check_box(&m_DBox, id);
    PaintControl(id);
}

bool dfDialog::IsControlOn(int id) {
    CTLWINDOW *ct = df_dial_find_command(&m_DBox, id, RADIOBUTTON);
    if (ct != nullptr)
        return df_radio_setting(&m_DBox, id);
    return df_checkbox_setting(&m_DBox, id);
}

void dfDialog::SetProtection(int id) {
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    if (cwnd != nullptr)
        df_window_set_protected(cwnd);
}

bool dfDialog::KeepListBoxSelectionInView(int id) {
    bool rtn = false;
    int sel = SendControlMessage(id, LB_CURRENTSELECTION);
    if (sel != -1) {
        WINDOW cwnd = df_dial_control_window(&m_DBox, id);
        if (cwnd != nullptr) {
            int top = cwnd->wtop;
            int ht = df_window_client_height(cwnd) - 1;
            int bottom = top + ht;
            if ((rtn = (sel < top)) == true)
                cwnd->wtop = sel;
            else if ((rtn = (sel > bottom)) == true)
                cwnd->wtop = sel - ht;
        }
    }
    return rtn;
}

void dfDialog::SetControlAttribute(int id, int attrib) {
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    if (cwnd != nullptr)
        df_window_add_attrib(cwnd, attrib);
}

void dfDialog::ResetControlAttribute(int id, int attrib) {
    WINDOW cwnd = df_dial_control_window(&m_DBox, id);
    if (cwnd != nullptr)
        df_window_clear_attrib(cwnd, attrib);
}

bool dfDialog::IsEmpty(int id) const {
    const char *p_txt = GetWindowText(id);
    if (p_txt != nullptr)
        while (*p_txt) {
            if (*p_txt != ' ' && *p_txt != '\n')
                return false;
            p_txt++;
        }
    return true;
}

void dfDialog::DialogTextCopy(char *s1, int id, int len) const {
    const char *s2 = GetWindowText(id);
    if (s1 != nullptr && s2 != nullptr) {
        while (*s2 && *s2 != '\n' && --len)
            *s1++ = *s2++;
        *s1 = '\0';
    }
}

void DialogConfig::RestoreDialog(dfDialog &db) {
    if (m_Rect.Width() > 1) {
        /* Window-geometry calls need a live window; before RunModal()
           the DBOX spec below is what positions the dialog. */
        if (db.m_Window != nullptr) {
            db.SetWindowRectangle(m_Rect);
            db.SetRestoredRect(m_RestoredRect);
            db.SetRestoredAttribute(m_RestoredAttrib);
            if (m_Maximized)
                // --- DB was m_Maximized when last used
                db.SetCondition(ISMAXIMIZED);
        }
        DBOX &dbox = const_cast<DBOX &>(db.DBox());
        dbox.dwnd.x = m_Rect.Left();
        dbox.dwnd.y = m_Rect.Top();
        dbox.dwnd.h = m_Rect.Height();
        dbox.dwnd.w = m_Rect.Width();
        CTLWINDOW *ct = dbox.ctl;
        for (int i = 0; i < m_NumControls && ct->Class; i++, ct++) {
            ct->dwnd.x = m_ControlRects[i].Left();
            ct->dwnd.y = m_ControlRects[i].Top();
            ct->dwnd.h = m_ControlRects[i].Height();
            ct->dwnd.w = m_ControlRects[i].Width();
        }
    }
}

void DialogConfig::SaveDialog(dfDialog &db) {
    if (db.m_Window == nullptr)
        return;
    m_Rect = db.WindowRectangle();
    m_RestoredRect = db.RestoredRect();
    m_Maximized = db.IsMaximized();
    m_RestoredAttrib = db.GetRestoredAttribute();
    m_NumControls = 0;
    const CTLWINDOW *ct = db.DBox().ctl;
    while (m_NumControls < DFWRAP_MAX_CONTROLS && ct->Class) {
        m_ControlRects[m_NumControls] = Rect(ct->dwnd.x, ct->dwnd.y, ct->dwnd.h, ct->dwnd.w);
        m_NumControls++;
        ct++;
    }
}

void dfDialog::PutRange(int id, const VALUERANGE &range) {
    if (m_Window != nullptr)
        df_dial_put_range(m_Window, id, &range);
}

bool dfDialog::GetRange(int id, VALUERANGE &range) {
    return m_Window != nullptr && df_dial_get_range(m_Window, id, &range);
}

bool dfDialog::PutValue(int id, double value) {
    return m_Window != nullptr && df_dial_put_value(m_Window, id, value);
}

bool dfDialog::GetValue(int id, double &out) {
    return m_Window != nullptr && df_dial_get_value(m_Window, id, &out);
}

bool dfDialog::CheckValue(int id) {
    return m_Window != nullptr && df_dial_check_value(m_Window, id);
}

void dfDialog::SetFocusCursor() {
    if (m_Window != nullptr)
        df_dial_set_focus_cursor(m_Window);
}

CTLWINDOW *dfDialog::FindControl(int id, int cl) {
    return df_dial_find_command(&m_DBox, id, cl);
}

CTLWINDOW *dfDialog::ControlFromWindow(WINDOW cwnd) {
    return df_dial_window_control(&m_DBox, cwnd);
}

void dfDialog::ClearAll() {
    df_dial_clear();
}
