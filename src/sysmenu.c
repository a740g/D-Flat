/* ------------- sysmenu.c ------------ */

#include "dflat.h"

int SystemMenuProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int mx, my;
    WINDOW wnd1;
    switch (msg)    {
        case CREATE_WINDOW:
            wnd->holdmenu = ActiveMenuBar;
            ActiveMenuBar = &SystemMenu;
            SystemMenu.PullDown[0].Selection = 0;
            break;
        case LEFT_BUTTON:
            wnd1 = GetParent(wnd);
            mx = (int) p1 - GetLeft(wnd1);
            my = (int) p2 - GetTop(wnd1);
            if (HitControlBox(wnd1, mx, my))
                return true;
            break;
        case LB_CHOOSE:
            /* Forward the command straight to the owning window and
               close. This is not delegated to PopDownProc: its
               LB_CHOOSE posts COMMAND back to this window, which
               must not outlive the CLOSE_WINDOW below, and inactive
               selections would additionally post CLOSE_POPDOWN,
               leading to a second close of this window. The System
               Menu has no cascaded or toggle items, so the simple
               path below covers every selection. CLOSE_WINDOW is
               queued first so the popdown is gone (and has told its
               parent DEADCHILD) before the command is dispatched. */
            PostMessage(wnd, CLOSE_WINDOW, 0, 0);
            if (wnd->mnu != NULL && wnd->mnu->Selections != NULL)    {
                struct PopDown *pd = wnd->mnu->Selections + (int)p1;
                wnd->mnu->Selection = (int)p1;
                if (pd->SelectionTitle != NULL &&
                        !(pd->Attrib & INACTIVE))    {
                    CurrentMenuSelection = (int)p1;
                    PostMessage(GetParent(wnd), COMMAND,
                                pd->ActionId, 0);
                }
            }
            return true;
        case DOUBLE_CLICK:
            if (p2 == GetTop(GetParent(wnd)))    {
                PostMessage(GetParent(wnd), msg, p1, p2);
                SendMessage(wnd, CLOSE_WINDOW, true, 0);
            }
            return true;
        case SHIFT_CHANGED:
            return true;
        case CLOSE_WINDOW:
            ActiveMenuBar = wnd->holdmenu;
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

/* ------- Build a system menu -------- */
void BuildSystemMenu(WINDOW wnd)
{
	int lf, tp, ht, wd;
    WINDOW SystemMenuWnd;

    SystemMenu.PullDown[0].Selections[6].Accelerator = 
        (GetClass(wnd) == APPLICATION) ? ALT_F4 : CTRL_F4;

    lf = GetLeft(wnd)+1;
    tp = GetTop(wnd)+1;
    ht = MenuHeight(SystemMenu.PullDown[0].Selections);
    wd = MenuWidth(SystemMenu.PullDown[0].Selections);

    if (lf+wd > SCREENWIDTH-1)
        lf = (SCREENWIDTH-1) - wd;
    if (tp+ht > SCREENHEIGHT-2)
        tp = (SCREENHEIGHT-2) - ht;

    SystemMenuWnd = CreateWindow(POPDOWNMENU, NULL,
                lf,tp,ht,wd,NULL,wnd,SystemMenuProc, 0);

    if (wnd->condition == ISRESTORED)
        DeactivateCommand(&SystemMenu, ID_SYSRESTORE);
    else
        ActivateCommand(&SystemMenu, ID_SYSRESTORE);

    if (TestAttribute(wnd, MOVEABLE)
            && wnd->condition != ISMAXIMIZED
                )
        ActivateCommand(&SystemMenu, ID_SYSMOVE);
    else
        DeactivateCommand(&SystemMenu, ID_SYSMOVE);

    if (wnd->condition != ISRESTORED ||
            TestAttribute(wnd, SIZEABLE) == false)
        DeactivateCommand(&SystemMenu, ID_SYSSIZE);
    else
        ActivateCommand(&SystemMenu, ID_SYSSIZE);

    if (wnd->condition == ISMINIMIZED ||
            TestAttribute(wnd, MINMAXBOX | NOMINIMIZE) != MINMAXBOX)
        DeactivateCommand(&SystemMenu, ID_SYSMINIMIZE);
    else
        ActivateCommand(&SystemMenu, ID_SYSMINIMIZE);

    if (wnd->condition != ISRESTORED ||
            TestAttribute(wnd, MINMAXBOX | NOMAXIMIZE) != MINMAXBOX)
        DeactivateCommand(&SystemMenu, ID_SYSMAXIMIZE);
    else
        ActivateCommand(&SystemMenu, ID_SYSMAXIMIZE);

    SendMessage(SystemMenuWnd, BUILD_SELECTIONS,
                (PARAM) &SystemMenu.PullDown[0], 0);
    SendMessage(SystemMenuWnd, SETFOCUS, true, 0);
    SendMessage(SystemMenuWnd, SHOW_WINDOW, 0, 0);
}
