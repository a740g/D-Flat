/* ------------- sysmenu.c ------------ */

#include "dflat.h"

int df_menu_system_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int mx, my;
    WINDOW wnd1;
    switch (msg)    {
        case CREATE_WINDOW:
            wnd->holdmenu = df_menu_state()->active;
            df_menu_state()->active = df_system_menu();
            df_system_menu()->PullDown[0].Selection = 0;
            break;
        case LEFT_BUTTON:
            wnd1 = df_window_parent(wnd);
            mx = (int) p1 - df_window_left(wnd1);
            my = (int) p2 - df_window_top(wnd1);
            if (df_window_hit_control_box(wnd1, mx, my))
                return true;
            break;
        case LB_CHOOSE:
            /* Forward the command straight to the owning window and
               close. This is not delegated to df_popdown_wndproc: its
               LB_CHOOSE posts COMMAND back to this window, which
               must not outlive the CLOSE_WINDOW below, and inactive
               selections would additionally post CLOSE_POPDOWN,
               leading to a second close of this window. The System
               Menu has no cascaded or toggle items, so the simple
               path below covers every selection. CLOSE_WINDOW is
               queued first so the popdown is gone (and has told its
               parent DEADCHILD) before the command is dispatched. */
            df_msg_post(wnd, CLOSE_WINDOW, 0, 0);
            if (wnd->mnu != NULL && wnd->mnu->Selections != NULL)    {
                struct PopDown *pd = wnd->mnu->Selections + (int)p1;
                wnd->mnu->Selection = (int)p1;
                if (pd->SelectionTitle != NULL &&
                        !(pd->Attrib & INACTIVE))    {
                    df_menu_state()->current_selection = (int)p1;
                    df_msg_post(df_window_parent(wnd), COMMAND,
                                pd->ActionId, 0);
                }
            }
            return true;
        case DOUBLE_CLICK:
            if (p2 == df_window_top(df_window_parent(wnd)))    {
                df_msg_post(df_window_parent(wnd), msg, p1, p2);
                df_msg_send(wnd, CLOSE_WINDOW, true, 0);
            }
            return true;
        case SHIFT_CHANGED:
            return true;
        case CLOSE_WINDOW:
            df_menu_state()->active = wnd->holdmenu;
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

/* ------- Build a system menu -------- */
void df_menu_build_system(WINDOW wnd)
{
	int lf, tp, ht, wd;
    WINDOW SystemMenuWnd;

    df_system_menu()->PullDown[0].Selections[6].Accelerator = 
        (df_window_class(wnd) == APPLICATION ? ALT_F4 : CTRL_F4);

    lf = df_window_left(wnd)+1;
    tp = df_window_top(wnd)+1;
    ht = df_menu_height(df_system_menu()->PullDown[0].Selections);
    wd = df_menu_width(df_system_menu()->PullDown[0].Selections);

    if (lf+wd > df_screen_get_width()-1)
        lf = (df_screen_get_width()-1) - wd;
    if (tp+ht > df_screen_get_height()-2)
        tp = (df_screen_get_height()-2) - ht;

    SystemMenuWnd = df_window_create(POPDOWNMENU, NULL,
                lf,tp,ht,wd,NULL,wnd,df_menu_system_proc, 0);

    if (wnd->condition == ISRESTORED)
        df_menu_deactivate(df_system_menu(), ID_SYSRESTORE);
    else
        df_menu_activate(df_system_menu(), ID_SYSRESTORE);

    if (df_window_test_attrib(wnd, MOVEABLE)
            && wnd->condition != ISMAXIMIZED
                )
        df_menu_activate(df_system_menu(), ID_SYSMOVE);
    else
        df_menu_deactivate(df_system_menu(), ID_SYSMOVE);

    if (wnd->condition != ISRESTORED ||
            df_window_test_attrib(wnd, SIZEABLE) == false)
        df_menu_deactivate(df_system_menu(), ID_SYSSIZE);
    else
        df_menu_activate(df_system_menu(), ID_SYSSIZE);

    if (wnd->condition == ISMINIMIZED ||
            df_window_test_attrib(wnd, MINMAXBOX | NOMINIMIZE) != MINMAXBOX)
        df_menu_deactivate(df_system_menu(), ID_SYSMINIMIZE);
    else
        df_menu_activate(df_system_menu(), ID_SYSMINIMIZE);

    if (wnd->condition != ISRESTORED ||
            df_window_test_attrib(wnd, MINMAXBOX | NOMAXIMIZE) != MINMAXBOX)
        df_menu_deactivate(df_system_menu(), ID_SYSMAXIMIZE);
    else
        df_menu_activate(df_system_menu(), ID_SYSMAXIMIZE);

    df_msg_send(SystemMenuWnd, BUILD_SELECTIONS,
                (PARAM) &df_system_menu()->PullDown[0], 0);
    df_msg_send(SystemMenuWnd, SETFOCUS, true, 0);
    df_msg_send(SystemMenuWnd, SHOW_WINDOW, 0, 0);
}
