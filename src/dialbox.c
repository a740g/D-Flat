/* ----------------- dialbox.c -------------- */

#include "dflat.h"

static int inFocusCommand(DBOX *);
static bool dbShortcutKeys(DBOX *, int);
static int ControlProc(WINDOW, MESSAGE, PARAM, PARAM);
static void FirstFocus(DBOX *db);
static void NextFocus(DBOX *db);
static void PrevFocus(DBOX *db);
static CTLWINDOW *AssociatedControl(DBOX *, int);

static bool SysMenuOpen;

/* The modal dialog box currently pumping df_msg_dispatch on the
   stack, or NULL. Used to defer application-level close requests
   until the modal dialog has unwound cleanly. */
static DF_DialState dial_state;
DF_DialState *df_dial_state(void)
{
    return &dial_state;
}

static DBOX **dbs = NULL;
static int dbct = 0;

/* --- clear all heap allocations to control text fields --- */
void df_dial_clear(void)
{
    int i;
    for (i = 0; i < dbct; i++)    {
        CTLWINDOW *ct = (*(dbs+i))->ctl;
        while (ct->Class)    {
            if ((ct->Class == EDITBOX ||
				 ct->Class == VALUEBOX ||
				 ct->Class == TEXTBOX ||
                 ct->Class == COMBOBOX) &&
                    ct->itext != NULL)	{
                free(ct->itext);
				ct->itext = NULL;
			}
            ct++;
        }
    }
    if (dbs != NULL)    {
        free(dbs);
        dbs = NULL;
    }
    dbct = 0;
}

/* -------- CREATE_WINDOW Message --------- */
static int CreateWindowMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    DBOX *db = wnd->extension;
    CTLWINDOW *ct = db->ctl;
    WINDOW cwnd;
    int rtn, i;
    /* ---- build a table of processed dialog boxes ---- */
    for (i = 0; i < dbct; i++)
        if (db == dbs[i])
            break;
    if (i == dbct)    {
        dbs = df_realloc(dbs, sizeof(DBOX *) * (dbct+1));
        *(dbs + dbct++) = db;
    }
    rtn = df_window_base_wndproc(DIALOG, wnd, CREATE_WINDOW, p1, p2);
    ct = db->ctl;
    while (ct->Class)    {
        int attrib = 0;
        if (df_window_test_attrib(wnd, NOCLIP))
            attrib |= NOCLIP;
        if (wnd->Modal)
            attrib |= SAVESELF;
        ct->setting = ct->isetting;
        if (ct->Class == EDITBOX && ct->dwnd.h > 1)
            attrib |= (MULTILINE | HASBORDER);
        else if ((ct->Class == LISTBOX || ct->Class == TEXTBOX) &&
				ct->dwnd.h > 2)
            attrib |= HASBORDER;
        cwnd = df_window_create(ct->Class,
                        ct->dwnd.title,
                        ct->dwnd.x+df_window_client_left(wnd),
                        ct->dwnd.y+df_window_client_top(wnd),
                        ct->dwnd.h,
                        ct->dwnd.w,
                        ct,
                        wnd,
                        ControlProc,
                        attrib);
        if ((ct->Class == EDITBOX || ct->Class == VALUEBOX ||
                ct->Class == TEXTBOX || ct->Class == COMBOBOX) &&
                    ct->itext != NULL)
            df_msg_send(cwnd, SETTEXT, (PARAM) ct->itext, 0);
        ct++;
    }
    return rtn;
}

/* -------- dialog mouse-zone messages ---------
   LEFT_BUTTON only detects the zone (returning true arms the
   click tracker); CLICK performs the zone's action. The zones
   (control box, combo/spin arrow columns) lie on the dialog
   itself, just outside their control windows. */
static bool MouseZoneMsg(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    DBOX *db = wnd->extension;
    CTLWINDOW *ct = db->ctl;
    if (df_window_state()->sizing || df_window_state()->moving)
        return true;
    if (df_window_hit_control_box(wnd, p1-df_window_left(wnd), p2-df_window_top(wnd))) {
        if (msg == CLICK)
            df_msg_post(wnd, KEYBOARD, ' ', ALTKEY);
        return true;
    }
    while (ct->Class)    {
        WINDOW cwnd = ct->wnd;
        if (ct->Class == COMBOBOX)    {
            if (p2 == df_window_top(cwnd) &&
                    p1 == df_window_right(cwnd)+1)    {
                if (msg == CLICK)
                    df_msg_send(cwnd, CLICK, p1, p2);
                return true;
            }
            if (msg == LEFT_BUTTON && df_window_class(df_window_state()->focus) == LISTBOX)
                df_msg_send(wnd, SETFOCUS, true, 0);
        }
        else if (ct->Class == SPINBUTTON)    {
            if (p2 == df_window_top(cwnd) &&
                    (p1 == df_window_right(cwnd)+1 ||
                     p1 == df_window_right(cwnd)+2))    {
                if (msg == CLICK)
                    df_msg_send(cwnd, CLICK, p1, p2);
                return true;
            }
        }
        ct++;
    }
    return false;
}

/* -------- KEYBOARD Message --------- */
static bool KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    DBOX *db = wnd->extension;
    CTLWINDOW *ct;

    if (df_window_state()->moving || df_window_state()->sizing)
        return false;
    switch ((int)p1)    {
        case F1:
            ct = df_dial_control(df_window_state()->focus);
            if (ct != NULL)
                if (df_help_display(wnd, ct->help))
                    return true;
            break;
        case SHIFT_HT:
        case BS:
        case UP:
            PrevFocus(db);
            break;
        case ALT_F6:
        case '\t':
        case FWD:
        case DN:
            NextFocus(db);
            break;
        case ' ':
            if (((int)p2 & ALTKEY) &&
                    df_window_test_attrib(wnd, CONTROLBOX))    {
                SysMenuOpen = true;
                df_menu_build_system(wnd);
				return true;
            }
            break;
        case CTRL_F4:
        case ESC:
            df_msg_send(wnd, COMMAND, ID_CANCEL, 0);
            break;
        default:
            /* ------ search all the shortcut keys ----- */
            if (dbShortcutKeys(db, (int) p1))
				return true;
            break;
    }
    return wnd->Modal;
}

/* -------- COMMAND Message --------- */
static bool CommandMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    DBOX *db = wnd->extension;
    switch ((int) p1)    {
        case ID_OK:
        case ID_CANCEL:
            if ((int)p2 != 0)
                return true;
            wnd->ReturnCode = (int) p1;
            if (wnd->Modal)
                df_msg_post(wnd, ENDDIALOG, 0, 0);
            else
                df_msg_send(wnd, CLOSE_WINDOW, true, 0);
            return true;
        case ID_HELP:
            if ((int)p2 != 0)
                return true;
            return df_help_display(wnd, db->HelpName);
        default:
            break;
    }
    return false;
}

/* ----- window-processing module, DIALOG window class ----- */
int df_dialog_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
	int rtn;
    DBOX *db = wnd->extension;

    switch (msg)    {
        case CREATE_WINDOW:
            return CreateWindowMsg(wnd, p1, p2);
        case SHIFT_CHANGED:
            if (wnd->Modal)
                return true;
            break;
        case LEFT_BUTTON:
            if (MouseZoneMsg(wnd, msg, p1, p2))
                return true;
            break;
        case CLICK:
            if (MouseZoneMsg(wnd, msg, p1, p2))
                return true;
            break;
        case KEYBOARD:
            if (KeyboardMsg(wnd, p1, p2))
                return true;
            break;
        case CLOSE_POPDOWN:
            SysMenuOpen = false;
            break;
        case LB_SELECTION:
        case LB_CHILDSELECTION:
        case LB_CHOOSE:
            if (SysMenuOpen)
                return true;
            df_msg_send(wnd, COMMAND, inFocusCommand(db), msg);
            break;
		case SETFOCUS:
			if ((int)p1 && wnd->dfocus != NULL && df_window_is_visible(wnd))
				return df_msg_send(wnd->dfocus, SETFOCUS, true, 0);
			break;
        case COMMAND:
            if (CommandMsg(wnd, p1, p2))
                return true;
            break;
        case PAINT:
            p2 = true;
            break;
		case MOVE:
		case SIZE:
		    rtn = df_window_base_wndproc(DIALOG, wnd, msg, p1, p2);
			if (wnd->dfocus != NULL && df_window_is_visible(wnd))
				df_msg_send(wnd->dfocus, SETFOCUS, true, 0);
			return rtn;
        case CLOSE_WINDOW:
            if (!p1)    {
                df_msg_send(wnd, COMMAND, ID_CANCEL, 0);
                return true;
            }
            break;
        default:
            break;
    }
    return df_window_base_wndproc(DIALOG, wnd, msg, p1, p2);
}

/* ------- create and execute a dialog box ---------- */
bool df_dial_dialog(WINDOW wnd, DBOX *db, bool Modal,
  int (*wndproc)(struct window *, enum messages, PARAM, PARAM))
{
    bool rtn = false;
    int x = db->dwnd.x, y = db->dwnd.y;
    WINDOW DialogWnd;

    DialogWnd = df_window_create(DIALOG,
                        db->dwnd.title,
                        x, y,
                        db->dwnd.h,
                        db->dwnd.w,
                        db,
                        wnd,
                        wndproc,
                        (Modal ? SAVESELF : 0));
	df_msg_send(DialogWnd, SETFOCUS, true, 0);
    DialogWnd->Modal = Modal;
	FirstFocus(db);
    df_msg_post(DialogWnd, INITIATE_DIALOG, 0, 0);
    if (Modal)    {
        WINDOW saved_modal = df_dial_state()->modal;
        df_msg_send(DialogWnd, CAPTURE_MOUSE, 0, 0);
        df_msg_send(DialogWnd, CAPTURE_KEYBOARD, 0, 0);
        df_dial_state()->modal = DialogWnd;
	    while (df_msg_dispatch())
    	    ;
        rtn = DialogWnd->ReturnCode == ID_OK;
        df_msg_send(DialogWnd, RELEASE_MOUSE, 0, 0);
        df_msg_send(DialogWnd, RELEASE_KEYBOARD, 0, 0);
	    df_msg_send(DialogWnd, CLOSE_WINDOW, true, 0);
        df_dial_state()->modal = saved_modal;
    }
    return rtn;
}

/* ----- return command code of in-focus control window ---- */
static int inFocusCommand(DBOX *db)
{
    CTLWINDOW *ct = db->ctl;
    while (ct->Class)    {
        if (ct->wnd == df_window_state()->focus)
            return ct->command;
        ct++;
    }
    return -1;
}

/* -------- find a specified control structure ------- */
CTLWINDOW *df_dial_find_command(DBOX *db, int cmd, int Class)
{
    CTLWINDOW *ct = db->ctl;
    while (ct->Class)    {
        if (Class == -1 || (int)ct->Class == Class)
            if ((int)cmd == ct->command)
                return ct;
        ct++;
    }
    return NULL;
}

/* ---- return the window handle of a specified command ---- */
WINDOW df_dial_control_window(const DBOX *db, int cmd)
{
    const CTLWINDOW *ct = db->ctl;
    while (ct->Class)    {
        if (ct->Class != TEXT && (int)cmd == ct->command)
            return ct->wnd;
        ct++;
    }
    return NULL;
}

/* --- return a pointer to the control structure that matches a window --- */
CTLWINDOW *df_dial_window_control(DBOX *db, WINDOW wnd)
{
    CTLWINDOW *ct = db->ctl;
    while (ct->Class)    {
        if (ct->wnd == wnd)
            return ct;
        ct++;
    }
    return NULL;
}

static bool CtFocusable(const CTLWINDOW *);
static void RefocusFrom(DBOX *, CTLWINDOW *);

/* ---- set a control ON or OFF ----- */
void df_dial_control_setting(DBOX *db, int cmd,
                                int Class, int setting)
{
    CTLWINDOW *ct = df_dial_find_command(db, cmd, Class);
    if (ct != NULL)	{
        ct->isetting = setting;
		if (ct->wnd != NULL)    {
			ct->setting = setting;
			df_msg_send(ct->wnd, PAINT, 0, 0);
			/* a focused button that becomes disabled must
			   lose the focus */
			if (Class == BUTTON && setting == OFF &&
					(WINDOW)ct->wnd == df_window_state()->focus)
				RefocusFrom(db, ct);
		}
	}
}

/* move dialog focus off 'from' to the next focusable control,
   wrapping once; clears focus entirely if none exists */
static void RefocusFrom(DBOX *db, CTLWINDOW *from)
{
    CTLWINDOW *ct = from;
    int looped = 0;
    for (;;) {
        ct++;
        if (ct->Class == 0) {
            if (looped)
                break;
            looped = 1;
            ct = db->ctl;
        }
        if (CtFocusable(ct)) {
            df_msg_send(ct->wnd, SETFOCUS, true, 0);
            return;
        }
    }
    df_msg_send(from->wnd, SETFOCUS, false, 0);
}

/* ----- test if a control is on or off ----- */
bool df_dial_is_control_on(DBOX *db, int cmd, int Class)
{
    const CTLWINDOW *ct = df_dial_find_command(db, cmd, Class);
    return ct ? (ct->wnd ? ct->setting : ct->isetting) : false;
}

/* ---- return pointer to the text of a control window ---- */
char *df_dial_get_text_string(DBOX *db,int cmd,CLASS Class)
{
    CTLWINDOW *ct = df_dial_find_command(db, cmd, Class);
    if (ct != NULL)
        return ct->itext;
    else
        return NULL;
}

/* ------- set the text of a control specification ------ */
void df_dial_set_text(DBOX *db, int cmd,
                                    char *text, CLASS Class)
{
    CTLWINDOW *ct = df_dial_find_command(db, cmd, Class);
    if (ct != NULL)    {
		if (text != NULL)	{
			if (ct->Class == TEXT)
				ct->itext = text;  /* text may not go out of scope */
			else 	{
		        ct->itext = df_realloc(ct->itext, strlen(text)+1);
    		    strcpy(ct->itext, text);
			}
		}
		else	{
			if (ct->Class == TEXT)
				ct->itext = "";
			else 	{
				free(ct->itext);
				ct->itext = NULL;
			}
		}
		if (ct->wnd != NULL)	{
			if (text != NULL)
	            df_msg_send(ct->wnd, SETTEXT, (PARAM) text, 0);
			else
	            df_msg_send(ct->wnd, CLEARTEXT, 0, 0);
			df_msg_send(ct->wnd, PAINT, 0, 0);
		}
    }
}

/* ------- set the text of a control window ------ */
void df_dial_put_text(WINDOW wnd, int cmd, char *text)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, EDITBOX);

    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, VALUEBOX);
    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, TEXTBOX);
    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, COMBOBOX);
    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, LISTBOX);
    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, SPINBUTTON);
    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, TEXT);
    if (ct != NULL)        {
        WINDOW cwnd = (WINDOW) (ct->wnd);
        switch (ct->Class)    {
            case COMBOBOX:
            case VALUEBOX:
            case EDITBOX:
                df_msg_send(cwnd, CLEARTEXT, 0, 0);
                df_msg_send(cwnd, ADDTEXT, (PARAM) text, 0);
                if (!df_window_is_multiline(cwnd))
                    df_msg_send(cwnd, PAINT, 0, 0);
                break;
            case LISTBOX:
            case TEXTBOX:
            case SPINBUTTON:
                df_msg_send(cwnd, ADDTEXT, (PARAM) text, 0);
                break;
            case TEXT:    {
                df_msg_send(cwnd, CLEARTEXT, 0, 0);
                df_msg_send(cwnd, ADDTEXT, (PARAM) text, 0);
                df_msg_send(cwnd, PAINT, 0, 0);
                break;
            }
            default:
                break;
        }
    }
}

/* ------- get the text of a control window ------ */
void df_dial_get_text(WINDOW wnd, int cmd,
                                char *text, int len)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, EDITBOX);
    char *cp;

    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, VALUEBOX);
    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, COMBOBOX);
    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, TEXTBOX);
    if (ct == NULL)
        ct = df_dial_find_command(wnd->extension, cmd, TEXT);
    if (ct != NULL)    {
        WINDOW cwnd = (WINDOW) (ct->wnd);
        if (cwnd != NULL)    {
            switch (ct->Class)    {
                case TEXT:
                    if (df_window_text(cwnd) != NULL)    {
                        cp = strchr(df_window_text(cwnd), '\n');
                        if (cp != NULL)
                            len = (int) (cp - df_window_text(cwnd));
                        strncpy(text, df_window_text(cwnd), len);
                        *(text+len) = '\0';
                    }
                    break;
                case TEXTBOX:
                    if (df_window_text(cwnd) != NULL)
                        strncpy(text, df_window_text(cwnd), len);
                    break;
                case COMBOBOX:
                case VALUEBOX:
                case EDITBOX:
                    df_msg_send(cwnd,GETTEXT,(PARAM)text,len);
                    break;
                default:
                    break;
            }
        }
    }
}

/* ------- get the text of the selected item in a listbox control ------ */
void df_dial_get_list_text(WINDOW wnd, char *text, int cmd)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, LISTBOX);
    if (ct != NULL && ct->wnd != NULL)    {
        int sel = df_msg_send((WINDOW) ct->wnd, LB_CURRENTSELECTION, 0, 0);
        df_msg_send((WINDOW) ct->wnd, LB_GETTEXT, (PARAM) text, sel);
    }
}

/* ------- set the text of a listbox control window ------ */


/* ---- set numeric constraints on a VALUEBOX control ---- */
void df_dial_put_range(WINDOW wnd, int cmd, const VALUERANGE *range)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, VALUEBOX);
    if (ct != NULL && ct->wnd != NULL)
        df_valuebox_set_range((WINDOW) ct->wnd, range);
}

/* ---- get numeric constraints of a VALUEBOX control ---- */
bool df_dial_get_range(WINDOW wnd, int cmd, VALUERANGE *range)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, VALUEBOX);
    const VALUERANGE *r;
    if (ct == NULL || ct->wnd == NULL || range == NULL)
        return false;
    r = df_valuebox_get_range((WINDOW) ct->wnd);
    if (r == NULL)
        return false;
    *range = *r;
    return true;
}

/* ---- set the numeric value of a VALUEBOX control ---- */
bool df_dial_put_value(WINDOW wnd, int cmd, double value)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, VALUEBOX);
    if (ct == NULL || ct->wnd == NULL)
        return false;
    df_valuebox_set_window_value((WINDOW) ct->wnd, value);
    return true;
}

/* ---- get the numeric value of a VALUEBOX control ---- */
bool df_dial_get_value(WINDOW wnd, int cmd, double *out)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, VALUEBOX);
    if (ct == NULL || ct->wnd == NULL || out == NULL)
        return false;
    return df_valuebox_get_window_value((WINDOW) ct->wnd, out);
}

/* ---- validate a VALUEBOX control's text on dialog OK ----
   Returns true only for a well-formed in-range value. Bad input
   or an out-of-range value reports the problem, refocuses the
   control (clamping the display into range) and returns false. */
bool df_dial_check_value(WINDOW wnd, int cmd)
{
    CTLWINDOW *ct = df_dial_find_command(wnd->extension, cmd, VALUEBOX);
    WINDOW cwnd;
    const VALUERANGE *r;
    double v;
    char msg[80];
    if (ct == NULL || (cwnd = (WINDOW) ct->wnd) == NULL)
        return false;
    r = df_valuebox_get_range(cwnd);
    if (!df_valuebox_get_window_value(cwnd, &v))    {
        df_msgbox_show("Value Input", "Wrong Input");
        df_msg_send(cwnd, SETFOCUS, true, 0);
        return false;
    }
    if (r != NULL && (v < r->Min || v > r->Max))    {
        sprintf(msg, "Out of range : %g .. %g", r->Min, r->Max);
        df_msgbox_show("Value Input", msg);
        df_valuebox_set_window_value(cwnd, v < r->Min ? r->Min : r->Max);
        df_msg_send(cwnd, PAINT, 0, 0);
        df_msg_send(cwnd, SETFOCUS, true, 0);
        return false;
    }
    return true;
}

/* -- find control structure associated with text control -- */
static CTLWINDOW *AssociatedControl(DBOX *db,int Tcmd)
{
    CTLWINDOW *ct = db->ctl;
    while (ct->Class)    {
        if (ct->Class != TEXT)
            if ((int)ct->command == (int)Tcmd)
                break;
        ct++;
    }
    return ct;
}

/* --- process dialog box shortcut keys --- */
static bool dbShortcutKeys(DBOX *db, int ky)
{
    CTLWINDOW *ct;
    int ch = df_screen_alt_convert(ky);

    if (ch != 0)    {
        ct = db->ctl;
        while (ct->Class)    {
            char *cp = ct->itext;
            while (cp && *cp)    {
                if (*cp == SHORTCUTCHAR &&
                            tolower(*(cp+1)) == ch)    {
                    if (ct->Class == TEXT)
                        ct = AssociatedControl(db, ct->command);
                    if (ct->Class == RADIOBUTTON)
                        df_radio_set(db, ct);
                    else if (ct->Class == CHECKBOX)    {
                        ct->setting ^= ON;
                        df_msg_send(ct->wnd, PAINT, 0, 0);
                    }
                    else if (ct->Class)    {
                        df_msg_send(ct->wnd, SETFOCUS, true, 0);
                        if (ct->Class == BUTTON)
                           df_msg_send(ct->wnd,KEYBOARD,'\r',0);
                    }
                    return true;
                }
                cp++;
            }
            ct++;
        }
    }
	return false;
}

/* --- dynamically add or remove scroll bars
                            from a control window ---- */
static void df_dial_set_scrollbars(WINDOW wnd)
{
    int oldattr = df_window_attrib(wnd);
    if (wnd->wlines > df_window_client_height(wnd))
        df_window_add_attrib(wnd, VSCROLLBAR);
    else 
        df_window_clear_attrib(wnd, VSCROLLBAR);
    if (wnd->textwidth > df_window_client_width(wnd))
        df_window_add_attrib(wnd, HSCROLLBAR);
    else 
        df_window_clear_attrib(wnd, HSCROLLBAR);
    if (df_window_attrib(wnd) != oldattr)
        df_msg_send(wnd, BORDER, 0, 0);
}

/* ------- CREATE_WINDOW Message (Control) ----- */
static void CtlCreateWindowMsg(WINDOW wnd)
{
    CTLWINDOW *ct;
    ct = wnd->ct = wnd->extension;
    wnd->extension = NULL;
    if (ct != NULL)
        ct->wnd = wnd;
}

/* ------- KEYBOARD Message (Control) ----- */
static bool CtlKeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    CTLWINDOW *ct = df_dial_control(wnd);
    switch ((int) p1)    {
        case F1:
            if (df_window_state()->moving || df_window_state()->sizing)
                break;
            if (!df_help_display(wnd, ct->help))
                df_msg_send(df_window_parent(wnd),COMMAND,ID_HELP,0);
            return true;
        case ' ':
            if (!((int)p2 & ALTKEY))
                break;
            /* fall through */
        case ALT_F6:
        case CTRL_F4:
        case ALT_F4:
            df_msg_post(df_window_parent(wnd), KEYBOARD, p1, p2);
            return true;
        default:
            break;
    }
    if (df_window_class(wnd) == EDITBOX)
        if (df_window_is_multiline(wnd))
            return false;
    if (df_window_class(wnd) == TEXTBOX)
        if (df_window_height(wnd) > 1)
            return false;
    switch ((int) p1)    {
        case UP:
            if (!df_window_is_derived_from(wnd, LISTBOX))    {
                p1 = CTRL_FIVE;
                p2 = LEFTSHIFT;
            }
            break;
        case BS:
            if (!df_window_is_derived_from(wnd, EDITBOX))    {
                p1 = CTRL_FIVE;
                p2 = LEFTSHIFT;
            }
            break;
        case DN:
            if (!df_window_is_derived_from(wnd, LISTBOX) &&
                    !df_window_is_derived_from(wnd, COMBOBOX))
                p1 = '\t';
            break;
        case FWD:
            if (!df_window_is_derived_from(wnd, EDITBOX))
                p1 = '\t';
            break;
        case '\r':
            if (df_window_is_derived_from(wnd, EDITBOX))
                if (df_window_is_multiline(wnd))
                    break;
            if (df_window_is_derived_from(wnd, BUTTON))
                break;
            if (df_window_is_derived_from(wnd, LISTBOX))
                break;
            df_msg_send(df_window_parent(wnd), COMMAND, ID_OK, 0);
            return true;
        default:
            break;
    }
    return false;
}

/* ------- CLOSE_WINDOW Message (Control) ----- */
static void CtlCloseWindowMsg(WINDOW wnd)
{
    CTLWINDOW *ct = df_dial_control(wnd);
    if (ct != NULL)    {
        ct->wnd = NULL;
        if (df_window_parent(wnd)->ReturnCode == ID_OK)	{
            if (ct->Class == EDITBOX || ct->Class == COMBOBOX)	{
               	ct->itext=df_realloc(ct->itext,strlen(wnd->text)+1);
               	strcpy(ct->itext, wnd->text);
               	if (!df_window_is_multiline(wnd))    {
                   	char *cp = ct->itext+strlen(ct->itext)-1;
                   	if (*cp == '\n')
                       	*cp = '\0';
            	}
			}
            else if (ct->Class == RADIOBUTTON || ct->Class == CHECKBOX)
                ct->isetting = ct->setting;
        }
    }
}

static void FixColors(WINDOW wnd)
{
    CTLWINDOW *ct = wnd->ct;
	if (ct->Class != BUTTON)	{
		if (ct->Class != SPINBUTTON && ct->Class != COMBOBOX)	{
			if (ct->Class != EDITBOX && ct->Class != LISTBOX)	{
				wnd->WindowColors[FRAME_COLOR][FG] = 
					df_window_parent(wnd)->WindowColors[FRAME_COLOR][FG];
				wnd->WindowColors[FRAME_COLOR][BG] = 
					df_window_parent(wnd)->WindowColors[FRAME_COLOR][BG];
				wnd->WindowColors[STD_COLOR][FG] = 
					df_window_parent(wnd)->WindowColors[STD_COLOR][FG];
				wnd->WindowColors[STD_COLOR][BG] = 
					df_window_parent(wnd)->WindowColors[STD_COLOR][BG];
			}
		}
	}
}

/* -- generic window processor used by dialog box controls -- */
static int ControlProc(WINDOW wnd,MESSAGE msg,PARAM p1,PARAM p2)
{
    DBOX *db;

    if (wnd == NULL)
        return false;
    db = df_window_parent(wnd) ? df_window_parent(wnd)->extension : NULL;

    switch (msg)    {
        case CREATE_WINDOW:
            CtlCreateWindowMsg(wnd);
            break;
        case KEYBOARD:
            if (CtlKeyboardMsg(wnd, p1, p2))
                return true;
            break;
        case PAINT:
			FixColors(wnd);
            if (df_window_class(wnd) == EDITBOX ||
                    df_window_class(wnd) == LISTBOX ||
                        df_window_class(wnd) == TEXTBOX)
                df_dial_set_scrollbars(wnd);
            break;
        case BORDER:
			FixColors(wnd);
            if (df_window_class(wnd) == EDITBOX)    {
                WINDOW oldFocus = df_window_state()->focus;
                df_window_state()->focus = NULL;
                df_window_default_wndproc(wnd, msg, p1, p2);
                df_window_state()->focus = oldFocus;
                return true;
            }
            break;
        case SETFOCUS:	{
			WINDOW pwnd = df_window_parent(wnd);
            if (p1)    {
				WINDOW oldFocus = df_window_state()->focus;
				bool focusCleared = false;
				if (pwnd && df_window_class(oldFocus) != APPLICATION &&
						!df_window_is_ancestor(df_window_state()->focus, pwnd))	{
					df_window_state()->focus = NULL;
					df_msg_send(oldFocus, BORDER, 0, 0);
					df_msg_send(pwnd, SHOW_WINDOW, 0, 0);
					df_window_state()->focus = oldFocus;
					df_window_clear_visible(oldFocus);
					focusCleared = true;
				}
				if (df_window_class(oldFocus) == APPLICATION &&
						df_window_next_sibling(pwnd) != NULL)
					pwnd->wasCleared = false;
                df_window_default_wndproc(wnd, msg, p1, p2);
				/* undo only our own ClearVisible: oldFocus may
				   have hidden itself during the focus change
				   (e.g. a combo box drop-down on SETFOCUS false)
				   and must stay hidden */
				if (focusCleared)
					df_window_set_visible(oldFocus);
				if (pwnd != NULL)	{
					pwnd->dfocus = wnd;
	                df_msg_send(pwnd, COMMAND,
    	                inFocusCommand(db), ENTERFOCUS);
				}
                return true;
            }
            else
                df_msg_send(pwnd, COMMAND,
                    inFocusCommand(db), LEAVEFOCUS);
            break;
		}
        case CLOSE_WINDOW:
            CtlCloseWindowMsg(wnd);
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

/* ---- can this control take the keyboard focus? ---- */
static bool CtFocusable(const CTLWINDOW *ct)
{
    if (ct->Class == TEXT || ct->Class == BOX)
        return false;
    /* disabled buttons are skipped */
    if (ct->Class == BUTTON &&
            (ct->wnd ? ct->setting : ct->isetting) == OFF)
        return false;
    return true;
}

/* ---- change the focus to the first control --- */
static void FirstFocus(DBOX *db)
{
    CTLWINDOW *ct = db->ctl;
	if (ct != NULL)	{
		while (!CtFocusable(ct))	{
			ct++;
			if (ct->Class == 0)
				return;
		}
		df_msg_send(ct->wnd, SETFOCUS, true, 0);
	}
}

/* ---- change the focus to the next control --- */
static void NextFocus(DBOX *db)
{
    CTLWINDOW *ct = df_dial_window_control(db, df_window_state()->focus);
	int looped = 0;
	if (ct != NULL)	{
		do	{
			ct++;
			if (ct->Class == 0)	{
				if (looped)
					return;
				looped++;
				ct = db->ctl;
			}
		} while (!CtFocusable(ct));
		df_msg_send(ct->wnd, SETFOCUS, true, 0);
	}
}

/* ---- change the focus to the previous control --- */
static void PrevFocus(DBOX *db)
{
    CTLWINDOW *ct = df_dial_window_control(db, df_window_state()->focus);
	int looped = 0;
	if (ct != NULL)	{
		do	{
			if (ct == db->ctl)	{
				if (looped)
					return;
				looped++;
				while (ct->Class)
					ct++;
			}
			--ct;
		} while (!CtFocusable(ct));
		df_msg_send(ct->wnd, SETFOCUS, true, 0);
	}
}

void df_dial_set_focus_cursor(WINDOW wnd)
{
    if (wnd == df_window_state()->focus)    {
        df_msg_send(NULL, SHOW_CURSOR, 0, 0);
        df_msg_send(wnd, KEYBOARD_CURSOR, 1, 0);
    }
}
