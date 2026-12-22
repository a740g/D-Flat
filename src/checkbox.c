/* -------------- checkbox.c ------------ */

#include "dflat.h"

int df_checkbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    CTLWINDOW *ct = df_dial_control(wnd);
    if (ct != NULL)    {
        switch (msg)    {
            case SETFOCUS:
                if (!(int)p1)
                    df_msg_send(NULL, HIDE_CURSOR, 0, 0);
                /* fall through */
            case MOVE:
                rtn = df_window_base_wndproc(CHECKBOX, wnd, msg, p1, p2);
                df_dial_set_focus_cursor(wnd);
                return rtn;
            case PAINT:    {
                char cb[] = "[ ]";
                if (ct->setting)
                    cb[1] = 'X';
                df_msg_send(wnd, CLEARTEXT, 0, 0);
                df_msg_send(wnd, ADDTEXT, (PARAM) cb, 0);
                df_dial_set_focus_cursor(wnd);
                break;
            }
            case KEYBOARD:
                if ((int)p1 != ' ')
                    break;
                /* fall through */
            case CLICK:
                ct->setting ^= ON;
                df_msg_send(wnd, PAINT, 0, 0);
                return true;
            case LEFT_BUTTON:
                /* consume the press so the release pairs as a
                   potential CLICK; toggling happens on CLICK */
                return true;
            default:
                break;
        }
    }
    return df_window_base_wndproc(CHECKBOX, wnd, msg, p1, p2);
}

bool df_checkbox_setting(DBOX *db, int cmd)
{
    CTLWINDOW *ct = df_dial_find_command(db, cmd, CHECKBOX);
    return ct ? (ct->wnd ? (ct->setting==ON) : (ct->isetting==ON)) : false;
}
