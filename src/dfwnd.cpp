/* ----------- dfwnd.cpp ------------ */
/* DFWrap: C++ window wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#include "dfwrap.h"

dfWindow *dfWindow::s_pPendingWindow;

void dfWindow::CommonConstructor() {
    m_Window = nullptr;
    m_Param1 = 0;
    m_Param2 = 0;
}

dfWindow::dfWindow() {
    CommonConstructor();
}

dfWindow::dfWindow(CLASS cl, const std::string &ttl, const Rect &rc, void *ext, int attrib) {
    CommonConstructor();
    Create(cl, ttl, rc, ext, attrib);
}

void dfWindow::Create(CLASS cl, const std::string &ttl, const Rect &rc, void *ext, int attrib) {
    if (cl == APPLICATION)
        df_msg_init();
    s_pPendingWindow = this;
    m_Window = df_window_create(cl, ttl.c_str(), rc.Left(), rc.Top(), rc.Height(), rc.Width(), ext, nullptr, &dfWindow::WindowProc, attrib);
    assert(m_Window != nullptr);
}

int dfWindow::WindowProc(WINDOW wnd, MESSAGE msg, PARAM pr1, PARAM pr2) {
    bool rtn = false;
    dfWindow *This;
    if (wnd->wrapper == nullptr) {
        assert(s_pPendingWindow != nullptr);
        wnd->wrapper = s_pPendingWindow;
        s_pPendingWindow->m_Window = wnd;
        s_pPendingWindow = nullptr;
    }
    This = static_cast<dfWindow *>(wnd->wrapper);
    This->m_Param1 = pr1;
    This->m_Param2 = pr2;
    This->m_Message = msg;
    if (msg == COMMAND)
        rtn = This->DispatchDFCommand(static_cast<int>(pr1));
    else
        rtn = This->DispatchDFMessage(msg);
    // --- done again because of reentrant calls
    This->m_Param1 = pr1;
    This->m_Param2 = pr2;
    This->m_Message = msg;
    if (rtn && msg == CLOSE_WINDOW)
        This->m_Window = nullptr;
    return rtn;
}

void dfWindow::SetWindowRectangle(Rect rc) {
    m_Window->rc = rc;
    m_Window->ht = rc.Height();
    m_Window->wd = rc.Width();
}

void dfWindow::WriteChar(int ch) {
    df_config_set_standard(m_Window);
    df_window_put_char(m_Window, ch, m_Window->CurrCol, m_Window->WndRow);
}

void dfWindow::PositionCursor(int x, int y) {
    SetColumn(x);
    SetRow(y);
    SetCursor();
}

void dfWindow::CursorUp(int ct) {
    while (ct-- && m_Window->WndRow) {
        m_Window->WndRow--;
        SetCursor();
    }
}

void dfWindow::CursorDown(int ct) {
    while (ct-- && m_Window->WndRow < ClientHeight()) {
        m_Window->WndRow++;
        SetCursor();
    }
}

void dfWindow::CursorRight(int ct) {
    while (ct-- && m_Window->CurrCol < ClientWidth()) {
        m_Window->CurrCol++;
        SetCursor();
    }
}

void dfWindow::CursorLeft(int ct) {
    while (ct-- && m_Window->CurrCol) {
        m_Window->CurrCol--;
        SetCursor();
    }
}

void dfWindow::ClearScreen() {
    SendMessage(CLEARTEXT);
    Paint();
    PositionCursor(0, 0);
}

void dfWindow::ClearToEndOfLine() {
    int col = m_Window->CurrCol;
    df_config_set_standard(m_Window);
    while (col < ClientWidth())
        df_window_put_char(m_Window, ' ', col++, m_Window->WndRow);
}

void dfWindow::SetTitle(const char *ttl) {
    df_window_add_title(m_Window, ttl);
}

void dfWindow::WriteLine(const char *str, int x, int y, bool pad) {
    df_window_write_line(m_Window, const_cast<char *>(str), x, y, pad);
}

void dfWindow::PutChar(int c, int x, int y) {
    df_window_put_char(m_Window, c, x, y);
}

void dfWindow::CopyToClipboard() {
    df_clipboard_copy(m_Window);
}

bool dfWindow::PasteFromClipboard() {
    return df_clipboard_paste(m_Window);
}

void dfWindow::CopyTextToClipboard(const char *text) {
    df_clipboard_copy_text(text);
}

bool dfWindow::PasteText(char *buf, unsigned len) {
    return df_clipboard_paste_text(m_Window, buf, len);
}

bool dfWindow::HasClipboardText() {
    return df_clipboard_has_text();
}

void dfWindow::ShowHelp(const char *topic) {
    df_help_display(m_Window, const_cast<char *>(topic));
}

char *dfWindow::HelpComment(const char *topic) {
    return df_help_comment(const_cast<char *>(topic));
}

void dfWindow::SearchText() {
    df_search_text(m_Window);
}

void dfWindow::SearchNext() {
    df_search_next(m_Window);
}

void dfWindow::ReplaceText() {
    df_search_replace(m_Window);
}
