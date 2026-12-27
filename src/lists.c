/* --------------- lists.c -------------- */

#include "dflat.h"

/* ----- set focus to the next sibling ----- */
void df_list_set_next_focus(void) {
    if (df_window_state()->focus != NULL) {
        WINDOW wnd1 = df_window_state()->focus, pwnd;
        while (true) {
            pwnd = df_window_parent(wnd1);
            if (df_window_next_sibling(wnd1) != NULL)
                wnd1 = df_window_next_sibling(wnd1);
            else if (pwnd != NULL)
                wnd1 = df_window_first_child(pwnd);
            if (wnd1 == NULL || wnd1 == df_window_state()->focus) {
                wnd1 = pwnd;
                break;
            }
            if (df_window_class(wnd1) == STATUSBAR || df_window_class(wnd1) == MENUBAR)
                continue;
            if (df_window_is_visible(wnd1))
                break;
        }
        if (wnd1 != NULL) {
            while (wnd1->childfocus != NULL)
                wnd1 = wnd1->childfocus;
            if (wnd1->condition != ISCLOSING)
                df_msg_send(wnd1, SETFOCUS, true, 0);
        }
    }
}

/* ----- set focus to the previous sibling ----- */
void df_list_set_prev_focus(void) {
    if (df_window_state()->focus != NULL) {
        WINDOW wnd1 = df_window_state()->focus, pwnd;
        while (true) {
            pwnd = df_window_parent(wnd1);
            if (df_window_prev_sibling(wnd1) != NULL)
                wnd1 = df_window_prev_sibling(wnd1);
            else if (pwnd != NULL)
                wnd1 = df_window_last_child(pwnd);
            if (wnd1 == NULL || wnd1 == df_window_state()->focus) {
                wnd1 = pwnd;
                break;
            }
            if (df_window_class(wnd1) == STATUSBAR)
                continue;
            if (df_window_is_visible(wnd1))
                break;
        }
        if (wnd1 != NULL) {
            while (wnd1->childfocus != NULL)
                wnd1 = wnd1->childfocus;
            if (wnd1->condition != ISCLOSING)
                df_msg_send(wnd1, SETFOCUS, true, 0);
        }
    }
}

/* ------- move a window to the end of its parents list ----- */
void df_list_refocus(WINDOW wnd) {
    if (df_window_parent(wnd) != NULL) {
        df_list_remove_window(wnd);
        df_list_append_window(wnd);
        df_list_refocus(df_window_parent(wnd));
    }
}

/* ---- remove a window from the linked list ---- */
void df_list_remove_window(WINDOW wnd) {
    if (wnd != NULL) {
        WINDOW pwnd = df_window_parent(wnd);
        if (df_window_prev_sibling(wnd) != NULL)
            df_window_set_next_sibling(df_window_prev_sibling(wnd), df_window_next_sibling(wnd));
        if (df_window_next_sibling(wnd) != NULL)
            df_window_set_prev_sibling(df_window_next_sibling(wnd), df_window_prev_sibling(wnd));
        if (pwnd != NULL) {
            if (wnd == df_window_first_child(pwnd))
                df_window_set_first_child(pwnd, df_window_next_sibling(wnd));
            if (wnd == df_window_last_child(pwnd))
                df_window_set_last_child(pwnd, df_window_prev_sibling(wnd));
        }
    }
}

/* ---- append a window to the linked list ---- */
void df_list_append_window(WINDOW wnd) {
    if (wnd != NULL) {
        WINDOW pwnd = df_window_parent(wnd);
        if (pwnd != NULL) {
            /* a status bar child is kept topmost: insert the window
               below it rather than appending above it. Sibling order
               is z-order (df_video_char_in_view clips characters
               against later siblings), and df_list_refocus reuses this
               function, so focus changes cannot bury the status bar. */
            WINDOW sb = df_window_first_child(pwnd);
            while (sb != NULL && df_window_class(sb) != STATUSBAR)
                sb = df_window_next_sibling(sb);
            if (sb != NULL) {
                WINDOW prev = df_window_prev_sibling(sb);
                df_window_set_next_sibling(wnd, sb);
                df_window_set_prev_sibling(sb, wnd);
                df_window_set_prev_sibling(wnd, prev);
                if (prev != NULL)
                    df_window_set_next_sibling(prev, wnd);
                else
                    df_window_set_first_child(pwnd, wnd);
                return;
            }
            if (df_window_first_child(pwnd) == NULL)
                df_window_set_first_child(pwnd, wnd);
            if (df_window_last_child(pwnd) != NULL)
                df_window_set_next_sibling(df_window_last_child(pwnd), wnd);
            df_window_set_prev_sibling(wnd, df_window_last_child(pwnd));
            df_window_set_last_child(pwnd, wnd);
        }
        df_window_set_next_sibling(wnd, NULL);
    }
}

/* ----- if document windows and statusbar or menubar get the focus,
              pass it on ------- */
void df_list_skip_app_controls(void) {
    bool EmptyAppl = false;
    int ct = 0;
    while (!EmptyAppl && df_window_state()->focus != NULL) {
        CLASS cl = df_window_class(df_window_state()->focus);
        if (cl == MENUBAR || cl == STATUSBAR) {
            df_list_set_prev_focus();
            EmptyAppl = (cl == MENUBAR && ct++);
        } else
            break;
    }
}
