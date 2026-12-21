/* -------------- combobox.c -------------- */

#include "dflat.h"

int ListProc(WINDOW, MESSAGE, PARAM, PARAM);

int ComboProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            wnd->extension = CreateWindow(
                        LISTBOX,
                        NULL,
                        wnd->rc.lf,wnd->rc.tp+1,
                        wnd->ht-1 > 3 ? wnd->ht-1 : 3, wnd->wd+1,
                        NULL,
                        wnd,
                        ListProc,
                        HASBORDER | NOCLIP | SAVESELF);
            ((WINDOW)(wnd->extension))->ct->command =
                                        wnd->ct->command;
            wnd->ht = 1;
            wnd->rc.bt = wnd->rc.tp;
			break;
        case PAINT:
            foreground = WndBackground(wnd);
            background = WndForeground(wnd);
            wputch(wnd, DOWNSCROLLBOX, WindowWidth(wnd), 0);
            break;
        case KEYBOARD:
            if ((int)p1 == DN)    {
                SendMessage(wnd->extension, SETFOCUS, true, 0);
                return true;
            }
            break;
        case CLICK:
            if ((int)p1 == GetRight(wnd) + 1)
                SendMessage(wnd->extension, SETFOCUS, true, 0);
            break;
        case CLOSE_WINDOW:
            SendMessage(wnd->extension, CLOSE_WINDOW, 0, 0);
            break;
        default:
            break;
    }
    return BaseWndProc(COMBOBOX, wnd, msg, p1, p2);
}

int ListProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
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
        int avail = SCREENHEIGHT - GetTop(wnd) - 2; /* HASBORDER rows */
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
        return DefaultWndProc(wnd, msg, p1, p2);
    switch (msg)    {
        case CREATE_WINDOW:
            wnd->ct = DFmalloc(sizeof(CTLWINDOW));
            wnd->ct->setting = OFF;
			wnd->WindowColors[FRAME_COLOR][FG] = 
				wnd->WindowColors[STD_COLOR][FG];
			wnd->WindowColors[FRAME_COLOR][BG] = 
				wnd->WindowColors[STD_COLOR][BG];
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            return rtn;
        case SETFOCUS:
            if ((int)p1 == false)    {
				if (!wnd->isHelping)	{
                	SendMessage(wnd, HIDE_WINDOW, 0, 0);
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
            currFocus = inFocus;
            inFocus = NULL;
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            inFocus = currFocus;
            return rtn;
        case LB_SELECTION: {
            WINDOW pwnd = GetParent(GetParent(wnd));
            WINDOW cwnd = ControlWindow(pwnd->extension,
                                        wnd->ct->command);
            rtn = DefaultWndProc(wnd, msg, p1, p2);
            /* size the buffer for the actual item text */
            {
                char *item = (char *)TextLine(wnd, wnd->selection);
                size_t need = item ?
                    strcspn(item, "\n") + 2 : 2;
                text = DFGrowBuf((void **)&text, &text_cap, need);
            }
            SendMessage(wnd, LB_GETTEXT,
                            (PARAM) text, wnd->selection);
            PutItemText(pwnd, wnd->ct->command, text);
            SendMessage(cwnd, PAINT, 0, 0);
            cwnd->TextChanged = true;
            return rtn;
        }
        case KEYBOARD: {
            WINDOW pwnd = GetParent(GetParent(wnd));
            WINDOW cwnd = ControlWindow(pwnd->extension,
                                        wnd->ct->command);
            switch ((int) p1)    {
                case ESC:
                case FWD:
                case BS:
                    SendMessage(cwnd, SETFOCUS, true, 0);
                    return true;
                default:
                    break;
            }
            break;
        }
        case LB_CHOOSE: {
            WINDOW pwnd = GetParent(GetParent(wnd));
            WINDOW cwnd = ControlWindow(pwnd->extension,
                                        wnd->ct->command);
            SendMessage(cwnd, SETFOCUS, true, 0);
            /* notify the owning dialog that a combo item was chosen */
            SendMessage(pwnd, COMMAND, wnd->ct->command, LB_CHOOSE);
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
    return DefaultWndProc(wnd, msg, p1, p2);
}

void PutComboListText(WINDOW wnd, int cmd, char *text)
{
    CTLWINDOW *ct = FindCommand(wnd->extension, cmd, COMBOBOX);
    if (ct != NULL)        {
        WINDOW lwnd = ((WINDOW)(ct->wnd))->extension;
        SendMessage(lwnd, ADDTEXT, (PARAM) text, 0);
    }
}
