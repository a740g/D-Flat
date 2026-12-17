/* -------------- text.c -------------- */

#include "dflat.h"

int TextProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int i, len;
    CTLWINDOW *ct = GetControl(wnd);
    char *cp, *cp2;
    switch (msg)    {
		case SETFOCUS:
			return TRUE;
        case LEFT_BUTTON:
			return TRUE;
        case PAINT:
            if (ct == NULL ||
                ct->itext == NULL ||
                    GetText(wnd) != NULL)
                break;
            cp2 = ct->itext;
            len = min(ct->dwnd.h, MsgHeight(cp2));
            cp = cp2;
            for (i = 0; i < len && cp != NULL; i++)    {
                int mlen;
                char *txt;
                char *cp1;
                char *np = strchr(cp, '\n');
                size_t linelen = np ? (size_t)(np - cp) : strlen(cp);
                /* work on a copy: itext may point to a read-only
                   string literal (e.g. MessageBox text) */
                char *line = DFmalloc(linelen + 1);
                memcpy(line, cp, linelen);
                line[linelen] = '\0';
                mlen = (int)linelen;
                cp1 = line;
                while ((cp1=strchr(cp1,SHORTCUTCHAR)) != NULL) {
                    mlen += 3;
                    cp1++;
                }
                txt = DFmalloc(mlen+1);
                	CopyCommand(txt, line, FALSE, WndBackground(wnd));
                txt[mlen] = '\0';
                SendMessage(wnd, ADDTEXT, (PARAM)txt, 0);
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
    return BaseWndProc(TEXT, wnd, msg, p1, p2);
}
