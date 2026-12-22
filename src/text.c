/* -------------- text.c -------------- */

#include "dflat.h"

int df_text_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int i, len;
    CTLWINDOW *ct = df_dial_control(wnd);
    char *cp, *cp2;
    switch (msg)    {
		case SETFOCUS:
			return true;
        case LEFT_BUTTON:
			return true;
        case PAINT:
            if (ct == NULL ||
                ct->itext == NULL ||
                    df_window_text(wnd) != NULL)
                break;
            cp2 = ct->itext;
            len = df_min(ct->dwnd.h, df_msgbox_height(cp2));
            cp = cp2;
            for (i = 0; i < len && cp != NULL; i++)    {
                int mlen;
                char *txt;
                char *cp1;
                char *np = strchr(cp, '\n');
                size_t linelen = np ? (size_t)(np - cp) : strlen(cp);
                /* work on a copy: itext may point to a read-only
                   string literal (e.g. MessageBox text) */
                char *line = df_malloc(linelen + 1);
                memcpy(line, cp, linelen);
                line[linelen] = '\0';
                mlen = (int)linelen;
                cp1 = line;
                while ((cp1=strchr(cp1,SHORTCUTCHAR)) != NULL) {
                    mlen += 3;
                    cp1++;
                }
                txt = df_malloc(mlen+1);
                	df_menu_copy_command(txt, line, false, df_window_std_bg(wnd));
                txt[mlen] = '\0';
                df_msg_send(wnd, ADDTEXT, (PARAM)txt, 0);
                free(line);
                if (np != NULL)
                    cp = np + 1;
                else
                    cp = NULL;
                free(txt);
            }
            break;
        default:
            break;
    }
    return df_window_base_wndproc(TEXT, wnd, msg, p1, p2);
}
