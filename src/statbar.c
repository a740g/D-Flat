/* ---------------- statbar.c -------------- */

#include "dflat.h"

int df_statusbar_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    char *statusbar;
    switch (msg) {
    case CREATE_WINDOW:
        df_msg_send(wnd, CAPTURE_CLOCK, 0, 0);
        break;
    case KEYBOARD:
        if ((int)p1 == CTRL_F4)
            return true;
        break;
    case PAINT:
        if (!df_window_is_visible(wnd))
            break;
        statusbar = df_calloc(1, df_window_width(wnd) + 1);
        memset(statusbar, ' ', df_window_width(wnd));
        *(statusbar + df_window_width(wnd)) = '\0';
        memcpy(statusbar + 1, "F1=Help", 7);
        if (wnd->text) {
            int len = df_min((int)strlen(wnd->text), df_window_width(wnd) - 17);
            if (len > 0) {
                int off = (df_window_width(wnd) - len) / 2;
                strncpy(statusbar + off, wnd->text, len);
            }
        }
        if (wnd->TimePosted)
            *(statusbar + df_window_width(wnd) - 8) = '\0';
        else
            /* 8, not 9: df_msg_state()->time_string has no NUL before the
               first CLOCKTICK, and 9 bytes would overwrite
               the terminator at statusbar[width]. */
            strncpy(statusbar + df_window_width(wnd) - 8, df_msg_state()->time_string, 8);
        df_config_set_standard(wnd);
        df_window_put_line(wnd, statusbar, 0, 0);
        free(statusbar);
        return true;
    case BORDER:
        return true;
    case CLOCKTICK:
        df_config_set_standard(wnd);
        df_window_put_line(wnd, (char *)p1, df_window_width(wnd) - 8, 0);
        wnd->TimePosted = true;
        df_msg_send(wnd->PrevClock, msg, p1, p2);
        return true;
    case CLOSE_WINDOW:
        df_msg_send(wnd, RELEASE_CLOCK, 0, 0);
        break;
    default:
        break;
    }
    return df_window_base_wndproc(STATUSBAR, wnd, msg, p1, p2);
}
