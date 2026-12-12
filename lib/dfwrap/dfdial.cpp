/* ----------- dfdial.cpp ------------ */
/* DFWrap: C++ dialog wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#include "dfwrap.h"

MSGMAP(dfDialog)
    MSG(LB_CHOOSE,    OnLBChoose)
    MSG(SIZE,         OnSize)
    MSG(MOVE,         OnMove)
    MSG(CLOSE_WINDOW, OnClose)
ENDMAP

bool dfDialog::OnLBChoose()
{
    PostCommand(ID_OK);
    return true;
}
bool dfDialog::OnClose()
{
    m_isrunning = false;
    return true;
}
bool dfDialog::doModal()
{
    mp_cwindow = this;
    m_isrunning = true;
    return DialogBox(nullptr, &m_dbox, TRUE, mf_WndProc);
}
void dfDialog::doModeless()
{
    mp_cwindow = this;
    m_isrunning = true;
    DialogBox(nullptr, &m_dbox, FALSE, mf_WndProc);
}
void dfDialog::SetTitle(const char *title)
{
    m_dbox.dwnd.title = const_cast<char *>(title);
    if (m_isrunning)
        SendMessage(BORDER);
}
bool dfDialog::OnMove()
{
    m_dbox.dwnd.x = static_cast<int>(p1);
    m_dbox.dwnd.y = static_cast<int>(p2);
    return true;
}
bool dfDialog::OnSize()
{
    m_dbox.dwnd.x = Left();
    m_dbox.dwnd.y = Top();
    m_dbox.dwnd.w = static_cast<int>(p1)-Left()+1;
    m_dbox.dwnd.h = static_cast<int>(p2)-Top()+1;
    return true;
}
void dfDialog::SetControlText(enum commands id, const char *t, CLASS cl)
{
    SetDlgTextString(&m_dbox, id, const_cast<char *>(t), cl);
}
const char* dfDialog::GetControlText(enum commands id, CLASS cl)
{
    return GetDlgTextString(&m_dbox, id, cl);
}
void dfDialog::SetControlFocus(enum commands id)
{
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    if (cwnd != nullptr)
        ::SendMessage(cwnd, SETFOCUS, TRUE, 0);
}
int dfDialog::SendCtlMessage(enum commands id, MESSAGE msg, PARAM pr1, PARAM pr2)
{
    int rtn = -1;
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    if (cwnd != nullptr)  {
        MESSAGE svmsg = m_msg;
        PARAM svp1 = p1;
        PARAM svp2 = p2;
        rtn = ::SendMessage(cwnd, msg, pr1, pr2);
        p1 = svp1;
        p2 = svp2;
        m_msg = svmsg;
    }
    return rtn;
}
char* dfDialog::GetWindowText(enum commands id) const
{
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    if (cwnd != nullptr)
        return GetText(cwnd);
    return nullptr;
}
bool dfDialog::TextChanged(enum commands id)
{
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    if (cwnd != nullptr)
        return static_cast<bool>(cwnd->TextChanged);
    return false;
}
int dfDialog::GetLineCount(enum commands id)
{
    int ct = 0;
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    if (cwnd != nullptr)
        ct = GetTextLines(cwnd);
    return ct;
}
void dfDialog::GetSelectedLBText(enum commands id, char *t)
{
    int sel = GetLBSelection(id);
    if (sel != -1)
        GetLBTextLine(id, sel, t);
    else
        *t = '\0';
}
int dfDialog::DeleteSelectedLBLine(enum commands id, char *prompt)
{
    int count = GetLineCount(id);
    if (count > 0)  {
        int sel = GetLBSelection(id);
        if (sel != -1)  {
            if (prompt == nullptr || YesNoBox(prompt))    {
                DeleteTextLine(id, sel);
                if (sel == count-1)
                    SetLBSelection(id, sel-1);
                KeepLBSelectionInView(id);
                PaintControl(id);
                SetControlFocus(id);
                return sel;
            }
        }
    }
    return -1;
}
void dfDialog::MoveControl(enum commands id, int x, int y)
{
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    CTLWINDOW *ct = FindCommand(&m_dbox, id, -1);
    if (cwnd != nullptr && ct != nullptr)  {
        int oldx = ct->dwnd.x;
        int oldy = ct->dwnd.y;
        x = x == -1 ? oldx : x;
        y = y == -1 ? oldy : y;
        int difx = x - oldx;
        int dify = y - oldy;
        if (difx || dify)   {
            ct->dwnd.x = x;
            ct->dwnd.y = y;
            SendCtlMessage(id, MOVE, GetLeft(cwnd)+difx, GetTop(cwnd)+dify);
        }
    }
}
void dfDialog::SizeControl(enum commands id, int h, int w)
{
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    CTLWINDOW *ct = FindCommand(&m_dbox, id, -1);
    if (cwnd != nullptr && ct != nullptr)  {
        ct->dwnd.h = h;
        ct->dwnd.w = w;
        SendCtlMessage(id, SIZE, GetLeft(cwnd)+w-1, GetTop(cwnd)+h-1);
    }
}
void dfDialog::SetControlOn(enum commands id)
{
    CTLWINDOW *ct = FindCommand(&m_dbox, id, RADIOBUTTON);
    if (ct != nullptr)
        PushRadioButton(&m_dbox, id);
    else
        SetCheckBox(&m_dbox, id);
    PaintControl(id);
}
void dfDialog::SetControlOff(enum commands id)
{
    ClearCheckBox(&m_dbox, id);
    PaintControl(id);
}
bool dfDialog::GetControlSetting(enum commands id)
{
    CTLWINDOW *ct = FindCommand(&m_dbox, id, RADIOBUTTON);
    if (ct != nullptr)
        return RadioButtonSetting(&m_dbox, id);
    return CheckBoxSetting(&m_dbox, id);
}
void dfDialog::SetProtection(enum commands id)
{
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    if (cwnd != nullptr)
        SetProtected(cwnd);
}
bool dfDialog::KeepLBSelectionInView(enum commands id)
{
    bool rtn = false;
    int sel = SendCtlMessage(id, LB_CURRENTSELECTION);
    if (sel != -1)  {
        WINDOW cwnd = ControlWindow(&m_dbox, id);
        if (cwnd != nullptr)  {
            int top = cwnd->wtop;
            int ht = ClientHeight(cwnd) - 1;
            int bottom = top + ht;
            if ((rtn = (sel < top)) == true)
                cwnd->wtop = sel;
            else if ((rtn = (sel > bottom)) == true)
                cwnd->wtop = sel - ht;
        }
    }
    return rtn;
}
void dfDialog::SetControlWindowAttribute(enum commands id, int attrib)
{
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    if (cwnd != nullptr)
        AddAttribute(cwnd, attrib);
}
void dfDialog::ResetControlWindowAttribute(enum commands id, int attrib)
{
    WINDOW cwnd = ControlWindow(&m_dbox, id);
    if (cwnd != nullptr)
        ClearAttribute(cwnd, attrib);
}
bool dfDialog::isEmpty(enum commands id) const
{
    const char *p_txt = GetWindowText(id);
    if (p_txt != nullptr)
        while (*p_txt)  {
            if (*p_txt != ' ' && *p_txt != '\n')
                return false;
            p_txt++;
        }
    return true;
}
void dfDialog::DialogTextCopy(char *s1, enum commands id, int len)
{
    const char *s2 = GetWindowText(id);
    if (s1 != nullptr && s2 != nullptr)  {
        while (*s2 && *s2 != '\n' && --len)
            *s1++ = *s2++;
        *s1 = '\0';
    }
}
void DialogConfig::RestoreDialog(dfDialog& db)
{
    if (rc.Width() > 1) {
        /* Window-geometry calls need a live window; before doModal()
           the DBOX spec below is what positions the dialog. */
        if (db.m_Wnd != nullptr)  {
            db.SetWndRectangle(rc);
            db.SetRestoredRect(rrc);
            db.SetRestoredAttrib(restattrib);
            if (maximized)
                // --- DB was maximized when last used
                db.SetWndCondition(ISMAXIMIZED);
        }
        DBOX& dbox = const_cast<DBOX&>(db.DBox());
        dbox.dwnd.x = rc.Left();
        dbox.dwnd.y = rc.Top();
        dbox.dwnd.h = rc.Height();
        dbox.dwnd.w = rc.Width();
        CTLWINDOW *ct = dbox.ctl;
        for (int i = 0; i < nctls && ct->Class; i++, ct++)   {
            ct->dwnd.x = ctls[i].Left();
            ct->dwnd.y = ctls[i].Top();
            ct->dwnd.h = ctls[i].Height();
            ct->dwnd.w = ctls[i].Width();
        }
    }
}
void DialogConfig::SaveDialog(dfDialog& db)
{
    if (db.m_Wnd == nullptr)
        return;
    rc =   db.WndRectangle();
    rrc =  db.RestoredRect();
    maximized = db.isMaximized();
    restattrib = db.GetRestoredAttrib();
    nctls = 0;
    const CTLWINDOW *ct = db.DBox().ctl;
    while (nctls < DFWRAP_MAX_CONTROLS && ct->Class)   {
        ctls[nctls] = Rect(ct->dwnd.x, ct->dwnd.y,
                           ct->dwnd.h, ct->dwnd.w);
        nctls++;
        ct++;
    }
}
