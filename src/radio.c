/* -------- radio.c -------- */

#include "dflat.h"

int df_radiobutton_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    DBOX *db = df_window_parent(wnd)->extension;
    CTLWINDOW *ct = df_dial_control(wnd);
    if (ct != NULL)    {
        switch (msg)    {
            case SETFOCUS:
                if (!(int)p1)
                    df_msg_send(NULL, HIDE_CURSOR, 0, 0);
                /* fall through */
            case MOVE:
                rtn = df_window_base_wndproc(RADIOBUTTON,wnd,msg,p1,p2);
                df_dial_set_focus_cursor(wnd);
                return rtn;
            case PAINT:    {
                char rb[] = "( )";
                if (ct->setting)
                    rb[1] = 7;
                df_msg_send(wnd, CLEARTEXT, 0, 0);
                df_msg_send(wnd, ADDTEXT, (PARAM) rb, 0);
                df_dial_set_focus_cursor(wnd);
                break;
            }
            case KEYBOARD:
                if ((int)p1 != ' ')
                    break;
                /* fall through */
            case CLICK:
                df_radio_set(db, ct);
                break;
            case LEFT_BUTTON:
                /* consume the press so the release pairs as a
                   potential CLICK; selecting happens on CLICK */
                return true;
            default:
                break;
        }
    }
    return df_window_base_wndproc(RADIOBUTTON, wnd, msg, p1, p2);
}

static bool Setting = true;

void df_radio_set(DBOX *db, CTLWINDOW *ct)
{
	Setting = false;
	df_radio_push(db, ct->command);
	Setting = true;
}

void df_radio_push(DBOX *db, int cmd)
{
    CTLWINDOW *ctt = db->ctl;
    CTLWINDOW *ct = df_dial_find_command(db, cmd, RADIOBUTTON);
    /* rct is indexed by the control's row within the dialog, so it
       is sized to the dialog height -- allocated per call, no
       arbitrary radio-count limit */
    int ny = db->dwnd.h + 1;
    CTLWINDOW **rct;
    int i;

	if (ct == NULL)
		return;

    rct = df_malloc((size_t)ny * sizeof(*rct));
    memset(rct, 0, (size_t)ny * sizeof(*rct));

    /* --- clear all the radio buttons
                in this group on the dialog box --- */

    /* -------- build a table of all radio buttons at the
            same x vector ---------- */
    while (ctt->Class)    {
        if (ctt->Class == RADIOBUTTON && ctt->dwnd.y < ny)
            if (ct->dwnd.x == ctt->dwnd.x)
                rct[ctt->dwnd.y] = ctt;
        ctt++;
    }

    /* ----- find the start of the radiobutton group ---- */
    i = ct->dwnd.y < ny ? ct->dwnd.y : ny - 1;
    while (i >= 0 && rct[i] != NULL)
        --i;
    /* ---- ignore everthing before the group ------ */
    while (i >= 0)
        rct[i--] = NULL;

    /* ----- find the end of the radiobutton group ---- */
    i = ct->dwnd.y < ny ? ct->dwnd.y : ny - 1;
    while (i < ny && rct[i] != NULL)
        i++;
    /* ---- ignore everthing past the group ------ */
    while (i < ny)
        rct[i++] = NULL;

    for (i = 0; i < ny; i++)    {
        if (rct[i] != NULL)    {
            int wason = rct[i]->setting;
            rct[i]->setting = OFF;
			if (Setting)
	            rct[i]->isetting = OFF;
            if (wason)
                df_msg_send(rct[i]->wnd, PAINT, 0, 0);
        }
    }
	/* ----- set the specified radio button on ----- */
    ct->setting = ON;
	if (Setting)
	    ct->isetting = ON;
    df_msg_send(ct->wnd, PAINT, 0, 0);
    free(rct);
}

bool df_radio_setting(DBOX *db, int cmd)
{
    CTLWINDOW *ct = df_dial_find_command(db, cmd, RADIOBUTTON);
    return ct ? (ct->wnd ? (ct->setting==ON) : (ct->isetting==ON)) : false;
}
