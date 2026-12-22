/* ------------ spinbutt.c ------------- */

#include "dflat.h"

int df_spinbutton_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    CTLWINDOW *ct = df_dial_control(wnd);
    if (ct != NULL)    {
        switch (msg)    {
            case CREATE_WINDOW:
                wnd->wd -= 2;
                wnd->rc.rt -= 2;
                break;
            case SETFOCUS:
                rtn = df_window_base_wndproc(SPINBUTTON, wnd, msg, p1, p2);
                if (!(int)p1)
                    df_msg_send(NULL, HIDE_CURSOR, 0, 0);
                df_dial_set_focus_cursor(wnd);
                return rtn;
            case PAINT:
                df_video_state()->foreground = df_window_std_bg(wnd);
                df_video_state()->background = df_window_std_fg(wnd);
                df_video_putch(wnd,UPSCROLLBOX,df_window_width(wnd), 0);
                df_video_putch(wnd,DOWNSCROLLBOX,df_window_width(wnd)+1,0);
                df_dial_set_focus_cursor(wnd);
                break;
            case CLICK:
                if (p1 == df_window_right(wnd) + 1)
                    df_msg_send(wnd, KEYBOARD, UP, 0);
                else if (p1 == df_window_right(wnd) + 2)
                    df_msg_send(wnd, KEYBOARD, DN, 0);
                if (wnd != df_window_state()->focus)
                    df_msg_send(wnd, SETFOCUS, true, 0);
                return true;
            case LEFT_BUTTON:
                /* consume the press; stepping happens on CLICK */
                return true;
            case LB_SETSELECTION:
                rtn = df_window_base_wndproc(SPINBUTTON, wnd, msg, p1, p2);
                wnd->wtop = (int) p1;
                df_msg_send(wnd, PAINT, 0, 0);
                return rtn;
            default:
                break;
        }
    }
    return df_window_base_wndproc(SPINBUTTON, wnd, msg, p1, p2);
}
