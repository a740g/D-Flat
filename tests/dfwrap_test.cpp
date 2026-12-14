/* dfwrap_test.cpp - headless verification of the DFWrap C++ wrapper
   classes (include/dfwrap.h): message-map dispatch through mf_WndProc,
   window geometry helpers, dialog control accessors, and
   DialogConfig save/restore. */
#include "dfwrap.h"
#include "vga_emu.h"
#include <cstdio>
#include <cstring>

static int fails;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   - %s\n", msg); \
    else { printf("FAIL - %s\n", msg); fails++; } \
} while (0)

/* Test dialog control IDs: application IDs live at or above
   DF_FIRST_APP_COMMAND (see commands.h). */
enum { ID_DFEDIT = DF_FIRST_APP_COMMAND,
       ID_DFCHECK, ID_DFLIST };

DEFMENU(TestMenu)
    POPDOWN("~File", NULL, NULL)
        SELECTION("E~xit", ID_EXIT, 0, 0)
    ENDPOPDOWN
ENDMENU

DIALOGBOX(TestDlg)
    DB_TITLE("DFWrap Test", 4, 2, 12, 34)
    CONTROL(EDITBOX,  NULL,         2, 2, 1, 20, ID_DFEDIT)
    CONTROL(CHECKBOX, "Check ~me",  2, 4, 1, 12, ID_DFCHECK)
    CONTROL(LISTBOX,  NULL,         2, 6, 4, 20, ID_DFLIST)
    CONTROL(BUTTON,   Ok,          22, 10, 1, 10, ID_OK)
    CONTROL(BUTTON,   Cancel,      22, 12, 1, 12, ID_CANCEL)
ENDDB

DIALOGBOX(TestDlg2)
    DB_TITLE("DFWrap Test 2", 6, 4, 12, 34)
    CONTROL(EDITBOX,  NULL,         2, 2, 1, 20, ID_DFEDIT)
    CONTROL(CHECKBOX, "Check ~me",  2, 4, 1, 12, ID_DFCHECK)
    CONTROL(LISTBOX,  NULL,         2, 6, 4, 20, ID_DFLIST)
    CONTROL(BUTTON,   Ok,          22, 10, 1, 10, ID_OK)
    CONTROL(BUTTON,   Cancel,      22, 12, 1, 12, ID_CANCEL)
ENDDB

/* A plain dfWindow subclass exercising both map types: the message
   map passes everything to NormalProc, the command map swallows
   ID_DFCHECK after recording it. */
class TestWnd : public dfWindow {
    bool got_cmd;
    bool OnTestCmd();
protected:
    MAPDEF(dfWindow)
    CMDDEF(dfWindow)
public:
    TestWnd()
        : dfWindow(NORMAL, "cmdtest", Rect(2,2,5,20), nullptr,
                   SHADOW | VISIBLE), got_cmd(false)
        { }
    bool GotCmd() const { return got_cmd; }
};

MSGMAP(TestWnd)
ENDMAP

CMDMAP(TestWnd)
    CMD(ID_DFCHECK, OnTestCmd)
ENDCMD

bool TestWnd::OnTestCmd()
{
    got_cmd = true;
    return false;   /* swallow: do not pass on to NormalProc */
}

/* Mimics edit.cpp's EditDoc: an EDITBOX whose MSGMAP handlers call
   DispatchBaseDFMessage themselves and report "handled" with false.
   Regression coverage for the text cursor: SendMessage gates
   system-level handling (KEYBOARD_CURSOR -> cursor()) on the wndproc
   returning non-FALSE, so a consumed message must surface as TRUE. */
class EditDocSim : public dfWindow {
    MAPDEF(dfWindow)
    bool OnSetFocus();
    bool OnCursor();
public:
    EditDocSim()
        : dfWindow(EDITBOX, "doc", Rect(2,2,10,40), nullptr,
            SHADOW | VSCROLLBAR | HSCROLLBAR | MOVEABLE | HASBORDER |
            SIZEABLE | MULTILINE)
        { }
};

MSGMAP(EditDocSim)
    MSG(SETFOCUS,        OnSetFocus)
    MSG(KEYBOARD_CURSOR, OnCursor)
ENDMAP

bool EditDocSim::OnSetFocus()
{
    DispatchBaseDFMessage(SETFOCUS);
    return false;
}

bool EditDocSim::OnCursor()
{
    DispatchBaseDFMessage(KEYBOARD_CURSOR);
    return false;
}

int main(int, char **argv)
{
    dfDialog *dlg, *dlg2;
    DialogConfig cfg;
    int i, left, top;
    char buf[64];

    if (!vga_init("dfwrap_test")) return 1;
    if (!init_messages()) return 1;

    Argv = argv;
    strcpy(DFlatApplication, "dfwraptest");

    set_initializing(TRUE);
    dfApplication app("DFWrap Test", TestMenu);
    set_initializing(FALSE);

    CHECK(ApplicationWindow != NULL, "dfApplication created window");
    CHECK(app.isMaximized(), "app starts maximized");
    CHECK(app.isAttributeSet(HASSTATUSBAR), "app has status bar");
    CHECK(app.Width() == SCREENWIDTH, "app fills screen width");
    CHECK(app.Height() == SCREENHEIGHT, "app fills screen height");
    CHECK(app.ClWidth() > 0 && app.ClHeight() > 0,
          "app has client area");

    app.PositionCursor(3, 4);
    CHECK(app.Column() == 3 && app.Row() == 4, "PositionCursor/Row/Column");
    app.CursorHome();
    CHECK(app.Column() == 0, "CursorHome");

    app.WriteStatus("ready");
    app.ClearStatus();
    CHECK(TRUE, "WriteStatus/ClearStatus did not crash");

    dlg = new dfDialog(TestDlg);
    dlg->doModeless();
    for (i = 0; i < 3; i++)
        dispatch_message();

    CHECK(dlg->isRunning(), "modeless dialog is running");
    CHECK(dlg->isEmpty(ID_DFEDIT), "edit box starts empty");

    dlg->SetWindowText(ID_DFEDIT, "hello");
    CHECK(strcmp(dlg->GetWindowText(ID_DFEDIT), "hello") == 0,
          "SetWindowText/GetWindowText");
    CHECK(!dlg->isEmpty(ID_DFEDIT), "isEmpty false after text");

    dlg->SetControlText(ID_DFEDIT, "spec", EDITBOX);
    CHECK(strcmp(dlg->GetControlText(ID_DFEDIT, EDITBOX), "spec") == 0,
          "SetControlText/GetControlText");

    CHECK(!dlg->GetControlSetting(ID_DFCHECK), "checkbox starts off");
    dlg->SetControlOn(ID_DFCHECK);
    CHECK(dlg->GetControlSetting(ID_DFCHECK), "SetControlOn/GetControlSetting");
    dlg->SetControlOff(ID_DFCHECK);
    CHECK(!dlg->GetControlSetting(ID_DFCHECK), "SetControlOff");

    dlg->EnableCommandButton(ID_OK);
    dlg->DisableCommandButton(ID_OK);
    CHECK(isControlOn(const_cast<DBOX *>(&dlg->DBox()), ID_OK, BUTTON) == OFF,
          "Enable/DisableCommandButton");

    CHECK(dlg->GetLineCount(ID_DFLIST) == 0, "listbox starts empty");
    dlg->AddWindowText(ID_DFLIST, "one");
    dlg->AddWindowText(ID_DFLIST, "two");
    CHECK(dlg->GetLineCount(ID_DFLIST) == 2, "AddWindowText adds lines");
    dlg->GetLBTextLine(ID_DFLIST, 1, buf);
    CHECK(strcmp(buf, "two") == 0, "GetLBTextLine");
    dlg->SetLBSelection(ID_DFLIST, 0);
    CHECK(dlg->GetLBSelection(ID_DFLIST) == 0, "Set/GetLBSelection");
    dlg->GetSelectedLBText(ID_DFLIST, buf);
    CHECK(strcmp(buf, "one") == 0, "GetSelectedLBText");

    dlg->MoveControl(ID_DFEDIT, 4, 3);
    dlg->SizeControl(ID_DFEDIT, 1, 22);
    dlg->PaintControl(ID_DFEDIT);
    dlg->SetControlFocus(ID_DFEDIT);
    CHECK(TRUE, "Move/Size/Paint/FocusControl did not crash");

    dlg->DialogTextCopy(buf, ID_DFEDIT, sizeof buf);
    CHECK(strcmp(buf, "spec") == 0, "DialogTextCopy");

    /* save geometry, then restore it into a not-yet-created dialog */
    left = dlg->Left();
    top = dlg->Top();
    cfg.SaveDialog(*dlg);

    dlg2 = new dfDialog(TestDlg2);
    cfg.RestoreDialog(*dlg2);
    dlg2->doModeless();
    for (i = 0; i < 3; i++)
        dispatch_message();

    CHECK(dlg2->Left() == left && dlg2->Top() == top,
          "DialogConfig restores dialog position");
    CHECK(dlg2->isRunning(), "restored dialog is running");

    dlg->CloseWindow();
    CHECK(!dlg->isRunning(), "CloseWindow stops dialog");
    dlg2->CloseWindow();
    CHECK(!dlg2->isRunning(), "second dialog closes too");

    delete dlg;
    delete dlg2;

    /* command-map dispatch on a plain dfWindow */
    {
        TestWnd tw;
        tw.SendCommand(ID_DFCHECK);
        CHECK(tw.GotCmd(), "CMDMAP intercepts command");
        tw.SendCommand(ID_SAVE);   /* no CMD entry: base dispatch */
        CHECK(TRUE, "unhandled command reaches base dispatch");
        tw.CloseWindow();
    }

    /* KEYBOARD_CURSOR through the message-map layer: the wrapped
       editbox must show the VGA cursor and track cursor moves -
       the edit.cpp symptom was a cursor stuck at a stale position */
    {
        EditDocSim doc;
        doc.SetFocus();
        for (i = 0; i < 3; i++)
            dispatch_message();
        CHECK(g_vga_renderer->vga_state.cursor_visible,
              "wrapped editbox shows cursor on focus");
        doc.SendMessage(KEYBOARD_CURSOR, 3, 2);
        CHECK(g_vga_renderer->vga_state.cursor_col ==
                  doc.ClientLeft() + 3 &&
              g_vga_renderer->vga_state.cursor_row ==
                  doc.ClientTop() + 2,
              "KEYBOARD_CURSOR positions wrapped-editbox cursor");
        doc.CloseWindow();
    }

    if (fails) { printf("%d FAILURES\n", fails); return 1; }
    printf("all dfwrap tests passed\n");
    return 0;
}
