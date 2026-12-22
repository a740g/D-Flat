/* ------------- slidebox.c ------------ */

#include "dflat.h"

static int (*GenericProc)
    (WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2);
static bool KeepRunning;
static int SliderLen;
static int Percent;

static void InsertPercent(char *s)
{
    int offset;
    char pcc[5];

    sprintf(s, "%c%c%c",
            CHANGECOLOR,
            df_color_table()[DIALOG][SELECT_COLOR][FG]+0x80,
            df_color_table()[DIALOG][SELECT_COLOR][BG]+0x80);
    s += 3;
    memset(s, ' ', SliderLen);
    *(s+SliderLen) = '\0';
    sprintf(pcc, "%d%%", Percent);
    strncpy(s+SliderLen/2-1, pcc, strlen(pcc));
    offset = (SliderLen * Percent) / 100;
    memmove(s+offset+4, s+offset, strlen(s+offset)+1);
    sprintf(pcc, "%c%c%c%c",
            RESETCOLOR,
            CHANGECOLOR,
            df_color_table()[DIALOG][SELECT_COLOR][BG]+0x80,
            df_color_table()[DIALOG][SELECT_COLOR][FG]+0x80);
    strncpy(s+offset, pcc, 4);
    *(s + strlen(s) - 1) = RESETCOLOR;
}

static int SliderTextProc(
            WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    switch (msg)    {
        case PAINT:
            Percent = (int)p2;
            InsertPercent(df_window_text(wnd) ?
                (char*)df_window_text(wnd) : df_slider_dialog()->ctl[1].itext);
            GenericProc(wnd, PAINT, 0, 0);
            if (Percent >= 100)
                df_msg_send(df_window_parent(wnd),COMMAND,ID_CANCEL,0);
            if (!df_msg_dispatch())
                df_msg_post(df_window_parent(wnd), ENDDIALOG, 0, 0);
            return KeepRunning;
        default:
            break;
    }
    return GenericProc(wnd, msg, p1, p2);
}

static int SliderBoxProc(
            WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    WINDOW twnd;
    switch (msg)    {
        case CREATE_WINDOW:
            df_window_add_attrib(wnd, SAVESELF);
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            twnd = df_slider_dialog()->ctl[1].wnd;
            GenericProc = twnd->wndproc;
            twnd->wndproc = SliderTextProc;
            KeepRunning = true;
            df_msg_send(wnd, CAPTURE_MOUSE, 0, 0);
            df_msg_send(wnd, CAPTURE_KEYBOARD, 0, 0);
            return rtn;
        case COMMAND:
            if ((int)p2 == 0 && (int)p1 == ID_CANCEL)    {
                if (Percent >= 100 ||
                        df_msgbox_yes_no("Terminate process?"))
                    KeepRunning = false;
                else
                    return true;
            }
            break;
        case CLOSE_WINDOW:
            df_msg_send(wnd, RELEASE_MOUSE, 0, 0);
            df_msg_send(wnd, RELEASE_KEYBOARD, 0, 0);
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

WINDOW df_slidebox_open(int len, char *ttl, char *msg)
{
    SliderLen = len;
    df_slider_dialog()->dwnd.title = ttl;
    df_slider_dialog()->dwnd.w =
        df_max((int)strlen(ttl),df_max(len, (int)strlen(msg)))+4;
    df_slider_dialog()->ctl[0].itext = msg;
    df_slider_dialog()->ctl[0].dwnd.w = strlen(msg);
    df_slider_dialog()->ctl[0].dwnd.x =
        (df_slider_dialog()->dwnd.w - strlen(msg)-1) / 2;
    df_slider_dialog()->ctl[1].itext =
        df_realloc(df_slider_dialog()->ctl[1].itext, len+10);
    Percent = 0;
    InsertPercent(df_slider_dialog()->ctl[1].itext);
    df_slider_dialog()->ctl[1].dwnd.w = len;
    df_slider_dialog()->ctl[1].dwnd.x = (df_slider_dialog()->dwnd.w-len-1)/2;
    df_slider_dialog()->ctl[2].dwnd.x = (df_slider_dialog()->dwnd.w-10)/2;
    df_dial_dialog(NULL, df_slider_dialog(), false, SliderBoxProc);
    return df_slider_dialog()->ctl[1].wnd;
}
