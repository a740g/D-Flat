/* ------------ log .c ------------ */

#include "dflat.h"


static char *message[] = {
    #undef DFlatMsg
    #define DFlatMsg(m) " " #m,
    #include "dflatmsg.h"
    NULL
};

static FILE *log = NULL;

void df_log_messages (WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    if (log != NULL && message[msg][0] != ' ')
        fprintf(log,
            "%-20.20s %-12.12s %-20.20s, %5.5lld, %5.5lld\n",
            wnd ? (df_window_title(wnd) ? df_window_title(wnd) : "") : "",
            wnd ? df_class_names()[df_window_class(wnd)] : "",
            message[msg]+1, (long long)p1, (long long)p2);
}

static int LogProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    WINDOW cwnd = df_dial_control_window(df_log_dialog(), ID_LOGLIST);
    char **mn = message;
    switch (msg)    {
        case INITIATE_DIALOG:
            df_window_add_attrib(cwnd, MULTILINE | VSCROLLBAR);
            while (*mn)    {
                df_msg_send(cwnd, ADDTEXT, (PARAM) (*mn), 0);
                mn++;
            }
            df_msg_send(cwnd, SHOW_WINDOW, 0, 0);
            break;
        case COMMAND:
            if ((int) p1 == ID_OK)    {
                int item;
                int tl = df_window_text_line_count(cwnd);
                for (item = 0; item < tl; item++)
                    if (df_listbox_item_selected(cwnd, item))
                        mn[item][0] = LISTSELECTOR;
            }
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

void df_log_open(WINDOW wnd)
{
    /* the APPLICATION window's extension is its MBAR */
    MBAR *appmenu = (wnd != NULL) ? (MBAR *)wnd->extension : NULL;
    if (df_dial_dialog(wnd, df_log_dialog(), true, LogProc))    {
        if (df_checkbox_setting(df_log_dialog(), ID_LOGGING))    {
            log = fopen("DFLAT.LOG", "wt");
            if (appmenu != NULL)
                df_menu_set_toggle(appmenu, ID_LOG);
        }
        else if (log != NULL)    {
            fclose(log);
            log = NULL;
            if (appmenu != NULL)
                df_menu_clear_toggle(appmenu, ID_LOG);
        }
    }
}

