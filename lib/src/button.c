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

/* -------- draw the pushed-in border -------- */
static void PressedMsg(WINDOW wnd)
{
    if (cfg.mono == 0)    {
        int x;
        background = WndBackground(GetParent(wnd));
        foreground = WndBackground(wnd);
        wputch(wnd, ' ', 0, 0);
        for (x = 0; x < WindowWidth(wnd); x++)    {
            wputch(wnd, 220, x+1, 0);
            wputch(wnd, 223, x+1, 1);
        }
        /* redraw the label over the shading; the padding WriteTextLine
           would add is skipped so the block characters survive */
        if (wnd->text != NULL && wnd->TextPointers != NULL &&
                GetTextLines(wnd) > 0)    {
            char *cp = TextLine(wnd, 0);
            int len = 0, dif = 0;
            char *lp;
            while (cp[len] && cp[len] != '\n')
                len++;
            lp = DFmalloc(len+1);
            memmove(lp, cp, len);
            lp[len] = '\0';
            if (wnd == inFocus)    {
                SetReverseColor(wnd);
                if (*(unsigned char *)lp == CHANGECOLOR)
                    dif = 3;
            }
            else
                SetStandardColor(wnd);
            writeline(wnd, lp+dif, BorderAdj(wnd),
                        TopBorderAdj(wnd)-wnd->wtop, FALSE);
            free(lp);
        }
    }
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
                /* press feedback only; activation waits for CLICK */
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
