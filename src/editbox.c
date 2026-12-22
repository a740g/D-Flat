/* ------------- editbox.c ------------ */
#include "dflat.h"

#define EditBufLen(wnd) (df_window_is_multiline(wnd) ? EDITLEN : ENTRYLEN)
#define SetLinePointer(wnd, ln) (wnd->CurrLine = ln)
#define Ch(c) ((c)&0x7f)
#define isWhite(c) (Ch(c)==' '||Ch(c)=='\n'||Ch(c)=='\f'||Ch(c)=='\t')
/* ---------- local prototypes ----------- */
static void SaveDeletedText(WINDOW, char *, unsigned int);
static void Forward(WINDOW);
static void Backward(WINDOW);
static void End(WINDOW);
static void Home(WINDOW);
static void Downward(WINDOW);
static void Upward(WINDOW);
static void StickEnd(WINDOW);
static void NextWord(WINDOW);
static void PrevWord(WINDOW);
static void ModTextPointers(WINDOW, int, int);
static void SetAnchor(WINDOW, int, int);
static void CollapseBlock(WINDOW, bool);
/* -------- local variables -------- */
static bool KeyBoardMarking, ButtonDown;
static bool TextMarking;
static bool VerbatimNext;   /* Ctrl+P armed: type next key verbatim */
static int ButtonX, ButtonY;
/* when nonzero, all edit boxes marked READONLY reject edits (config) */
static DF_EditBoxState edit_state;
DF_EditBoxState *df_editbox_state(void)
{
    return &edit_state;
}

/* ----------- CREATE_WINDOW Message ---------- */
static int CreateWindowMsg(WINDOW wnd)
{
    int rtn = df_window_base_wndproc(EDITBOX, wnd, CREATE_WINDOW, 0, 0);
    /* UINT_MAX = no application-imposed limit; growth is bounded
       only by available memory (df_realloc -> AllocationError) */
    wnd->MaxTextLength = UINT_MAX;
    wnd->textlen = EditBufLen(wnd);
    wnd->InsertMode = true;
    wnd->GoalCol = -1;
	if (df_window_is_multiline(wnd))
	    wnd->WordWrapMode = true;
	df_msg_send(wnd, CLEARTEXT, 0, 0);
    return rtn;
}
/* ----------- SETTEXT Message ---------- */
static int SetTextMsg(WINDOW wnd, PARAM p1)
{
    int rtn = false;
    if (strlen((char *)p1) <= wnd->MaxTextLength)	{
        rtn = df_window_base_wndproc(EDITBOX, wnd, SETTEXT, p1, 0);
	    wnd->TextChanged = false;
	    wnd->GoalCol = -1;
	}
    return rtn;
}
/* the editbox whose CLOSE_WINDOW cascade is in progress; its
   CLEARTEXT must not allocate a buffer the dying window cannot free */
static WINDOW closing_editbox;

/* ----------- CLEARTEXT Message ------------ */
static int ClearTextMsg(WINDOW wnd)
{
    int rtn = df_window_base_wndproc(EDITBOX, wnd, CLEARTEXT, 0, 0);
    unsigned blen = EditBufLen(wnd)+2;
    if (wnd != closing_editbox || wnd->text != NULL) {
        wnd->text = df_realloc(wnd->text, blen);
        /* the TEXTBOX CLEARTEXT handler zeroes textlen; for an editbox
           textlen is the buffer capacity and must be restored */
        wnd->textlen = EditBufLen(wnd);
        memset(wnd->text, 0, blen);
    }
    wnd->wlines = 0;
    wnd->CurrLine = 0;
    wnd->CurrCol = 0;
    wnd->WndRow = 0;
    wnd->wleft = 0;
    wnd->wtop = 0;
    wnd->textwidth = 0;
    wnd->GoalCol = -1;
    wnd->TextChanged = false;
    return rtn;
}
/* ----------- ADDTEXT Message ---------- */
static int AddTextMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int rtn = false;
    /* wnd->textlen is the buffer capacity, not the content length;
       compare against the actual text so MaxTextLength is honored */
    size_t curlen = wnd->text ? strlen(wnd->text) : 0;
    if (curlen+strlen((char *)p1)+1 <= wnd->MaxTextLength) {
        rtn = df_window_base_wndproc(EDITBOX, wnd, ADDTEXT, p1, p2);
        wnd->GoalCol = -1;
        if (rtn != false)    {
            if (!df_window_is_multiline(wnd))    {
                wnd->CurrLine = 0;
                wnd->CurrCol = strlen((char *)p1);
                if (wnd->CurrCol >= df_window_client_width(wnd))    {
                    wnd->wleft = wnd->CurrCol-df_window_client_width(wnd);
                    wnd->CurrCol -= wnd->wleft;
                }
                wnd->BlkEndCol = wnd->CurrCol;
                df_msg_send(wnd, KEYBOARD_CURSOR,
                                     df_window_curr_col_offset(wnd), wnd->WndRow);
            }
        }
    }
    return rtn;
}
/* ----------- GETTEXT Message ---------- */
static int GetTextMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    char *cp1 = (char *)p1;
    char *cp2 = wnd->text;
    if (cp2 != NULL)    {
        while (p2-- && *cp2 && *cp2 != '\n')
            *cp1++ = *cp2++;
        *cp1 = '\0';
        return true;
    }
    return false;
}
/* ----------- SETTEXTLENGTH Message ---------- */
static int SetTextLengthMsg(WINDOW wnd, unsigned int len)
{
    if (len < UINT_MAX)    {
        wnd->MaxTextLength = ++len;
        if (len < wnd->textlen)    {
            wnd->text=df_realloc(wnd->text, len+2);
            wnd->textlen = len;
            *((wnd->text)+len) = '\0';
            *((wnd->text)+len+1) = '\0';
            df_textbox_build_pointers(wnd);
            wnd->GoalCol = -1;
        }
        return true;
    }
    return false;
}
/* ----------- KEYBOARD_CURSOR Message ---------- */
static void KeyboardCursorMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    wnd->CurrCol = (int)p1 + wnd->wleft;
    wnd->WndRow = (int)p2;
    wnd->CurrLine = (int)p2 + wnd->wtop;
    if (wnd == df_window_state()->focus)	{
		if (df_video_char_in_view(wnd, (int)p1, (int)p2))
	        df_msg_send(NULL, SHOW_CURSOR, wnd->InsertMode, 0);
    	else
			df_msg_send(NULL, HIDE_CURSOR, 0, 0);
	}
}
/* ----------- SIZE Message ---------- */
int df_editbox_size_msg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int rtn = df_window_base_wndproc(EDITBOX, wnd, SIZE, p1, p2);
    if (df_window_curr_col_offset(wnd) > df_window_client_width(wnd)-1)
        wnd->CurrCol = df_window_client_width(wnd)-1 + wnd->wleft;
    if (wnd->WndRow > df_window_client_height(wnd)-1)    {
        wnd->WndRow = df_window_client_height(wnd)-1;
        SetLinePointer(wnd, wnd->WndRow+wnd->wtop);
    }
    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
    return rtn;
}
/* ----------- SCROLL Message ---------- */
static int ScrollMsg(WINDOW wnd, PARAM p1)
{
    int rtn = false;
    if (df_window_is_multiline(wnd))    {
        rtn = df_window_base_wndproc(EDITBOX,wnd,SCROLL,p1,0);
        if (rtn != false)    {
            if (p1)    {
                /* -------- scrolling up --------- */
                if (wnd->WndRow == 0)    {
                    wnd->CurrLine++;
                    StickEnd(wnd);
                }
                else
                    --wnd->WndRow;
            }
            else    {
                /* -------- scrolling down --------- */
                if (wnd->WndRow == df_window_client_height(wnd)-1)    {
                    if (wnd->CurrLine > 0)
                        --wnd->CurrLine;
                    StickEnd(wnd);
                }
                else
                    wnd->WndRow++;
            }
            df_msg_send(wnd,KEYBOARD_CURSOR,df_window_curr_col_offset(wnd),wnd->WndRow);
        }
    }
    return rtn;
}
/* ----------- HORIZSCROLL Message ---------- */
static int HorizScrollMsg(WINDOW wnd, PARAM p1)
{
    int rtn = false;
    char *currchar = df_window_curr_char(wnd);
    if (!(p1 &&
            wnd->CurrCol == wnd->wleft && *currchar == '\n'))  {
        rtn = df_window_base_wndproc(EDITBOX, wnd, HORIZSCROLL, p1, 0);
        if (rtn != false)    {
            if (wnd->CurrCol < wnd->wleft)
                wnd->CurrCol++;
            else if (df_window_curr_col_offset(wnd) == df_window_client_width(wnd))
                --wnd->CurrCol;
            df_msg_send(wnd,KEYBOARD_CURSOR,df_window_curr_col_offset(wnd),wnd->WndRow);
        }
    }
    return rtn;
}
/* ----------- SCROLLPAGE Message ---------- */
static int ScrollPageMsg(WINDOW wnd, PARAM p1)
{
    int rtn = false;
    if (df_window_is_multiline(wnd))    {
        if (wnd->GoalCol < 0)
            wnd->GoalCol = wnd->CurrCol;
        rtn = df_window_base_wndproc(EDITBOX, wnd, SCROLLPAGE, p1, 0);
        SetLinePointer(wnd, wnd->wtop+wnd->WndRow);
        StickEnd(wnd);
        df_msg_send(wnd, KEYBOARD_CURSOR,df_window_curr_col_offset(wnd), wnd->WndRow);
    }
    return rtn;
}
/* ----------- HORIZSCROLLPAGE Message ---------- */
static int HorizPageMsg(WINDOW wnd, PARAM p1)
{
    int rtn;
    wnd->GoalCol = -1;
    rtn = df_window_base_wndproc(EDITBOX, wnd, HORIZPAGE, p1, 0);
    if ((int) p1 == false)    {
        if (wnd->CurrCol > wnd->wleft+df_window_client_width(wnd)-1)
            wnd->CurrCol = wnd->wleft+df_window_client_width(wnd)-1;
    }
    else if (wnd->CurrCol < wnd->wleft)
        wnd->CurrCol = wnd->wleft;
    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
    return rtn;
}
/* ----- Extend the marked block to the new x,y position ---- */
static void ExtendBlock(WINDOW wnd, int x, int y)
{
    int bbl, bel;
    int ptop = df_min(wnd->BlkBegLine, wnd->BlkEndLine);
    int pbot = df_max(wnd->BlkBegLine, wnd->BlkEndLine);
    char *lp = df_window_text_line(wnd, wnd->wtop+y);
    int len = (int) (strchr(lp, '\n') - lp);
    x = df_max(0, df_min(x, len));
	y = df_max(0, y);
    wnd->BlkEndCol = df_min(len, x+wnd->wleft);
    wnd->BlkEndLine = y+wnd->wtop;
    bbl = df_min(wnd->BlkBegLine, wnd->BlkEndLine);
    bel = df_max(wnd->BlkBegLine, wnd->BlkEndLine);
    while (ptop < bbl)    {
        df_textbox_write_line(wnd, NULL, ptop, false);
        ptop++;
    }
    for (y = bbl; y <= bel; y++)
        df_textbox_write_line(wnd, NULL, y, false);
    while (pbot > bel)    {
        df_textbox_write_line(wnd, NULL, pbot, false);
        --pbot;
    }
}
/* ----------- LEFT_BUTTON Message ---------- */
static int LeftButtonMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int MouseX = (int) p1 - df_window_client_left(wnd);
    int MouseY = (int) p2 - df_window_client_top(wnd);
    RECT rc = df_rect_client(wnd);
    char *lp;
    int len;
    wnd->GoalCol = -1;
    if (KeyBoardMarking)
        return true;
    if (df_window_state()->moving || df_window_state()->sizing)
        return false;
    if (TextMarking)    {
        if (!df_rect_inside(p1, p2, rc))    {
			int x = MouseX, y = MouseY;
			int dir;
			MESSAGE msg = 0;
            if ((int)p2 == df_window_top(wnd))
				y++, dir = false, msg = SCROLL;
            else if ((int)p2 == df_window_bottom(wnd))
				--y, dir = true, msg = SCROLL;
            else if ((int)p1 == df_window_left(wnd))
				--x, dir = false, msg = HORIZSCROLL;
            else if ((int)p1 == df_window_right(wnd))
				x++, dir = true, msg = HORIZSCROLL;
			if (msg != 0)	{
                if (df_msg_send(wnd, msg, dir, 0))
                    ExtendBlock(wnd, x, y);
                df_msg_send(wnd, PAINT, 0, 0);
			}
        }
        return true;
    }
    if (!df_rect_inside(p1, p2, rc))
        return false;
    if (df_window_text_block_marked(wnd))    {
        df_window_clear_text_block(wnd);
        df_msg_send(wnd, PAINT, 0, 0);
    }
    if (wnd->wlines)    {
        if (MouseY > wnd->wlines-1)
            return true;
        lp = df_window_text_line(wnd, MouseY+wnd->wtop);
        len = (int) (strchr(lp, '\n') - lp);
        MouseX = df_min(MouseX, len);
        if (MouseX < wnd->wleft)    {
            MouseX = 0;
            df_msg_send(wnd, KEYBOARD, HOME, 0);
        }
        ButtonDown = true;
        ButtonX = MouseX;
        ButtonY = MouseY;
    }
    else
        MouseX = MouseY = 0;
    wnd->WndRow = MouseY;
    SetLinePointer(wnd, MouseY+wnd->wtop);

    if (df_window_is_multiline(wnd) ||
        (!df_window_text_block_marked(wnd)
            && MouseX+wnd->wleft < (int)strlen(wnd->text)))
        wnd->CurrCol = MouseX+wnd->wleft;
    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
    return true;
}
/* ----------- MOUSE_MOVED Message ---------- */
static int MouseMovedMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int MouseX = (int) p1 - df_window_client_left(wnd);
    int MouseY = (int) p2 - df_window_client_top(wnd);
    RECT rc = df_rect_client(wnd);
    if (!df_rect_inside(p1, p2, rc))
        return false;
    if (MouseY > wnd->wlines-1)
        return false;
    if (ButtonDown)    {
        SetAnchor(wnd, ButtonX+wnd->wleft, ButtonY+wnd->wtop);
        TextMarking = true;
		rc = df_window_rect(wnd);
        df_msg_send(NULL,MOUSE_TRAVEL,(PARAM) &rc, 0);
        ButtonDown = false;
    }
    if (TextMarking && !KeyBoardMarking &&
            !(df_window_state()->moving || df_window_state()->sizing))    {
        ExtendBlock(wnd, MouseX, MouseY);
        return true;
    }
    return false;
}
static void StopMarking(WINDOW wnd)
{
    TextMarking = false;
    if (wnd->BlkBegLine > wnd->BlkEndLine)    {
        df_swap(&wnd->BlkBegLine, &wnd->BlkEndLine);
        df_swap(&wnd->BlkBegCol, &wnd->BlkEndCol);
    }
    if (wnd->BlkBegLine == wnd->BlkEndLine &&
            wnd->BlkBegCol > wnd->BlkEndCol)
        df_swap(&wnd->BlkBegCol, &wnd->BlkEndCol);
}
/* ----------- BUTTON_RELEASED Message ---------- */
static int ButtonReleasedMsg(WINDOW wnd)
{
    ButtonDown = false;
    if (TextMarking && !(df_window_state()->moving || df_window_state()->sizing))  {
        /* release the mouse ouside the edit box */
        df_msg_send(NULL, MOUSE_TRAVEL, 0, 0);
        StopMarking(wnd);
        return true;
    }
    return false;
}
/* ---- Process text block keys for multiline text box ---- */
static void DoMultiLines(WINDOW wnd, int c, PARAM p2)
{
    if (!KeyBoardMarking)    {
        if ((int)p2 & (LEFTSHIFT | RIGHTSHIFT))    {
            switch (c)    {
                case HOME:
                case CTRL_HOME:
                case CTRL_BS:
                case PGUP:
                case CTRL_PGUP:
                case UP:
                case BS:
                case END:
                case CTRL_END:
                case PGDN:
                case CTRL_PGDN:
                case DN:
                case FWD:
                case CTRL_FWD:
                    KeyBoardMarking = TextMarking = true;
                    if (df_window_text_block_marked(wnd) &&
                            (wnd->BlkBegLine != wnd->BlkEndLine ||
                             wnd->BlkBegCol != wnd->BlkEndCol)) {
                        /* a block is already marked (e.g. by the mouse):
                           keep the endpoint away from the cursor as the
                           anchor and continue marking from the cursor,
                           like stb_textedit's prep_selection_at_cursor */
                        if (wnd->CurrLine == wnd->BlkBegLine &&
                                wnd->CurrCol == wnd->BlkBegCol) {
                            wnd->BlkBegLine = wnd->BlkEndLine;
                            wnd->BlkBegCol  = wnd->BlkEndCol;
                        }
                        wnd->BlkEndLine = wnd->CurrLine;
                        wnd->BlkEndCol  = wnd->CurrCol;
                    }
                    else
                        SetAnchor(wnd, wnd->CurrCol, wnd->CurrLine);
                    break;
                default:
                    break;
            }
        }
    }
}
/* ---------- page/scroll keys ----------- */
static int DoScrolling(WINDOW wnd, int c, PARAM p2)
{
    /* Windows-style selection collapse (as in stb_textedit): with an
       active selection, a plain navigation key first snaps the cursor
       to the selection edge in the key's direction; vertical keys
       then continue moving from that edge, while Left/Right and the
       word keys collapse without an extra step */
    if (!KeyBoardMarking && df_window_text_block_marked(wnd) &&
            (wnd->BlkBegLine != wnd->BlkEndLine ||
             wnd->BlkBegCol != wnd->BlkEndCol))    {
        switch (c)    {
            case FWD:
            case CTRL_FWD:
            case DN:
            case PGDN:
            case CTRL_PGDN:
            case CTRL_END:
            case END:
                CollapseBlock(wnd, true);
                if (c == FWD || c == CTRL_FWD)
                    return true;    /* collapse only, no move */
                break;
            case BS:
            case CTRL_BS:
            case UP:
            case PGUP:
            case CTRL_PGUP:
            case CTRL_HOME:
            case HOME:
                CollapseBlock(wnd, false);
                if (c == BS || c == CTRL_BS)
                    return true;    /* collapse only, no move */
                break;
            default:
                break;
        }
    }
    switch (c)    {
        case PGUP:
        case PGDN:
            if (df_window_is_multiline(wnd))
                df_window_base_wndproc(EDITBOX, wnd, KEYBOARD, c, p2);
            break;
        case CTRL_PGUP:
        case CTRL_PGDN:
            df_window_base_wndproc(EDITBOX, wnd, KEYBOARD, c, p2);
            break;
        case HOME:
            wnd->GoalCol = -1;
            Home(wnd);
            break;
        case END:
            wnd->GoalCol = -1;
            End(wnd);
            break;
        case CTRL_FWD:
            wnd->GoalCol = -1;
            NextWord(wnd);
            break;
        case CTRL_BS:
            wnd->GoalCol = -1;
            PrevWord(wnd);
            break;
        case CTRL_HOME:
            if (df_window_is_multiline(wnd))    {
                df_msg_send(wnd, SCROLLDOC, true, 0);
                wnd->CurrLine = 0;
                wnd->WndRow = 0;
            }
            Home(wnd);
            break;
        case CTRL_END:
			if (df_window_is_multiline(wnd) &&
					wnd->WndRow+wnd->wtop+1 < wnd->wlines
						&& wnd->wlines > 0) {
                df_msg_send(wnd, SCROLLDOC, false, 0);
                SetLinePointer(wnd, wnd->wlines-1);
                wnd->WndRow =
                    df_min(df_window_client_height(wnd)-1, wnd->wlines-1);
                Home(wnd);
            }
            End(wnd);
            break;
        case UP:
            if (df_window_is_multiline(wnd))    {
                if (wnd->GoalCol < 0)
                    wnd->GoalCol = wnd->CurrCol;
                Upward(wnd);
            }
            else
                Backward(wnd);  /* single-line: up acts as left */
            break;
        case DN:
            if (df_window_is_multiline(wnd))    {
                if (wnd->GoalCol < 0)
                    wnd->GoalCol = wnd->CurrCol;
                Downward(wnd);
            }
            else
                Forward(wnd);   /* single-line: down acts as right */
            break;
        case FWD:
            wnd->GoalCol = -1;
            Forward(wnd);
            break;
        case BS:
            wnd->GoalCol = -1;
            Backward(wnd);
            break;
        default:
            return false;
    }
    if (!KeyBoardMarking && df_window_text_block_marked(wnd))    {
        df_window_clear_text_block(wnd);
        df_msg_send(wnd, PAINT, 0, 0);
    }
    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
    return true;
}
/* -------------- Del key ---------------- */
static void DelKey(WINDOW wnd)
{
    char *currchar = df_window_curr_char(wnd);
    wnd->GoalCol = -1;
    int repaint = *currchar == '\n';
    if (df_window_text_block_marked(wnd))    {
        df_msg_send(wnd, COMMAND, ID_DELETETEXT, 0);
        df_msg_send(wnd, PAINT, 0, 0);
        return;
    }
    if (df_window_is_multiline(wnd) && *currchar == '\n' && *(currchar+1) == '\0')
        return;
    strcpy(currchar, currchar+1);
    if (repaint)    {
        df_textbox_build_pointers(wnd);
        df_msg_send(wnd, PAINT, 0, 0);
    }
    else    {
        ModTextPointers(wnd, wnd->CurrLine+1, -1);
        df_textbox_write_line(wnd, NULL, wnd->WndRow+wnd->wtop, false);
    }
    wnd->TextChanged = true;
}
/* ------------ Tab key ------------ */
static void TabKey(WINDOW wnd, PARAM p2)
{
    if (df_window_is_multiline(wnd))    {
        int insmd = wnd->InsertMode;
        do  {
            char *cc = df_window_curr_char(wnd)+1;
            if (!insmd && *cc == '\0')
                break;
            if (wnd->textlen == wnd->MaxTextLength)
                break;
            df_msg_send(wnd,KEYBOARD,insmd ? ' ' : FWD,0);
        } while (wnd->CurrCol % df_config()->Tabs);
    }
	else
	    df_msg_post(df_window_parent(wnd), KEYBOARD, '\t', p2);
}
/* ------------ Shift+Tab key ------------ */
static void ShiftTabKey(WINDOW wnd, PARAM p2)
{
    if (df_window_is_multiline(wnd))    {
        do  {
            if (df_window_curr_char(wnd) == df_window_text(wnd))
                break;
            df_msg_send(wnd,KEYBOARD,BS,0);
        } while (wnd->CurrCol % df_config()->Tabs);
    }
	else
	    df_msg_post(df_window_parent(wnd), KEYBOARD, SHIFT_HT, p2);
}
/* --------- All displayable typed keys ------------- */
static void KeyTyped(WINDOW wnd, int c)
{
    char *currchar = df_window_curr_char(wnd);
    wnd->GoalCol = -1;
    if ((c == '\0') || (c & 0x1000))
        /* ---- not recognized by editor --- */
        return;
    if (!df_window_is_multiline(wnd) && df_window_text_block_marked(wnd))    {
		df_msg_send(wnd, CLEARTEXT, 0, 0);
        currchar = df_window_curr_char(wnd);
    }
    /* ---- test typing at end of text ---- */
    if (currchar == wnd->text+wnd->MaxTextLength)    {
        /* ---- typing at the end of maximum buffer ---- */
        return;
    }
    if (*currchar == '\0')    {
        /* --- insert a newline at end of text --- */
        *currchar = '\n';
        *(currchar+1) = '\0';
        df_textbox_build_pointers(wnd);
    }
    /* --- displayable char or newline --- */
    if (c == '\n' || wnd->InsertMode || *currchar == '\n') {
        /* ------ inserting the keyed character ------ */
        if (wnd->text[wnd->textlen-1] != '\0')    {
            /* --- the current text buffer is full --- */
            if (wnd->textlen == wnd->MaxTextLength)    {
                /* --- text buffer is at maximum size --- */
                return;
            }
            /* ---- increase the text buffer size ----
               (geometric: double, with GROWLENGTH as the floor) ---- */
            wnd->textlen += df_max((unsigned int)GROWLENGTH, wnd->textlen);
            /* --- but not above the application-imposed limit --- */
            if (wnd->textlen > wnd->MaxTextLength)
                wnd->textlen = wnd->MaxTextLength;
            wnd->text = df_realloc(wnd->text, wnd->textlen+2);
            wnd->text[wnd->textlen-1] = '\0';
            currchar = df_window_curr_char(wnd);
        }
        memmove(currchar+1, currchar, strlen(currchar)+1);
        ModTextPointers(wnd, wnd->CurrLine+1, 1);
        if (df_window_is_multiline(wnd) && wnd->wlines > 1)
            wnd->textwidth = df_max(wnd->textwidth,
                (int) (df_window_text_line(wnd, wnd->CurrLine+1)-
                df_window_text_line(wnd, wnd->CurrLine)));
        else
            wnd->textwidth = df_max(wnd->textwidth,
                (int)strlen(wnd->text));
        df_textbox_write_line(wnd, NULL,
            wnd->wtop+wnd->WndRow, false);
    }
    /* ----- put the char in the buffer ----- */
    *currchar = c;
    wnd->TextChanged = true;
    if (c == '\n')    {
        wnd->wleft = 0;
        df_textbox_build_pointers(wnd);
        End(wnd);
        Forward(wnd);
        df_msg_send(wnd, PAINT, 0, 0);
        return;
    }
    /* ---------- test end of window --------- */
    if (df_window_curr_col_offset(wnd) == df_window_client_width(wnd)-1)    {
        if (!df_window_is_multiline(wnd))	{
			if (!(currchar == wnd->text+wnd->MaxTextLength-2))
            df_msg_send(wnd, HORIZSCROLL, true, 0);
		}
		else	{
			char *cp = currchar;
	        while (*cp != ' ' && cp != df_window_text_line(wnd, wnd->CurrLine))
	            --cp;
	        if (cp == df_window_text_line(wnd, wnd->CurrLine) ||
	                !wnd->WordWrapMode)
	            df_msg_send(wnd, HORIZSCROLL, true, 0);
	        else    {
	            int dif = 0;
	            if (c != ' ')    {
	                dif = (int) (currchar - cp);
	                wnd->CurrCol -= dif;
	                df_msg_send(wnd, KEYBOARD, DEL, 0);
	                --dif;
	            }
	            df_msg_send(wnd, KEYBOARD, '\n', 0);
	            currchar = df_window_curr_char(wnd);
	            wnd->CurrCol = dif;
	            if (c == ' ')
	                return;
	        }
	    }
	}
    /* ------ display the character ------ */
    df_config_set_standard(wnd);
	if (wnd->protect)
		c = '*';
    df_window_put_char(wnd, c, df_window_curr_col_offset(wnd), wnd->WndRow);
    /* ----- advance the pointers ------ */
    wnd->CurrCol++;
}

/* ------------ screen changing key strokes ------------- */
static void DoKeyStroke(WINDOW wnd, int c, PARAM p2)
{
    if (df_editbox_state()->global_readonly && df_window_test_attrib(wnd, READONLY))
        return;

    if ((unsigned int)p2 == SYSRQKEY)
        goto doNormalKey;	/* verbatim type mode: ^P + any key */

    switch (c)    {
        case RUBOUT:
			if (wnd->CurrCol == 0 && wnd->CurrLine == 0)
				break;
			df_msg_send(wnd, KEYBOARD, BS, 0);
			df_msg_send(wnd, KEYBOARD, DEL, 0);
			break;
        case DEL:
            DelKey(wnd);
            break;
        case SHIFT_HT:
            if (df_config()->Tabs <= 1)
                goto doNormalKey; /* tab-type-through mode */
            ShiftTabKey(wnd, p2);
            break;
        case '\t':
            if (df_config()->Tabs <= 1)
                goto doNormalKey; /* tab-type-through mode */
            TabKey(wnd, p2);
            break;
        case '\r':
            if (!df_window_is_multiline(wnd))    {
                df_msg_post(df_window_parent(wnd), KEYBOARD, c, p2);
                break;
            }
            c = '\n';
            /* fall through */
        default:
            doNormalKey:
            if (df_window_text_block_marked(wnd) && (c & 0x1000) == 0)    {
                /* F-keys should not zap current selection! */
                df_msg_send(wnd, COMMAND, ID_DELETETEXT, 0);
                df_msg_send(wnd, PAINT, 0, 0);
            }
            KeyTyped(wnd, c);
            break;
    }
}
/* ----------- KEYBOARD Message ---------- */
static int KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int c = (int) p1;
    if (VerbatimNext)    {
        /* Ctrl+P armed verbatim typing: consume the next key as a
           literal character regardless of its meaning or modifiers */
        VerbatimNext = false;
        DoKeyStroke(wnd, c, SYSRQKEY);
        df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
        return true;
    }
    if (c == ALT_BS)    {
        /* Alt+Bksp undo survives the move to Ctrl+Z accelerators
           (it arrives with ALTKEY set, ahead of the switch) */
        df_msg_send(wnd, COMMAND, ID_UNDO, 0);
        return true;
    }
    if (df_window_state()->moving || df_window_state()->sizing || ((int)p2 & ALTKEY))
        return false;
    switch (c)    {
        /* --- these keys get processed by lower classes --- */
        case ESC:
        case F1:
        case F2:
        case F3:
        case F4:
        case F5:
        case F6:
        case F7:
        case F8:
        case F9:
        case F10:
        case INS:
            return false;
        /* --- CUA clipboard combos, kept working alongside the
           modern Ctrl+X/C/V/Z menu accelerators --- */
        case SHIFT_INS:
            df_msg_send(wnd, COMMAND, ID_PASTE, 0);
            return true;
        case CTRL_INS:
            df_msg_send(wnd, COMMAND, ID_COPY, 0);
            return true;
        case SHIFT_DEL:
            df_msg_send(wnd, COMMAND, ID_CUT, 0);
            return true;
        case CTRL_A:
            /* select the whole text */
            {
                int last = wnd->wlines - 1;
                if (last >= 0)    {
                    char *lp = df_window_text_line(wnd, last);
                    int len = (int) strcspn(lp, "\n");
                    df_window_clear_text_block(wnd);
                    df_textbox_mark_block(wnd, 0, 0, last, len);
                    df_msg_send(wnd, PAINT, 0, 0);
                }
            }
            return true;
        /* --- these keys get processed here --- */
        case CTRL_FWD:
        case CTRL_BS:
        case CTRL_HOME:
        case CTRL_END:
        case CTRL_PGUP:
        case CTRL_PGDN:
            break;
        case CTRL_N:	/* New file */
        case CTRL_O:	/* Open file */
        case CTRL_S:	/* Save file */
        case CTRL_F:	/* Find text */
        case ALT_1: case ALT_2: case ALT_3:
        case ALT_4: case ALT_5: case ALT_6:
        case ALT_7: case ALT_8: case ALT_9:	/* goto window */
            return false; /* bounce to lower classes (for menu items) */
        /* force processing of clipboard/undo commands even when the
           real Ctrl key was not held (shift-ins/del emulation) */
        case CTRL_V:	/* PASTE */
        case CTRL_X:	/* CUT   */
        case CTRL_C:	/* COPY  */
        case CTRL_Z:	/* UNDO  */
            {
                bool tmb = TextMarking;
                if (((int)p2 & (CTRLKEY|ALTKEY|LEFTSHIFT|RIGHTSHIFT)) == 0) {
                    p2 = SYSRQKEY; /* Ctrl-... but no modifiers held:
                                      type the control char verbatim */
                    DoKeyStroke(wnd, c, p2);
                    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
                    return true;
                }
                StopMarking(wnd); /* ensure un-swapped selection ends */
                TextMarking = tmb;
                /* run the command directly so the shortcut also works
                   inside modal dialogs, which swallow bubbled keys */
                switch ((int)p1) {
                    case CTRL_V:
                        df_msg_send(wnd, COMMAND, ID_PASTE, 0);
                        break;
                    case CTRL_X:
                        df_msg_send(wnd, COMMAND, ID_CUT, 0);
                        break;
                    case CTRL_C:
                        df_msg_send(wnd, COMMAND, ID_COPY, 0);
                        break;
                    case CTRL_Z:
                        df_msg_send(wnd, COMMAND, ID_UNDO, 0);
                        break;
                }
                df_msg_send(wnd, PAINT, 0, 0);
            }
            return true;
        case CTRL_F4:	/* close */
            {
                bool tmb = TextMarking;
                if (((int)p2 & (CTRLKEY|ALTKEY|LEFTSHIFT|RIGHTSHIFT)) == 0) {
                    p2 = SYSRQKEY; /* Ctrl-... but no modifiers held:
                                      type the control char verbatim */
                    DoKeyStroke(wnd, c, p2);
                    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
                    return true;
                }
                StopMarking(wnd); /* ensure un-swapped selection ends */
                TextMarking = tmb;
            }
            return false; /* bounce back to lower classes */
        case CTRL_P:	/* fetch the next key for verbatim typing */
            df_msg_send(df_window_parent(wnd), ADDSTATUS,
                (PARAM) "^P: Press any key for verbatim insertion.", 0);
            VerbatimNext = true;
            return true;
        default:
            /* other ctrl keys get processed by lower classes, except
               unused ones which may be typed as control characters */
            if ((int)p2 & CTRLKEY)
                if (p1 > CTRL_Z) /* CTRL_A..CTRL_Z are ASCII 1..26 */
                    return false;
            /* --- all other keys get processed here --- */
            break;
    }
    DoMultiLines(wnd, c, p2);
    if (DoScrolling(wnd, c, p2))    {
        if (KeyBoardMarking)
            ExtendBlock(wnd, df_window_curr_col_offset(wnd), wnd->WndRow);
    }
    else if (!df_window_test_attrib(wnd, READONLY))    {
        DoKeyStroke(wnd, c, p2);
        df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
    }
	else if (c == '\t')
	    df_msg_post(df_window_parent(wnd), KEYBOARD, '\t', p2);
    return true;
}
/* ----------- SHIFT_CHANGED Message ---------- */
static void ShiftChangedMsg(WINDOW wnd, PARAM p1)
{
    if (!((int)p1 & (LEFTSHIFT | RIGHTSHIFT)) &&
                                   KeyBoardMarking)    {
        StopMarking(wnd);
        KeyBoardMarking = false;
    }
}
/* ----------- ID_DELETETEXT Command ---------- */
static void DeleteTextCmd(WINDOW wnd)
{
    if (df_window_text_block_marked(wnd))    {
        char *bb;
        char *be;
        unsigned int len;
        bool tmb = TextMarking;
        StopMarking(wnd); /* swap marks if begin was after end */
        TextMarking = tmb;
        bb = df_window_text_block_begin(wnd);
        be = df_window_text_block_end(wnd);
        if (bb == be)
            return;	/* empty deletion */
        if (bb >= be) {	/* marks still reversed */
            bb = df_window_text_block_end(wnd);
            be = df_window_text_block_begin(wnd);
        }
        len = (unsigned int) (be - bb);
        SaveDeletedText(wnd, bb, len);
        wnd->TextChanged = true;
        strcpy(bb, be);
        wnd->CurrLine = df_textbox_line_number(wnd, bb-wnd->BlkBegCol);
        wnd->CurrCol = wnd->BlkBegCol;
        wnd->WndRow = wnd->BlkBegLine - wnd->wtop;
        if (wnd->WndRow < 0)    {
            wnd->wtop = wnd->BlkBegLine;
            wnd->WndRow = 0;
        }
        df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
        df_window_clear_text_block(wnd);
        df_textbox_build_pointers(wnd);
    }
}
/* ----------- ID_CLEAR Command ---------- */
static void ClearCmd(WINDOW wnd)
{
    if (df_window_text_block_marked(wnd))    {
        char *bb;
        char *be;
        unsigned int len;
        bool tmb = TextMarking;
        StopMarking(wnd); /* swap marks if begin was after end */
        TextMarking = tmb;
        bb = df_window_text_block_begin(wnd);
        be = df_window_text_block_end(wnd);
        if (bb == be)
            return;	/* empty deletion */
        if (bb >= be) {	/* marks still reversed */
            bb = df_window_text_block_end(wnd);
            be = df_window_text_block_begin(wnd);
        }
        len = (unsigned int) (be - bb);
        SaveDeletedText(wnd, bb, len);
        wnd->CurrLine = df_textbox_line_number(wnd, bb);
        wnd->CurrCol = wnd->BlkBegCol;
        wnd->WndRow = wnd->BlkBegLine - wnd->wtop;
        if (wnd->WndRow < 0)    {
            wnd->WndRow = 0;
            wnd->wtop = wnd->BlkBegLine;
        }
        /* ------ change all text lines in block to \n ----- */
        while (bb < be)    {
            char *cp = strchr(bb, '\n');
            if (cp > be)
                cp = be;
            strcpy(bb, cp);
            be -= (int) (cp - bb);
            bb++;
        }
        df_window_clear_text_block(wnd);
        df_textbox_build_pointers(wnd);
        df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
        wnd->TextChanged = true;
    }
}
/* ----------- ID_UNDO Command ---------- */
static void UndoCmd(WINDOW wnd)
{
    if (wnd->DeletedText != NULL)    {
        df_clipboard_paste_text(wnd, wnd->DeletedText, wnd->DeletedLength);
        free(wnd->DeletedText);
        wnd->DeletedText = NULL;
        wnd->DeletedLength = 0;
        df_msg_send(wnd, PAINT, 0, 0);
    }
}
/* ----------- ID_PARAGRAPH Command ---------- */
static void ParagraphCmd(WINDOW wnd)
{
    int bc, fl;
    char *bl, *bbl, *bel, *bb;

    df_window_clear_text_block(wnd);
    /* ---- forming paragraph from cursor position --- */
    fl = wnd->wtop + wnd->WndRow;
    bbl = bel = bl = df_window_text_line(wnd, wnd->CurrLine);
    if ((bc = wnd->CurrCol) >= df_window_client_width(wnd))
        bc = 0;
    Home(wnd);
    /* ---- locate the end of the paragraph ---- */
    while (*bel)    {
        int blank = true;
        char *bll = bel;
        /* --- blank line marks end of paragraph --- */
        while (*bel && *bel != '\n')    {
            if (*bel != ' ')
                blank = false;
            bel++;
        }
        if (blank)    {
            bel = bll;
            break;
        }
        if (*bel)
            bel++;
    }
    if (bel == bbl)    {
        df_msg_send(wnd, KEYBOARD, DN, 0);
        return;
    }
    if (*bel == '\0')
        --bel;
    if (*bel == '\n')
        --bel;
    /* --- change all newlines in block to spaces --- */
    while (df_window_curr_char(wnd) < bel)    {
        if (*df_window_curr_char(wnd) == '\n')    {
            *df_window_curr_char(wnd) = ' ';
            wnd->CurrLine++;
            wnd->CurrCol = 0;
        }
        else
            wnd->CurrCol++;
    }
    /* ---- insert newlines at new margin boundaries ---- */
    bb = bbl;
    while (bbl < bel)    {
        bbl++;
        if ((int)(bbl - bb) == df_window_client_width(wnd)-1)    {
            while (*bbl != ' ' && bbl > bb)
                --bbl;
            if (*bbl != ' ')    {
                bbl = strchr(bbl, ' ');
                if (bbl == NULL || bbl >= bel)
                    break;
            }
            *bbl = '\n';
            bb = bbl+1;
        }
    }
    df_textbox_build_pointers(wnd);
    /* --- put cursor back at beginning --- */
    wnd->CurrLine = df_textbox_line_number(wnd, bl);
    wnd->CurrCol = bc;
    if (fl < wnd->wtop)
        wnd->wtop = fl;
    wnd->WndRow = fl - wnd->wtop;
    df_msg_send(wnd, PAINT, 0, 0);
    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
    wnd->TextChanged = true;
    df_textbox_build_pointers(wnd);
}
/* ----------- COMMAND Message ---------- */
static int CommandMsg(WINDOW wnd, PARAM p1)
{
    if (df_editbox_state()->global_readonly && df_window_test_attrib(wnd, READONLY)) {
        switch ((int)p1) {
            case ID_REPLACE:
            case ID_CUT:
            case ID_PASTE:
            case ID_DELETETEXT:
            case ID_CLEAR:
            case ID_PARAGRAPH:
            case ID_UPCASE:
            case ID_DOWNCASE:
                return true;	/* consume event */
        }
    }

    wnd->GoalCol = -1;
    switch ((int)p1)    {
		case ID_SEARCH:
			df_search_text(wnd);
			return true;
		case ID_REPLACE:
			df_search_replace(wnd);
			return true;
		case ID_SEARCHNEXT:
			df_search_next(wnd);
			return true;
		case ID_CUT:
			df_clipboard_copy(wnd);
			df_msg_send(wnd, COMMAND, ID_DELETETEXT, 0);
			df_msg_send(wnd, PAINT, 0, 0);
			return true;
		case ID_COPY:
			df_clipboard_copy(wnd);
			df_window_clear_text_block(wnd);
			df_msg_send(wnd, PAINT, 0, 0);
			return true;
		case ID_PASTE:
			df_clipboard_paste(wnd);
			df_msg_send(wnd, PAINT, 0, 0);
			return true;
        case ID_DELETETEXT:
            DeleteTextCmd(wnd);
			df_msg_send(wnd, PAINT, 0, 0);
            return true;
        case ID_CLEAR:
            ClearCmd(wnd);
			df_msg_send(wnd, PAINT, 0, 0);
            return true;
        case ID_UNDO:
            UndoCmd(wnd);
			df_msg_send(wnd, PAINT, 0, 0);
            return true;
        case ID_PARAGRAPH:
            ParagraphCmd(wnd);
			df_msg_send(wnd, PAINT, 0, 0);
            return true;
        case ID_UPCASE:
            df_editbox_upcase_marked(wnd);
            wnd->TextChanged = true;
            df_window_clear_text_block(wnd);
            df_msg_send(wnd, PAINT, 0, 0);
            return true;
        case ID_DOWNCASE:
            df_editbox_downcase_marked(wnd);
            wnd->TextChanged = true;
            df_window_clear_text_block(wnd);
            df_msg_send(wnd, PAINT, 0, 0);
            return true;
        case ID_WORDCOUNT:
            {
                unsigned bytes, words, lines;
                char statsline[50];
                statsline[0] = 0;
                df_editbox_stats_for_marked(wnd, &bytes, &words, &lines);
                df_window_clear_text_block(wnd);
                df_msg_send(wnd, PAINT, 0, 0);
                sprintf(statsline," %u lines, %u words, %u bytes ",
                    lines, words, bytes);
	        df_msg_send(df_window_parent(wnd), ADDSTATUS,
	            (PARAM) statsline, 0);
	    }
            return true;
        default:
            break;
    }
    return false;
}
/* ---------- CLOSE_WINDOW Message ----------- */
static int CloseWindowMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
	int rtn;
    WINDOW prev_closing = closing_editbox;
    df_msg_send(NULL, HIDE_CURSOR, 0, 0);
    if (wnd->DeletedText != NULL)
        free(wnd->DeletedText);
    /* free text before BaseWndProc: the base close frees wnd itself,
       so wnd->text cannot be touched afterwards. Clearing it also
       stops the cascade's CLEARTEXT from allocating a buffer that
       would leak with the window. */
    if (wnd->text != NULL) {
        free(wnd->text);
        wnd->text = NULL;
    }
    closing_editbox = wnd;
    rtn = df_window_base_wndproc(EDITBOX, wnd, CLOSE_WINDOW, p1, p2);
    closing_editbox = prev_closing;
    return rtn;
}
/* ------- Window processing module for EDITBOX class ------ */
int df_editbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    int rtn;
    switch (msg)    {
        case CREATE_WINDOW:
            return CreateWindowMsg(wnd);
        case ADDTEXT:
            return AddTextMsg(wnd, p1, p2);
        case SETTEXT:
            return SetTextMsg(wnd, p1);
        case CLEARTEXT:
			return ClearTextMsg(wnd);
        case GETTEXT:
            return GetTextMsg(wnd, p1, p2);
        case SETTEXTLENGTH:
            return SetTextLengthMsg(wnd, (unsigned) p1);
        case KEYBOARD_CURSOR:
            KeyboardCursorMsg(wnd, p1, p2);
			return true;
        case SETFOCUS:
			if (!(int)p1)
				df_msg_send(NULL, HIDE_CURSOR, 0, 0);
            /* fall through */
        case PAINT:
        case MOVE:
            rtn = df_window_base_wndproc(EDITBOX, wnd, msg, p1, p2);
            df_msg_send(wnd,KEYBOARD_CURSOR,df_window_curr_col_offset(wnd),wnd->WndRow);
            return rtn;
        case SIZE:
            return df_editbox_size_msg(wnd, p1, p2);
        case SCROLL:
            return ScrollMsg(wnd, p1);
        case HORIZSCROLL:
            return HorizScrollMsg(wnd, p1);
        case SCROLLPAGE:
            return ScrollPageMsg(wnd, p1);
        case HORIZPAGE:
            return HorizPageMsg(wnd, p1);
        case LEFT_BUTTON:
            if (LeftButtonMsg(wnd, p1, p2))
                return true;
            break;
        case MOUSE_MOVED:
            if (MouseMovedMsg(wnd, p1, p2))
                return true;
            break;
        case BUTTON_RELEASED:
            if (ButtonReleasedMsg(wnd))
                return true;
            break;
        case KEYBOARD:
            if (KeyboardMsg(wnd, p1, p2))
                return true;
            break;
        case SHIFT_CHANGED:
            ShiftChangedMsg(wnd, p1);
            break;
        case COMMAND:
            if (CommandMsg(wnd, p1))
                return true;
            break;
        case CLOSE_WINDOW:
            return CloseWindowMsg(wnd, p1, p2);
        default:
            break;
    }
    return df_window_base_wndproc(EDITBOX, wnd, msg, p1, p2);
}
/* ------ save deleted text for the Undo command ------ */
static void SaveDeletedText(WINDOW wnd, char *bbl, unsigned int len)
{
    wnd->DeletedLength = len;
    wnd->DeletedText=df_realloc(wnd->DeletedText,len);
    memmove(wnd->DeletedText, bbl, len);
}
/* ---- cursor right key: right one character position ---- */
static void Forward(WINDOW wnd)
{
    char *cc = df_window_curr_char(wnd)+1;
    wnd->GoalCol = -1;
    if (*df_window_curr_char(wnd) == '\0')
        return;
    if (*df_window_curr_char(wnd) == '\n')    {
        if (*cc != '\0') {
            Home(wnd);
            Downward(wnd);
        }
    }
    else    {
        wnd->CurrCol++;
        if (df_window_curr_col_offset(wnd) == df_window_client_width(wnd))
            df_msg_send(wnd, HORIZSCROLL, true, 0);
    }
}
/* ----- stick the moving cursor to the end of the line ---- */
static void StickEnd(WINDOW wnd)
{
    char *cp = df_window_text_line(wnd, wnd->CurrLine);
    char *cp1 = strchr(cp, '\n');
    int len = cp1 ? (int) (cp1 - cp) : 0;
    int goal = wnd->GoalCol >= 0 ? wnd->GoalCol : wnd->CurrCol;
    wnd->CurrCol = df_min(len, goal);
    if (wnd->wleft > wnd->CurrCol)    {
        wnd->wleft = df_max(0, wnd->CurrCol - 4);
        df_msg_send(wnd, PAINT, 0, 0);
    }
    else if (wnd->CurrCol-wnd->wleft >= df_window_client_width(wnd))    {
        wnd->wleft = wnd->CurrCol - (df_window_client_width(wnd)-1);
        df_msg_send(wnd, PAINT, 0, 0);
    }
}
/* --------- cursor down key: down one line --------- */
static void Downward(WINDOW wnd)
{
    if (df_window_is_multiline(wnd) &&
            wnd->WndRow+wnd->wtop+1 < wnd->wlines)  {
        wnd->CurrLine++;
        if (wnd->WndRow == df_window_client_height(wnd)-1)
			df_msg_send(wnd, SCROLL, true, 0);
        wnd->WndRow++;
        StickEnd(wnd);
    }
}
/* -------- cursor up key: up one line ------------ */
static void Upward(WINDOW wnd)
{
    if (df_window_is_multiline(wnd) && wnd->CurrLine != 0)    {
        --wnd->CurrLine;
        if (wnd->WndRow == 0)
			df_msg_send(wnd, SCROLL, false, 0);
        --wnd->WndRow;
        StickEnd(wnd);
    }
}
/* ---- cursor left key: left one character position ---- */
static void Backward(WINDOW wnd)
{
    wnd->GoalCol = -1;
    if (wnd->CurrCol)    {
        --wnd->CurrCol;
        if (wnd->CurrCol < wnd->wleft)
            df_msg_send(wnd, HORIZSCROLL, false, 0);
    }
    else if (df_window_is_multiline(wnd) && wnd->CurrLine != 0)    {
        Upward(wnd);
        End(wnd);
    }
}
/* -------- End key: to end of line ------- */
static void End(WINDOW wnd)
{
    wnd->GoalCol = -1;
    while (*df_window_curr_char(wnd) && *df_window_curr_char(wnd) != '\n')
        ++wnd->CurrCol;
    if (df_window_curr_col_offset(wnd) >= df_window_client_width(wnd))    {
        wnd->wleft = wnd->CurrCol - (df_window_client_width(wnd)-1);
        df_msg_send(wnd, PAINT, 0, 0);
    }
}
/* -------- Home key: to beginning of line ------- */
static void Home(WINDOW wnd)
{
    wnd->GoalCol = -1;
    wnd->CurrCol = 0;
    if (wnd->wleft != 0)    {
        wnd->wleft = 0;
        df_msg_send(wnd, PAINT, 0, 0);
    }
}
/* -- Ctrl+cursor right key: to beginning of next word -- */
static void NextWord(WINDOW wnd)
{
    int savetop = wnd->wtop;
    int saveleft = wnd->wleft;
    df_window_clear_visible(wnd);
    while (!isWhite(*df_window_curr_char(wnd)))    {
        char *cc = df_window_curr_char(wnd)+1;
        if (*cc == '\0')
            break;
        Forward(wnd);
    }
    while (isWhite(*df_window_curr_char(wnd)))    {
        char *cc = df_window_curr_char(wnd)+1;
        if (*cc == '\0')
            break;
        Forward(wnd);
    }
    df_window_set_visible(wnd);
    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
    if (wnd->wtop != savetop || wnd->wleft != saveleft)
        df_msg_send(wnd, PAINT, 0, 0);
}
/* -- Ctrl+cursor left key: to beginning of previous word -- */
static void PrevWord(WINDOW wnd)
{
    int savetop = wnd->wtop;
    int saveleft = wnd->wleft;
    df_window_clear_visible(wnd);
    Backward(wnd);
    while (isWhite(*df_window_curr_char(wnd)))    {
        if (wnd->CurrLine == 0 && wnd->CurrCol == 0)
            break;
        Backward(wnd);
    }
    while (wnd->CurrCol != 0 && !isWhite(*df_window_curr_char(wnd)))
        Backward(wnd);
    if (isWhite(*df_window_curr_char(wnd)))
        Forward(wnd);
    df_window_set_visible(wnd);
    if (wnd->wleft != saveleft)
        if (wnd->CurrCol >= saveleft)
            if (wnd->CurrCol - saveleft < df_window_client_width(wnd))
                wnd->wleft = saveleft;
    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
    if (wnd->wtop != savetop || wnd->wleft != saveleft)
        df_msg_send(wnd, PAINT, 0, 0);
}
/* ----- modify text pointers from a specified position
                by a specified plus or minus amount ----- */
static void ModTextPointers(WINDOW wnd, int lineno, int var)
{
    while (lineno < wnd->wlines)
        *((wnd->TextPointers) + lineno++) += var;
}
/* ---- collapse a marked block to one endpoint and leave the
   cursor there (Windows/stb_textedit selection semantics) ---- */
static void CollapseBlock(WINDOW wnd, bool toEnd)
{
    int bl = wnd->BlkBegLine, bc = wnd->BlkBegCol;
    int el = wnd->BlkEndLine, ec = wnd->BlkEndCol;
    /* order the endpoints so bl/bc is the earlier position */
    if (el < bl || (el == bl && ec < bc)) {
        int tl = bl; bl = el; el = tl;
        int tc = bc; bc = ec; ec = tc;
    }
    if (toEnd) {
        bl = el;
        bc = ec;
    }
    wnd->CurrLine = bl;
    wnd->CurrCol  = bc;
    wnd->GoalCol  = -1;
    /* keep the cursor inside the visible window */
    if (bl < wnd->wtop)    {
        wnd->wtop = bl;
        wnd->WndRow = 0;
    }
    else    {
        wnd->WndRow = bl - wnd->wtop;
        if (wnd->WndRow >= df_window_client_height(wnd) && df_window_client_height(wnd) > 0) {
            wnd->wtop = bl - df_window_client_height(wnd) + 1;
            wnd->WndRow = df_window_client_height(wnd)-1;
        }
    }
    /* keep the cursor column inside the horizontal window */
    if (bc < wnd->wleft)
        wnd->wleft = bc;
    else if (bc - wnd->wleft >= df_window_client_width(wnd))
        wnd->wleft = bc - df_window_client_width(wnd) + 1;
    df_window_clear_text_block(wnd);
    df_msg_send(wnd, PAINT, 0, 0);
    df_msg_send(wnd, KEYBOARD_CURSOR, df_window_curr_col_offset(wnd), wnd->WndRow);
}
/* ----- set anchor point for marking text block ----- */
static void SetAnchor(WINDOW wnd, int mx, int my)
{
    df_window_clear_text_block(wnd);
    wnd->GoalCol = -1;
    /* ------ set the anchor ------ */
    wnd->BlkBegLine = wnd->BlkEndLine = my;
    wnd->BlkBegCol = wnd->BlkEndCol = mx;
    df_msg_send(wnd, PAINT, 0, 0);
}

/* In-place text block case conversion and statistics (port of the
   upstream 0.7d additions; toupper/tolower/isspace via ctype.h) */
void df_editbox_upcase_marked(WINDOW wnd)
{
    if (df_window_text_block_marked(wnd))    {
        char *bb = df_window_text_block_begin(wnd);
        char *be = df_window_text_block_end(wnd);
        if (bb >= be) {
            bb = df_window_text_block_end(wnd);
            be = df_window_text_block_begin(wnd);
        }
        while (bb < be) {
           bb[0] = toupper((unsigned char)bb[0]);
           bb++;
        }
    }
}

void df_editbox_downcase_marked(WINDOW wnd)
{
    if (df_window_text_block_marked(wnd))    {
        char *bb = df_window_text_block_begin(wnd);
        char *be = df_window_text_block_end(wnd);
        if (bb >= be) {
            bb = df_window_text_block_end(wnd);
            be = df_window_text_block_begin(wnd);
        }
        while (bb < be) {
           bb[0] = tolower((unsigned char)bb[0]);
           bb++;
        }
    }
}

void df_editbox_stats_for_marked(WINDOW wnd, unsigned *bytes, unsigned *words, unsigned *lines)
{
    bytes[0] = words[0] = lines[0] = 0;
    if (df_window_text_block_marked(wnd))    {
    	int inWord = 0;
        char *bb = df_window_text_block_begin(wnd);
        char *be = df_window_text_block_end(wnd);
        if (bb >= be) {
            bb = df_window_text_block_end(wnd);
            be = df_window_text_block_begin(wnd);
        }
        while (bb < be) {
           char c = bb[0];
           if (c == '\n') lines[0]++;
           if (isspace((unsigned char)c)) {
           	if (inWord) words[0]++;
           	inWord = 0;
           } else {
           	inWord = 1;
           }
           bytes[0]++;
           bb++;
        }
        if (inWord) words[0]++;
    }
}
