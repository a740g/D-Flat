/* -------------- combobox.c -------------- */

#include "dflat.h"

static int df_combobox_list_proc(WINDOW, MESSAGE, PARAM, PARAM);

int df_combobox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            wnd->extension = df_window_create(
                        LISTBOX,
                        NULL,
                        wnd->rc.lf,wnd->rc.tp+1,
                        wnd->ht-1 > 3 ? wnd->ht-1 : 3, wnd->wd+1,
                        NULL,
                        wnd,
                        df_combobox_list_proc,
                        HASBORDER | NOCLIP | SAVESELF);
            ((WINDOW)(wnd->extension))->ct->command =
                                        wnd->ct->command;
            wnd->ht = 1;
            wnd->rc.bt = wnd->rc.tp;
			break;
        case PAINT:
            df_video_state()->foreground = df_window_std_bg(wnd);
            df_video_state()->background = df_window_std_fg(wnd);
            df_video_putch(wnd, DOWNSCROLLBOX, df_window_width(wnd), 0);
            break;
        case KEYBOARD:
            if ((int)p1 == DN)    {
                df_msg_send(wnd->extension, SETFOCUS, true, 0);
                return true;
            }
            break;
        case CLICK:
            if ((int)p1 == df_window_right(wnd) + 1)
                df_msg_send(wnd->extension, SETFOCUS, true, 0);
            break;
        case CLOSE_WINDOW:
            df_msg_send(wnd->extension, CLOSE_WINDOW, 0, 0);
            break;
        default:
            break;
    }
    return df_window_base_wndproc(COMBOBOX, wnd, msg, p1, p2);
}

static int df_combobox_list_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
	static char *text;
	static size_t text_cap;
    int rtn;
    WINDOW currFocus;

    /* size the drop-down to its contents each time it opens: the
       combobox itself is only one row high, so the listbox height
       is not known at CREATE_WINDOW time. The listbox is NOCLIP, so
       it may draw over sibling controls and extend past the dialog
       (bounded by the screen), like a Windows combo drop-down. */
    if (msg == SETFOCUS && (int)p1 != false)    {
        int rows = wnd->wlines > 0 ? wnd->wlines : 1;
        int avail = df_screen_get_height() - df_window_top(wnd) - 2; /* HASBORDER rows */
        if (rows > avail)
            rows = avail;
        if (rows < 1)
            rows = 1;
        wnd->ht = rows + 2;
        wnd->rc.bt = wnd->rc.tp + wnd->ht - 1;
    }
    /* wnd->ct is allocated by CREATE_WINDOW below and freed by
       CLOSE_WINDOW; other messages must not dereference it. */
    if (wnd->ct == NULL &&
        msg != CREATE_WINDOW && msg != CLOSE_WINDOW)
        return df_window_default_wndproc(wnd, msg, p1, p2);
    switch (msg)    {
        case CREATE_WINDOW:
            wnd->ct = df_malloc(sizeof(CTLWINDOW));
            wnd->ct->setting = OFF;
			wnd->WindowColors[FRAME_COLOR][FG] = 
				wnd->WindowColors[STD_COLOR][FG];
			wnd->WindowColors[FRAME_COLOR][BG] = 
				wnd->WindowColors[STD_COLOR][BG];
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            return rtn;
        case SETFOCUS:
            if ((int)p1 == false)    {
				if (!wnd->isHelping)	{
                	df_msg_send(wnd, HIDE_WINDOW, 0, 0);
                	wnd->ct->setting = OFF;
				}
            }
            else
                wnd->ct->setting = ON;
            break;
        case SHOW_WINDOW:
            if (wnd->ct->setting == OFF)
                return true;
            break;
        case BORDER:
            currFocus = df_window_state()->focus;
            df_window_state()->focus = NULL;
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            df_window_state()->focus = currFocus;
            return rtn;
        case LB_SELECTION: {
            WINDOW pwnd = df_window_parent(df_window_parent(wnd));
            WINDOW cwnd = df_dial_control_window(pwnd->extension,
                                        wnd->ct->command);
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            /* size the buffer for the actual item text */
            {
                char *item = (char *)df_window_text_line(wnd, wnd->selection);
                size_t need = item ?
                    strcspn(item, "\n") + 2 : 2;
                text = df_grow_buf((void **)&text, &text_cap, need);
            }
            df_msg_send(wnd, LB_GETTEXT,
                            (PARAM) text, wnd->selection);
            df_dial_put_text(pwnd, wnd->ct->command, text);
            df_msg_send(cwnd, PAINT, 0, 0);
            cwnd->TextChanged = true;
            return rtn;
        }
        case KEYBOARD: {
            WINDOW pwnd = df_window_parent(df_window_parent(wnd));
            WINDOW cwnd = df_dial_control_window(pwnd->extension,
                                        wnd->ct->command);
            switch ((int) p1)    {
                case ESC:
                case FWD:
                case BS:
                    df_msg_send(cwnd, SETFOCUS, true, 0);
                    return true;
                default:
                    break;
            }
            break;
        }
        case LB_CHOOSE: {
            WINDOW pwnd = df_window_parent(df_window_parent(wnd));
            WINDOW cwnd = df_dial_control_window(pwnd->extension,
                                        wnd->ct->command);
            df_msg_send(cwnd, SETFOCUS, true, 0);
            /* notify the owning dialog that a combo item was chosen */
            df_msg_send(pwnd, COMMAND, wnd->ct->command, LB_CHOOSE);
            return true;
        }
        case CLOSE_WINDOW:
            if (wnd->ct != NULL)
                free(wnd->ct);
            wnd->ct = NULL;
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

void df_combobox_put_list_text(WINDOW wnd, int cmd, char *text)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, COMBOBOX);
    if (ct != NULL)        {
        WINDOW lwnd = ((WINDOW)(ct->wnd))->extension;
        df_msg_send(lwnd, ADDTEXT, (PARAM) text, 0);
    }
}
