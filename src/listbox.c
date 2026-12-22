/* ------------- listbox.c ------------ */

#include "dflat.h"

static int ExtendSelections(WINDOW, int, int);
static void TestExtended(WINDOW, PARAM);
static void ClearAllSelections(WINDOW);
static void SetSelection(WINDOW, int);
static void FlipSelection(WINDOW, int);
static void ClearSelection(WINDOW, int);
static void ChangeSelection(WINDOW, int, int);
static void WriteSelection(WINDOW, int, int, RECT *);
static bool SelectionInWindow(WINDOW, int);

static int py = -1;    /* the previous y mouse coordinate */

/* --------- SHIFT_F8 Key ------------ */
static void AddModeKey(WINDOW wnd)
{
    if (df_window_is_multiline(wnd))    {
        wnd->AddMode ^= true;
        df_msg_send(df_window_parent(wnd), ADDSTATUS,
            wnd->AddMode ? ((PARAM) "Add Mode") : 0, 0);
    }
}

/* --------- UP (Up Arrow) Key ------------ */
static void UpKey(WINDOW wnd, PARAM p2)
{
    if (wnd->selection > 0)    {
        if (wnd->selection == wnd->wtop)    {
            df_window_base_wndproc(LISTBOX, wnd, KEYBOARD, UP, p2);
            df_msg_post(wnd, LB_SELECTION, wnd->selection-1,
                df_window_is_multiline(wnd) ? p2 : false);
        }
        else    {
            int newsel = wnd->selection-1;
            if (wnd->wlines == df_window_client_height(wnd))
                while ((unsigned char)*df_window_text_line(wnd, newsel) == LINE)
                    --newsel;
            df_msg_post(wnd, LB_SELECTION, newsel,
                df_window_is_multiline(wnd) ? p2 :
                false);
        }
    }
}

/* --------- DN (Down Arrow) Key ------------ */
static void DnKey(WINDOW wnd, PARAM p2)
{
    if (wnd->selection < wnd->wlines-1)    {
        if (wnd->selection == wnd->wtop+df_window_client_height(wnd)-1)  {
            df_window_base_wndproc(LISTBOX, wnd, KEYBOARD, DN, p2);
            df_msg_post(wnd, LB_SELECTION, wnd->selection+1,
                df_window_is_multiline(wnd) ? p2 : false);
        }
        else    {
            int newsel = wnd->selection+1;
            if (wnd->wlines == df_window_client_height(wnd))
                while ((unsigned char)*df_window_text_line(wnd, newsel) == LINE)
                    newsel++;
            df_msg_post(wnd, LB_SELECTION, newsel,
                df_window_is_multiline(wnd) ? p2 :
                false);
        }
    }
}

/* --------- HOME and PGUP Keys ------------ */
static void HomePgUpKey(WINDOW wnd, PARAM p1, PARAM p2)
{
    df_window_base_wndproc(LISTBOX, wnd, KEYBOARD, p1, p2);
    df_msg_post(wnd, LB_SELECTION, wnd->wtop,
        df_window_is_multiline(wnd) ? p2 :
        false);
}

/* --------- END and PGDN Keys ------------ */
static void EndPgDnKey(WINDOW wnd, PARAM p1, PARAM p2)
{
    int bot;
    df_window_base_wndproc(LISTBOX, wnd, KEYBOARD, p1, p2);
    bot = wnd->wtop+df_window_client_height(wnd)-1;
    if (bot > wnd->wlines-1)
        bot = wnd->wlines-1;
    df_msg_post(wnd, LB_SELECTION, bot,
        df_window_is_multiline(wnd) ? p2 :
        false);
}

/* --------- Space Bar Key ------------ */
static void SpacebarKey(WINDOW wnd, PARAM p2)
{
    if (df_window_is_multiline(wnd))    {
        int sel = df_msg_send(wnd, LB_CURRENTSELECTION, 0, 0);
        if (sel != -1)    {
            if (wnd->AddMode)
                FlipSelection(wnd, sel);
            if (df_listbox_item_selected(wnd, sel))    {
                if (!((int) p2 & (LEFTSHIFT | RIGHTSHIFT)))
                    wnd->AnchorPoint = sel;
                ExtendSelections(wnd, sel, (int) p2);
            }
            else
                wnd->AnchorPoint = -1;
            df_msg_send(wnd, PAINT, 0, 0);
        }
    }
}

/* --------- Enter ('\r') Key ------------ */
static void EnterKey(WINDOW wnd)
{
    if (wnd->selection != -1)    {
        df_msg_send(wnd, LB_SELECTION, wnd->selection, true);
        df_msg_send(wnd, LB_CHOOSE, wnd->selection, 0);
    }
}

/* --------- All Other Key Presses ------------ */
static void KeyPress(WINDOW wnd, PARAM p1, PARAM p2)
{
    int sel = wnd->selection+1;
    while (sel < wnd->wlines)    {
        char *cp = df_window_text_line(wnd, sel);
        if (cp == NULL)
            break;
        if (df_window_is_multiline(wnd))
            cp++;
        if (tolower(*cp) == (int)p1)    {
            df_msg_send(wnd, LB_SELECTION, sel,
                df_window_is_multiline(wnd) ? p2 : false);
            if (!SelectionInWindow(wnd, sel))    {
                wnd->wtop = sel-df_window_client_height(wnd)+1;
                df_msg_send(wnd, PAINT, 0, 0);
            }
            break;
        }
        sel++;
    }
}

/* --------- KEYBOARD Message ------------ */
static int KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    switch ((int) p1)    {
        case SHIFT_F8:
        case CTRL_F8:
            AddModeKey(wnd);
            return true;
        case UP:
            TestExtended(wnd, p2);
            UpKey(wnd, p2);
            return true;
        case DN:
            TestExtended(wnd, p2);
            DnKey(wnd, p2);
            return true;
        case PGUP:
        case HOME:
            TestExtended(wnd, p2);
            HomePgUpKey(wnd, p1, p2);
            return true;
        case PGDN:
        case END:
            TestExtended(wnd, p2);
            EndPgDnKey(wnd, p1, p2);
            return true;
        case ' ':
            SpacebarKey(wnd, p2);
            break;
        case '\r':
            EnterKey(wnd);
            return true;
        default:
            KeyPress(wnd, p1, p2);
            break;
    }
    return false;
}

/* ------- LEFT_BUTTON Message -------- */
static int LeftButtonMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int my = (int) p2 - df_window_top(wnd);
    if (my >= wnd->wlines-wnd->wtop)
        my = wnd->wlines - wnd->wtop;

    if (!df_rect_inside(p1, p2, df_rect_client(wnd)))
        return false;
    if (wnd->wlines && my != py)    {
        int sel = wnd->wtop+my-1;
        int sh = df_screen_get_mods();
        if (!(sh & (LEFTSHIFT | RIGHTSHIFT)))    {
            if (!(sh & CTRLKEY))
                ClearAllSelections(wnd);
            wnd->AnchorPoint = sel;
            df_msg_send(wnd, PAINT, 0, 0);
        }
        df_msg_send(wnd, LB_SELECTION, sel, true);
        py = my;
    }
    return true;
}

/* ------------- DOUBLE_CLICK Message ------------ */
static int DoubleClickMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if (df_window_state()->moving || df_window_state()->sizing)
        return false;
    if (wnd->wlines)    {
        RECT rc = df_rect_client(wnd);
        df_window_base_wndproc(LISTBOX, wnd, DOUBLE_CLICK, p1, p2);
        if (df_rect_inside(p1, p2, rc))
            df_msg_send(wnd, LB_CHOOSE, wnd->selection, 0);
    }
    return true;
}

/* ------------ ADDTEXT Message -------------- */
static int AddTextMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int rtn = df_window_base_wndproc(LISTBOX, wnd, ADDTEXT, p1, p2);
    if (wnd->selection == -1)
        df_msg_send(wnd, LB_SETSELECTION, 0, 0);
    if (*(char *)p1 == LISTSELECTOR)
        wnd->SelectCount++;
    return rtn;
}

/* --------- GETTEXT Message ------------ */
static void GetTextMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    if ((int)p2 != -1)    {
        char *cp1 = (char *)p1;
        char *cp2 = df_window_text_line(wnd, (int)p2);
        while (cp2 && *cp2 && *cp2 != '\n')
            *cp1++ = *cp2++;
        *cp1 = '\0';
    }
}

/* --------- LISTBOX Window Processing Module ------------ */
int df_listbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            df_window_base_wndproc(LISTBOX, wnd, msg, p1, p2);
            wnd->selection = -1;
            wnd->AnchorPoint = -1;
            return true;
        case KEYBOARD:
            if (df_window_state()->moving || df_window_state()->sizing)
                break;
            if (KeyboardMsg(wnd, p1, p2))
                return true;
            break;
        case LEFT_BUTTON:
            if (LeftButtonMsg(wnd, p1, p2) == true)
                return true;
            break;
        case DOUBLE_CLICK:
            if (DoubleClickMsg(wnd, p1, p2))
                return true;
            break;
        case BUTTON_RELEASED:
            if (df_window_state()->moving || df_window_state()->sizing || df_textbox_state()->vsliding)
                break;
            py = -1;
            return true;
        case ADDTEXT:
            return AddTextMsg(wnd, p1, p2);
        case LB_GETTEXT:
            GetTextMsg(wnd, p1, p2);
            return true;
        case CLEARTEXT:
            wnd->selection = -1;
            wnd->AnchorPoint = -1;
            wnd->SelectCount = 0;
            break;
        case PAINT:
            df_window_base_wndproc(LISTBOX, wnd, msg, p1, p2);
            WriteSelection(wnd, wnd->selection, true, (RECT *)p1);
            return true;
		case SETFOCUS:
            df_window_base_wndproc(LISTBOX, wnd, msg, p1, p2);
			if ((int)p1)
            	WriteSelection(wnd, wnd->selection, true, NULL);
            return true;
        case SCROLL:
        case HORIZSCROLL:
        case SCROLLPAGE:
        case HORIZPAGE:
        case SCROLLDOC:
            df_window_base_wndproc(LISTBOX, wnd, msg, p1, p2);
            WriteSelection(wnd,wnd->selection,true,NULL);
            return true;
        case LB_CHOOSE:
            df_msg_send(df_window_parent(wnd), LB_CHOOSE, p1, p2);
            return true;
        case LB_SELECTION:
            ChangeSelection(wnd, (int) p1, (int) p2);
            /* notify the parent without clobbering its own
               selection state (e.g. a parent popdown menu) */
            df_msg_send(df_window_parent(wnd), LB_CHILDSELECTION,
                wnd->selection, 0);
            return true;
        case LB_CURRENTSELECTION:
            return wnd->selection;
        case LB_SETSELECTION:
            ChangeSelection(wnd, (int) p1, 0);
            return true;
        case CLOSE_WINDOW:
            if (df_window_is_multiline(wnd) && wnd->AddMode)    {
                wnd->AddMode = false;
                df_msg_send(df_window_parent(wnd), ADDSTATUS, 0, 0);
            }
            break;
        default:
            break;
    }
    return df_window_base_wndproc(LISTBOX, wnd, msg, p1, p2);
}

static bool SelectionInWindow(WINDOW wnd, int sel)
{
    return (wnd->wlines && sel >= wnd->wtop &&
            sel < wnd->wtop+df_window_client_height(wnd));
}

static void  WriteSelection(WINDOW wnd, int sel,
                                    int reverse, RECT *rc)
{
    if (df_window_is_visible(wnd))
        if (SelectionInWindow(wnd, sel))    {
            /* popdown menus never highlight inactive selections;
               the selection index still tracks normally */
            if (reverse && df_window_class(wnd) == POPDOWNMENU &&
                    wnd->mnu != NULL && wnd->mnu->Selections != NULL &&
                    wnd->mnu->Selections[sel].SelectionTitle != NULL &&
                    (wnd->mnu->Selections[sel].Attrib & INACTIVE))
                return;
            df_textbox_write_line(wnd, rc, sel, reverse);
        }
}

/* ----- Test for extended selections in the listbox ----- */
static void TestExtended(WINDOW wnd, PARAM p2)
{
    if (df_window_is_multiline(wnd) && !wnd->AddMode &&
            !((int) p2 & (LEFTSHIFT | RIGHTSHIFT)))    {
        if (wnd->SelectCount > 1)    {
            ClearAllSelections(wnd);
            df_msg_send(wnd, PAINT, 0, 0);
        }
    }
}

/* ----- Clear selections in the listbox ----- */
static void ClearAllSelections(WINDOW wnd)
{
    if (df_window_is_multiline(wnd) && wnd->SelectCount > 0)    {
        int sel;
        for (sel = 0; sel < wnd->wlines; sel++)
            ClearSelection(wnd, sel);
    }
}

/* ----- Invert a selection in the listbox ----- */
static void FlipSelection(WINDOW wnd, int sel)
{
    if (df_window_is_multiline(wnd))    {
        if (df_listbox_item_selected(wnd, sel))
            ClearSelection(wnd, sel);
        else
            SetSelection(wnd, sel);
    }
}

static int ExtendSelections(WINDOW wnd, int sel, int shift)
{    
    if (shift & (LEFTSHIFT | RIGHTSHIFT) &&
                        wnd->AnchorPoint != -1)    {
        int i = sel;
        int j = wnd->AnchorPoint;
        int rtn;
        if (j > i)
            df_swap(&i, &j);
        rtn = i - j;
        while (j <= i)
            SetSelection(wnd, j++);
        return rtn;
    }
    return 0;
}

static void SetSelection(WINDOW wnd, int sel)
{
    if (df_window_is_multiline(wnd) && !df_listbox_item_selected(wnd, sel))    {
        char *lp = df_window_text_line(wnd, sel);
        *lp = LISTSELECTOR;
        wnd->SelectCount++;
    }
}

static void ClearSelection(WINDOW wnd, int sel)
{
    if (df_window_is_multiline(wnd) && df_listbox_item_selected(wnd, sel))    {
        char *lp = df_window_text_line(wnd, sel);
        *lp = ' ';
        --wnd->SelectCount;
    }
}

bool df_listbox_item_selected(WINDOW wnd, int sel)
{
	if (sel != -1 && df_window_is_multiline(wnd) && sel < wnd->wlines)    {
        char *cp = df_window_text_line(wnd, sel);
        return (int)((*cp) & 255) == LISTSELECTOR;
    }
    return false;
}

static void  ChangeSelection(WINDOW wnd,int sel,int shift)
{
    if (sel != wnd->selection)    {
        if (sel != -1 && df_window_is_multiline(wnd))        {
            int sels;
            if (!wnd->AddMode)
                ClearAllSelections(wnd);
            sels = ExtendSelections(wnd, sel, shift);
            if (sels > 1)
                df_msg_send(wnd, PAINT, 0, 0);
            if (sels == 0 && !wnd->AddMode)    {
                ClearSelection(wnd, wnd->selection);
                SetSelection(wnd, sel);
                wnd->AnchorPoint = sel;
            }
        }
        WriteSelection(wnd, wnd->selection, false, NULL);
        wnd->selection = sel;
		if (sel != -1)
	        WriteSelection(wnd, sel, true, NULL);
     }
}
