/* ------------------ msgbox.c ------------------ */

#include "dflat.h"

static WINDOW CancelWnd;


static int df_msgbox_message_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            df_window_set_class(wnd, MESSAGEBOX);
			df_window_init_colors(wnd);
            df_window_clear_attrib(wnd, CONTROLBOX);
            break;
        case KEYBOARD:
            break;
        default:
            break;
    }
    return df_window_base_wndproc(MESSAGEBOX, wnd, msg, p1, p2);
}

int df_msgbox_yesno_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            df_window_set_class(wnd, MESSAGEBOX);
			df_window_init_colors(wnd);
            df_window_clear_attrib(wnd, CONTROLBOX);
            break;
        case KEYBOARD:    {
            int c = tolower((int)p1);

            /* arrow keys act as TAB / SHIFT_HT between buttons */
            if (p1 == BS)   p1 = SHIFT_HT;
            if (p1 == FWD)  p1 = '\t';

            if (c == 'y')
                df_msg_send(wnd, COMMAND, ID_OK, 0);
            else if (c == 'n')
                df_msg_send(wnd, COMMAND, ID_CANCEL, 0);
            break;
        }
        default:
            break;
    }
    return df_window_base_wndproc(MESSAGEBOX, wnd, msg, p1, p2);
}

int df_msgbox_error_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            df_window_set_class(wnd, ERRORBOX);
			df_window_init_colors(wnd);
            break;
        case KEYBOARD:
            break;
        default:
            break;
    }
    return df_window_base_wndproc(ERRORBOX, wnd, msg, p1, p2);
}

static int df_msgbox_cancel_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            CancelWnd = wnd;
            df_msg_send(wnd, CAPTURE_MOUSE, 0, 0);
            df_msg_send(wnd, CAPTURE_KEYBOARD, 0, 0);
            break;
        case COMMAND:
            if ((int) p1 == ID_CANCEL && (int) p2 == 0)
                df_msg_send(df_window_parent(wnd), msg, p1, p2);
            return true;
        case CLOSE_WINDOW:
            CancelWnd = NULL;
            df_msg_send(wnd, RELEASE_MOUSE, 0, 0);
            df_msg_send(wnd, RELEASE_KEYBOARD, 0, 0);
            p1 = true;
            break;
        default:
            break;
    }
    return df_window_base_wndproc(MESSAGEBOX, wnd, msg, p1, p2);
}



static char *InputText;
static int TextLength;

static int df_msgbox_input_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    switch (msg)    {
        case CREATE_WINDOW:
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            df_msg_send(df_dial_control_window(df_input_dialog(),ID_INPUTTEXT),
                        SETTEXTLENGTH, TextLength, 0);
            df_msg_send(df_dial_control_window(df_input_dialog(),ID_INPUTTEXT),
                        ADDTEXT, (PARAM) InputText, 0);
            return rtn;
        case COMMAND:
            if ((int) p1 == ID_OK && (int) p2 == 0)
                df_dial_get_text(wnd, ID_INPUTTEXT,
                            InputText, TextLength);
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

bool df_msgbox_input(WINDOW wnd,char *ttl,char *msg,char *text,int len,int wd)
{
	int ln = wd ? wd : len;
	ln = df_min(df_screen_get_width()-8, ln);
    InputText = text;
    TextLength = len;
    df_input_dialog()->dwnd.title = ttl;
    df_input_dialog()->dwnd.w = 4 + df_max(20, df_max(ln, df_max((int)strlen(ttl), (int)strlen(msg))));
    df_input_dialog()->ctl[1].dwnd.x = (df_input_dialog()->dwnd.w-2-ln)/2;
    df_input_dialog()->ctl[0].dwnd.w = strlen(msg);
    df_input_dialog()->ctl[0].itext = msg;
    df_input_dialog()->ctl[1].itext = NULL;
    df_input_dialog()->ctl[1].dwnd.w = ln;
    df_input_dialog()->ctl[2].dwnd.x = (df_input_dialog()->dwnd.w - 20) / 2;
    df_input_dialog()->ctl[3].dwnd.x = df_input_dialog()->ctl[2].dwnd.x + 10;
    df_input_dialog()->ctl[2].isetting = ON;
    df_input_dialog()->ctl[3].isetting = ON;
    return df_dial_dialog(wnd, df_input_dialog(), true, df_msgbox_input_proc);
}

bool df_msgbox_generic(WINDOW wnd,char *ttl,char *msg,int buttonct,
      int (*wndproc)(struct window *,enum messages,PARAM,PARAM),
      char *b1, char *b2, int c1, int c2, int isModal)
{
    bool rtn;
    df_msg_dialog()->dwnd.title = ttl;
    df_msg_dialog()->ctl[0].dwnd.h = df_msgbox_height(msg);
    df_msg_dialog()->ctl[0].dwnd.w = df_max(df_max(df_msgbox_width(msg),
            buttonct*8 + buttonct + 2), ttl ? (int)strlen(ttl)+2 : 2);
    df_msg_dialog()->dwnd.h = df_msg_dialog()->ctl[0].dwnd.h+6;
    df_msg_dialog()->dwnd.w = df_msg_dialog()->ctl[0].dwnd.w+4;
    if (buttonct == 1)
        df_msg_dialog()->ctl[1].dwnd.x = (df_msg_dialog()->dwnd.w - 10) / 2;
    else    {
        df_msg_dialog()->ctl[1].dwnd.x = (df_msg_dialog()->dwnd.w - 20) / 2;
        df_msg_dialog()->ctl[2].dwnd.x = df_msg_dialog()->ctl[1].dwnd.x + 10;
        df_msg_dialog()->ctl[2].Class = BUTTON;
    }
    df_msg_dialog()->ctl[1].dwnd.y = df_msg_dialog()->dwnd.h - 4;
    df_msg_dialog()->ctl[2].dwnd.y = df_msg_dialog()->dwnd.h - 4;
    df_msg_dialog()->ctl[0].itext = msg;
    df_msg_dialog()->ctl[1].itext = b1;
    df_msg_dialog()->ctl[2].itext = b2;
    df_msg_dialog()->ctl[1].command = c1;
    df_msg_dialog()->ctl[2].command = c2;
    df_msg_dialog()->ctl[1].isetting = ON;
    df_msg_dialog()->ctl[2].isetting = ON;
    rtn = df_dial_dialog(wnd, df_msg_dialog(), isModal, wndproc);
    df_msg_dialog()->ctl[2].Class = 0;
    return rtn;
}

WINDOW df_msgbox_momentary(char *msg)
{
    WINDOW wnd = df_window_create(
                    TEXTBOX,
                    NULL,
                    -1,-1,df_msgbox_height(msg)+2,df_msgbox_width(msg)+2,
                    NULL,NULL,NULL,
                    HASBORDER | SHADOW | SAVESELF);
    df_msg_send(wnd, SETTEXT, (PARAM) msg, 0);
    if (df_config()->mono == 0)    {
        df_window_set_std_colors(wnd, WHITE, GREEN);
        df_window_set_frame_colors(wnd, WHITE, GREEN);
    }
    df_msg_send(wnd, SHOW_WINDOW, 0, 0);
    return wnd;
}

int df_msgbox_height(char *msg)
{
    int h = 1;
    while ((msg = strchr(msg, '\n')) != NULL)    {
        h++;
        msg++;
    }
    return df_min(h, df_screen_get_height()-10);
}

int df_msgbox_width(char *msg)
{
    int w = 0;
    char *cp = msg;
    while ((cp = strchr(msg, '\n')) != NULL)    {
        w = df_max(w, (int) (cp-msg));
        msg = cp+1;
    }
    return df_min(df_max((int)strlen(msg),w), df_screen_get_width()-10);
}

bool df_msgbox_test_error(char *msg)
{
    return df_msgbox_generic(NULL, "Error", msg, 2, df_msgbox_error_proc,
        Ok, Cancel, ID_OK, ID_CANCEL, true);
}

bool df_msgbox_error(char *msg)
{
    return df_msgbox_generic(NULL, "Error", msg, 1, df_msgbox_error_proc,
        Ok, NULL, ID_OK, 0, true);
}

bool df_msgbox_show(char *ttl, char *msg)
{
    return df_msgbox_generic(NULL, ttl, msg, 1, df_msgbox_message_proc,
        Ok, NULL, ID_OK, 0, true);
}

bool df_msgbox_yes_no(char *msg)
{
    return df_msgbox_generic(NULL, NULL, msg, 2, df_msgbox_yesno_proc,
        Yes, No, ID_OK, ID_CANCEL, true);
}

bool df_msgbox_cancel(WINDOW wnd, char *msg)
{
    return df_msgbox_generic(wnd, "Wait...", msg, 1, df_msgbox_cancel_proc,
        Cancel, NULL, ID_CANCEL, 0, false);
}
