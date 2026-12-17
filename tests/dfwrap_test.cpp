/* dfwrap_test.cpp - headless verification of the DFWrap C++ wrapper
   classes (include/dfwrap.h): message-map dispatch through mf_WndProc,
   window geometry helpers, dialog control accessors, and
   DialogConfig save/restore. */
#include "dfwrap.h"
#include "vga_emu.h"
#include "greatest.h"
#include <cstdio>
#include <cstring>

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

/* one application window is shared by all tests (ApplicationWindow
   is a singleton) */
static dfApplication *g_app;

TEST app_properties(void)
{
    ASSERT(ApplicationWindow != NULL);
    ASSERT(g_app->isMaximized());
    ASSERT(g_app->isAttributeSet(HASSTATUSBAR));
    ASSERT_EQ(SCREENWIDTH, g_app->Width());
    ASSERT_EQ(SCREENHEIGHT, g_app->Height());
    ASSERT(g_app->ClWidth() > 0 && g_app->ClHeight() > 0);

    g_app->PositionCursor(3, 4);
    ASSERT_EQ(3, g_app->Column());
    ASSERT_EQ(4, g_app->Row());
    g_app->CursorHome();
    ASSERT_EQ(0, g_app->Column());

    g_app->WriteStatus("ready");
    g_app->ClearStatus();
    PASS();
}

TEST dialog_accessors_and_config(void)
{
    dfDialog *dlg, *dlg2;
    DialogConfig cfg;
    int i, left, top;
    char buf[64];

    dlg = new dfDialog(TestDlg);
    dlg->doModeless();
    for (i = 0; i < 3; i++)
        dispatch_message();

    ASSERT(dlg->isRunning());
    ASSERT(dlg->isEmpty(ID_DFEDIT));

    dlg->SetWindowText(ID_DFEDIT, "hello");
    ASSERT_STR_EQ("hello", dlg->GetWindowText(ID_DFEDIT));
    ASSERT(!dlg->isEmpty(ID_DFEDIT));

    dlg->SetControlText(ID_DFEDIT, "spec", EDITBOX);
    ASSERT_STR_EQ("spec", dlg->GetControlText(ID_DFEDIT, EDITBOX));

    ASSERT(!dlg->GetControlSetting(ID_DFCHECK));
    dlg->SetControlOn(ID_DFCHECK);
    ASSERT(dlg->GetControlSetting(ID_DFCHECK));
    dlg->SetControlOff(ID_DFCHECK);
    ASSERT(!dlg->GetControlSetting(ID_DFCHECK));

    dlg->EnableCommandButton(ID_OK);
    dlg->DisableCommandButton(ID_OK);
    ASSERT_EQ(OFF, isControlOn(const_cast<DBOX *>(&dlg->DBox()),
                               ID_OK, BUTTON));

    ASSERT_EQ(0, dlg->GetLineCount(ID_DFLIST));
    dlg->AddWindowText(ID_DFLIST, "one");
    dlg->AddWindowText(ID_DFLIST, "two");
    ASSERT_EQ(2, dlg->GetLineCount(ID_DFLIST));
    dlg->GetLBTextLine(ID_DFLIST, 1, buf);
    ASSERT_STR_EQ("two", buf);
    dlg->SetLBSelection(ID_DFLIST, 0);
    ASSERT_EQ(0, dlg->GetLBSelection(ID_DFLIST));
    dlg->GetSelectedLBText(ID_DFLIST, buf);
    ASSERT_STR_EQ("one", buf);

    dlg->MoveControl(ID_DFEDIT, 4, 3);
    dlg->SizeControl(ID_DFEDIT, 1, 22);
    dlg->PaintControl(ID_DFEDIT);
    dlg->SetControlFocus(ID_DFEDIT);

    dlg->DialogTextCopy(buf, ID_DFEDIT, sizeof buf);
    ASSERT_STR_EQ("spec", buf);

    /* save geometry, then restore it into a not-yet-created dialog */
    left = dlg->Left();
    top = dlg->Top();
    cfg.SaveDialog(*dlg);

    dlg2 = new dfDialog(TestDlg2);
    cfg.RestoreDialog(*dlg2);
    dlg2->doModeless();
    for (i = 0; i < 3; i++)
        dispatch_message();

    ASSERT_EQ(left, dlg2->Left());
    ASSERT_EQ(top, dlg2->Top());
    ASSERT(dlg2->isRunning());

    dlg->CloseWindow();
    ASSERT(!dlg->isRunning());
    dlg2->CloseWindow();
    ASSERT(!dlg2->isRunning());

    delete dlg;
    delete dlg2;
    PASS();
}

TEST command_map_dispatch(void)
{
    TestWnd tw;
    tw.SendCommand(ID_DFCHECK);
    ASSERT(tw.GotCmd());
    tw.SendCommand(ID_SAVE);   /* no CMD entry: base dispatch */
    tw.CloseWindow();
    PASS();
}

TEST keyboard_cursor_through_message_map(void)
{
    int i;
    /* KEYBOARD_CURSOR through the message-map layer: the wrapped
       editbox must show the VGA cursor and track cursor moves -
       the edit.cpp symptom was a cursor stuck at a stale position */
    EditDocSim doc;
    doc.SetFocus();
    for (i = 0; i < 3; i++)
        dispatch_message();
    ASSERT(g_vga_renderer->vga_state.cursor_visible);
    doc.SendMessage(KEYBOARD_CURSOR, 3, 2);
    ASSERT_EQ(doc.ClientLeft() + 3,
              g_vga_renderer->vga_state.cursor_col);
    ASSERT_EQ(doc.ClientTop() + 2,
              g_vga_renderer->vga_state.cursor_row);
    doc.CloseWindow();
    PASS();
}

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();

    if (!vga_init("dfwrap_test") || !init_messages())
        return EXIT_FAILURE;

    Argv = argv;
    strcpy(DFlatApplication, "dfwraptest");

    set_initializing(TRUE);
    g_app = new dfApplication("DFWrap Test", TestMenu);
    set_initializing(FALSE);
    if (ApplicationWindow == NULL)
        return EXIT_FAILURE;

    RUN_TEST(app_properties);
    RUN_TEST(dialog_accessors_and_config);
    RUN_TEST(command_map_dispatch);
    RUN_TEST(keyboard_cursor_through_message_map);
    GREATEST_MAIN_END();
}
