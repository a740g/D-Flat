/* -------------- button.c -------------- */

#include "dflat.h"

static void PaintMsg(WINDOW wnd, CTLWINDOW *ct, RECT *rc)
{
    if (df_window_is_visible(wnd))    {
        if (df_window_test_attrib(wnd, SHADOW) && df_config()->mono == 0)    {
            /* -------- draw the button's shadow ------- */
            int x;
            df_video_state()->background = df_window_std_bg(df_window_parent(wnd));
            df_video_state()->foreground = BLACK;
            for (x = 1; x <= df_window_width(wnd); x++)
                df_video_putch(wnd, 223, x, 1);
            df_video_putch(wnd, 220, df_window_width(wnd), 0);
        }
        if (ct->itext != NULL)    {
            char *txt;
            txt = df_calloc(1, strlen(ct->itext)+10);
            if (ct->setting == OFF)    {
                txt[0] = CHANGECOLOR;
                txt[1] = wnd->WindowColors
                            [HILITE_COLOR] [FG] | 0x80;
                txt[2] = wnd->WindowColors
                            [STD_COLOR] [BG] | 0x80;
            }
            df_menu_copy_command(txt+strlen(txt),ct->itext,!ct->setting,
                df_window_std_bg(wnd));
            df_msg_send(wnd, CLEARTEXT, 0, 0);
            df_msg_send(wnd, ADDTEXT, (PARAM) txt, 0);
            free(txt);
        }
        /* --------- write the button's text ------- */
        df_textbox_write_line(wnd, rc, 0, wnd == df_window_state()->focus);
    }
}

/* -------- draw the pushed-in button -------- */
static void PressedMsg(WINDOW wnd)
{
    RECT saved = df_window_rect(wnd);
    int x;

    /* erase the raised footprint - the vacated left column and the
       bottom shadow row - with the parent's df_video_state()->background color */
    df_video_state()->background = df_window_std_bg(df_window_parent(wnd));
    df_video_state()->foreground = df_video_state()->background;
    df_video_putch(wnd, ' ', 0, 0);
    for (x = 1; x <= df_window_width(wnd); x++)
        df_video_putch(wnd, ' ', x, 1);

    /* shift the origin right one cell and repaint the face
       (df_video_state()->background + label) over the old right-shadow column;
       the drop shadow is not drawn while pressed */
    wnd->rc.lf++;
    wnd->rc.rt++;
    df_textbox_write_line(wnd, NULL, 0, wnd == df_window_state()->focus);
    wnd->rc = saved;
}

/* the button currently showing its pressed face */
static WINDOW BtnDown;
/* whether the pointer was inside it at the last move event */
static bool BtnInside;

/* -------- fire the button's command -------- */
static void ActivateMsg(WINDOW wnd, CTLWINDOW *ct)
{
    if (ct->setting == ON)
        df_msg_post(df_window_parent(wnd), COMMAND, ct->command, 0);
}

int df_button_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    CTLWINDOW *ct = df_dial_control(wnd);
    if (ct != NULL)    {
        switch (msg)    {
            case SETFOCUS:
                /* disabled buttons cannot take focus */
                if ((int)p1 && ct->setting == OFF)
                    return true;
                df_window_base_wndproc(BUTTON, wnd, msg, p1, p2);
                p1 = 0;
                /* fall through */
            case PAINT:
                PaintMsg(wnd, ct, (RECT*)p1);
                return true;
            case KEYBOARD:
                if (p1 != '\r')
                    break;
                ActivateMsg(wnd, ct);
                return true;
            case LEFT_BUTTON:
                /* disabled buttons consume the press but show no
                   feedback; activation waits for CLICK regardless */
                if (ct->setting == OFF)
                    return true;
                BtnDown = wnd;
                BtnInside = true;
                PressedMsg(wnd);
                return true;
            case MOUSE_MOVED:
                /* while our press is pending the pointer may leave the
                   button: show the up face outside and re-press inside */
                if (wnd == BtnDown)    {
                    bool in = df_rect_inside((int)p1, (int)p2,
                                         df_window_rect(wnd));
                    if (in != BtnInside)    {
                        BtnInside = in;
                        if (in)
                            PressedMsg(wnd);
                        else
                            df_msg_send(wnd, PAINT, 0, 0);
                    }
                    return true;
                }
                break;
            case BUTTON_RELEASED:
                /* restore the border whether or not the release
                   landed inside (CLICK decides activation) */
                if (wnd == BtnDown)
                    BtnDown = NULL;
                df_msg_send(wnd, PAINT, 0, 0);
                return true;
            case CLICK:
                BtnDown = NULL;
                ActivateMsg(wnd, ct);
                return true;
            case CLOSE_WINDOW:
                if (wnd == BtnDown)
                    BtnDown = NULL;
                break;
            case HORIZSCROLL:
                return true;
            default:
                break;
        }
    }
    return df_window_base_wndproc(BUTTON, wnd, msg, p1, p2);
}
