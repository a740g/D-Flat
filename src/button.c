/* -------------- button.c -------------- */

#include "dflat.h"

void PaintMsg(WINDOW wnd, CTLWINDOW *ct, RECT *rc)
{
    if (isVisible(wnd))    {
        if (TestAttribute(wnd, SHADOW) && cfg.mono == 0)    {
            /* -------- draw the button's shadow ------- */
            int x;
            background = WndBackground(GetParent(wnd));
            foreground = BLACK;
            for (x = 1; x <= WindowWidth(wnd); x++)
                wputch(wnd, 223, x, 1);
            wputch(wnd, 220, WindowWidth(wnd), 0);
        }
        if (ct->itext != NULL)    {
            char *txt;
            txt = DFcalloc(1, strlen(ct->itext)+10);
            if (ct->setting == OFF)    {
                txt[0] = CHANGECOLOR;
                txt[1] = wnd->WindowColors
                            [HILITE_COLOR] [FG] | 0x80;
                txt[2] = wnd->WindowColors
                            [STD_COLOR] [BG] | 0x80;
            }
            CopyCommand(txt+strlen(txt),ct->itext,!ct->setting,
                WndBackground(wnd));
            SendMessage(wnd, CLEARTEXT, 0, 0);
            SendMessage(wnd, ADDTEXT, (PARAM) txt, 0);
            free(txt);
        }
        /* --------- write the button's text ------- */
        WriteTextLine(wnd, rc, 0, wnd == inFocus);
    }
}

/* -------- draw the pushed-in button -------- */
static void PressedMsg(WINDOW wnd)
{
    RECT saved = WindowRect(wnd);
    int x;

    /* erase the raised footprint - the vacated left column and the
       bottom shadow row - with the parent's background color */
    background = WndBackground(GetParent(wnd));
    foreground = background;
    wputch(wnd, ' ', 0, 0);
    for (x = 1; x <= WindowWidth(wnd); x++)
        wputch(wnd, ' ', x, 1);

    /* shift the origin right one cell and repaint the face
       (background + label) over the old right-shadow column;
       the drop shadow is not drawn while pressed */
    RectLeft(wnd->rc)++;
    RectRight(wnd->rc)++;
    WriteTextLine(wnd, NULL, 0, wnd == inFocus);
    wnd->rc = saved;
}

/* the button currently showing its pressed face */
static WINDOW BtnDown;
/* whether the pointer was inside it at the last move event */
static BOOL BtnInside;

/* -------- fire the button's command -------- */
static void ActivateMsg(WINDOW wnd, CTLWINDOW *ct)
{
    if (ct->setting == ON)
        PostMessage(GetParent(wnd), COMMAND, ct->command, 0);
}

int ButtonProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    CTLWINDOW *ct = GetControl(wnd);
    if (ct != NULL)    {
        switch (msg)    {
            case SETFOCUS:
                /* disabled buttons cannot take focus */
                if ((int)p1 && ct->setting == OFF)
                    return TRUE;
                BaseWndProc(BUTTON, wnd, msg, p1, p2);
                p1 = 0;
                /* fall through */
            case PAINT:
                PaintMsg(wnd, ct, (RECT*)p1);
                return TRUE;
            case KEYBOARD:
                if (p1 != '\r')
                    break;
                ActivateMsg(wnd, ct);
                return TRUE;
            case LEFT_BUTTON:
                /* disabled buttons consume the press but show no
                   feedback; activation waits for CLICK regardless */
                if (ct->setting == OFF)
                    return TRUE;
                BtnDown = wnd;
                BtnInside = TRUE;
                PressedMsg(wnd);
                return TRUE;
            case MOUSE_MOVED:
                /* while our press is pending the pointer may leave the
                   button: show the up face outside and re-press inside */
                if (wnd == BtnDown)    {
                    BOOL in = InsideRect((int)p1, (int)p2,
                                         WindowRect(wnd));
                    if (in != BtnInside)    {
                        BtnInside = in;
                        if (in)
                            PressedMsg(wnd);
                        else
                            SendMessage(wnd, PAINT, 0, 0);
                    }
                    return TRUE;
                }
                break;
            case BUTTON_RELEASED:
                /* restore the border whether or not the release
                   landed inside (CLICK decides activation) */
                if (wnd == BtnDown)
                    BtnDown = NULL;
                SendMessage(wnd, PAINT, 0, 0);
                return TRUE;
            case CLICK:
                BtnDown = NULL;
                ActivateMsg(wnd, ct);
                return TRUE;
            case CLOSE_WINDOW:
                if (wnd == BtnDown)
                    BtnDown = NULL;
                break;
            case HORIZSCROLL:
                return TRUE;
            default:
                break;
        }
    }
    return BaseWndProc(BUTTON, wnd, msg, p1, p2);
}
