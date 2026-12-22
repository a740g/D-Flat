/* ----------- box.c ------------ */

#include "dflat.h"

int df_box_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    CTLWINDOW *ct = df_dial_control(wnd);
    if (ct != NULL)    {
        switch (msg)    {
			case SETFOCUS:
            case PAINT:
                return false;
            case LEFT_BUTTON:
            case BUTTON_RELEASED:
            case CLICK:
                return df_msg_send(df_window_parent(wnd), msg, p1, p2);
            case BORDER:
                rtn = df_window_base_wndproc(BOX, wnd, msg, p1, p2);
                if (ct != NULL && ct->itext != NULL)
                    df_window_write_line(wnd, ct->itext, 1, 0, false);
                return rtn;
            default:
                break;
        }
    }
    return df_window_base_wndproc(BOX, wnd, msg, p1, p2);
}
