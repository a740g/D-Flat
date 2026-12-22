/* ----------- watch.c ----------- */

#include "dflat.h"

static int df_watch_icon_proc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
	static int tick = 0;
	static char *hands[] = {
		" \xc0 ", " \xda ", " \xbf ", " \xd9 "
	};
    switch (msg)    {
        case CREATE_WINDOW:
			tick = 0;
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            df_msg_send(wnd, CAPTURE_MOUSE, 0, 0);
            df_msg_send(wnd, HIDE_MOUSE, 0, 0);
            df_msg_send(wnd, CAPTURE_KEYBOARD, 0, 0);
            df_msg_send(wnd, CAPTURE_CLOCK, 0, 0);
            return rtn;
		case CLOCKTICK:
			++tick;
			tick &= 3;
			df_msg_send(wnd->PrevClock, msg, p1, p2);
			/* fall through */
        case PAINT:
            df_config_set_standard(wnd);
            df_window_write_line(wnd, hands[tick], 1, 1, false);
            return true;
        case BORDER:
            rtn = df_window_default_wndproc(wnd, msg, p1, p2);
            df_window_write_line(wnd, "\xcd", 2, 0, false);
            return rtn;
        case MOUSE_MOVED:
            df_msg_send(wnd, HIDE_WINDOW, 0, 0);
            df_msg_send(wnd, MOVE, p1, p2);
            df_msg_send(wnd, SHOW_WINDOW, 0, 0);
            return true;
        case CLOSE_WINDOW:
            df_msg_send(wnd, RELEASE_CLOCK, 0, 0);
            df_msg_send(wnd, RELEASE_MOUSE, 0, 0);
            df_msg_send(wnd, RELEASE_KEYBOARD, 0, 0);
            df_msg_send(wnd, SHOW_MOUSE, 0, 0);
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

WINDOW df_watch_icon(void)
{
    int mx, my;
    WINDOW wnd;
    df_msg_send(NULL, CURRENT_MOUSE_CURSOR,
                        (PARAM) &mx, (PARAM) &my);
    wnd = df_window_create(
                    BOX,
                    NULL,
                    mx, my, 3, 5,
                    NULL,NULL,
                    df_watch_icon_proc,
                    VISIBLE | HASBORDER | SHADOW | SAVESELF);
    return wnd;
}
