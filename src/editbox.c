/* ------------- editbox.c ------------ */
#include "dflat.h"

#define EditBufLen(wnd) (isMultiLine(wnd) ? EDITLEN : ENTRYLEN)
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
int EditorGlobalReadOnly = 0;

/* ----------- CREATE_WINDOW Message ---------- */
static int CreateWindowMsg(WINDOW wnd)
{
    int rtn = BaseWndProc(EDITBOX, wnd, CREATE_WINDOW, 0, 0);
    /* UINT_MAX = no application-imposed limit; growth is bounded
       only by available memory (DFrealloc -> AllocationError) */
    wnd->MaxTextLength = UINT_MAX;
    wnd->textlen = EditBufLen(wnd);
    wnd->InsertMode = true;
    wnd->GoalCol = -1;
	if (isMultiLine(wnd))
	    wnd->WordWrapMode = true;
	SendMessage(wnd, CLEARTEXT, 0, 0);
    return rtn;
}
/* ----------- SETTEXT Message ---------- */
static int SetTextMsg(WINDOW wnd, PARAM p1)
{
    int rtn = false;
    if (strlen((char *)p1) <= wnd->MaxTextLength)	{
        rtn = BaseWndProc(EDITBOX, wnd, SETTEXT, p1, 0);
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
    int rtn = BaseWndProc(EDITBOX, wnd, CLEARTEXT, 0, 0);
    unsigned blen = EditBufLen(wnd)+2;
    if (wnd != closing_editbox || wnd->text != NULL) {
        wnd->text = DFrealloc(wnd->text, blen);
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
        rtn = BaseWndProc(EDITBOX, wnd, ADDTEXT, p1, p2);
        wnd->GoalCol = -1;
        if (rtn != false)    {
            if (!isMultiLine(wnd))    {
                wnd->CurrLine = 0;
                wnd->CurrCol = strlen((char *)p1);
                if (wnd->CurrCol >= ClientWidth(wnd))    {
                    wnd->wleft = wnd->CurrCol-ClientWidth(wnd);
                    wnd->CurrCol -= wnd->wleft;
                }
                wnd->BlkEndCol = wnd->CurrCol;
                SendMessage(wnd, KEYBOARD_CURSOR,
                                     WndCol, wnd->WndRow);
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
            wnd->text=DFrealloc(wnd->text, len+2);
            wnd->textlen = len;
            *((wnd->text)+len) = '\0';
            *((wnd->text)+len+1) = '\0';
            BuildTextPointers(wnd);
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
    if (wnd == inFocus)	{
		if (CharInView(wnd, (int)p1, (int)p2))
	        SendMessage(NULL, SHOW_CURSOR, wnd->InsertMode, 0);
    	else
			SendMessage(NULL, HIDE_CURSOR, 0, 0);
	}
}
/* ----------- SIZE Message ---------- */
int SizeMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int rtn = BaseWndProc(EDITBOX, wnd, SIZE, p1, p2);
    if (WndCol > ClientWidth(wnd)-1)
        wnd->CurrCol = ClientWidth(wnd)-1 + wnd->wleft;
    if (wnd->WndRow > ClientHeight(wnd)-1)    {
        wnd->WndRow = ClientHeight(wnd)-1;
        SetLinePointer(wnd, wnd->WndRow+wnd->wtop);
    }
    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
    return rtn;
}
/* ----------- SCROLL Message ---------- */
static int ScrollMsg(WINDOW wnd, PARAM p1)
{
    int rtn = false;
    if (isMultiLine(wnd))    {
        rtn = BaseWndProc(EDITBOX,wnd,SCROLL,p1,0);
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
                if (wnd->WndRow == ClientHeight(wnd)-1)    {
                    if (wnd->CurrLine > 0)
                        --wnd->CurrLine;
                    StickEnd(wnd);
                }
                else
                    wnd->WndRow++;
            }
            SendMessage(wnd,KEYBOARD_CURSOR,WndCol,wnd->WndRow);
        }
    }
    return rtn;
}
/* ----------- HORIZSCROLL Message ---------- */
static int HorizScrollMsg(WINDOW wnd, PARAM p1)
{
    int rtn = false;
    char *currchar = CurrChar;
    if (!(p1 &&
            wnd->CurrCol == wnd->wleft && *currchar == '\n'))  {
        rtn = BaseWndProc(EDITBOX, wnd, HORIZSCROLL, p1, 0);
        if (rtn != false)    {
            if (wnd->CurrCol < wnd->wleft)
                wnd->CurrCol++;
            else if (WndCol == ClientWidth(wnd))
                --wnd->CurrCol;
            SendMessage(wnd,KEYBOARD_CURSOR,WndCol,wnd->WndRow);
        }
    }
    return rtn;
}
/* ----------- SCROLLPAGE Message ---------- */
static int ScrollPageMsg(WINDOW wnd, PARAM p1)
{
    int rtn = false;
    if (isMultiLine(wnd))    {
        if (wnd->GoalCol < 0)
            wnd->GoalCol = wnd->CurrCol;
        rtn = BaseWndProc(EDITBOX, wnd, SCROLLPAGE, p1, 0);
        SetLinePointer(wnd, wnd->wtop+wnd->WndRow);
        StickEnd(wnd);
        SendMessage(wnd, KEYBOARD_CURSOR,WndCol, wnd->WndRow);
    }
    return rtn;
}
/* ----------- HORIZSCROLLPAGE Message ---------- */
static int HorizPageMsg(WINDOW wnd, PARAM p1)
{
    int rtn;
    wnd->GoalCol = -1;
    rtn = BaseWndProc(EDITBOX, wnd, HORIZPAGE, p1, 0);
    if ((int) p1 == false)    {
        if (wnd->CurrCol > wnd->wleft+ClientWidth(wnd)-1)
            wnd->CurrCol = wnd->wleft+ClientWidth(wnd)-1;
    }
    else if (wnd->CurrCol < wnd->wleft)
        wnd->CurrCol = wnd->wleft;
    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
    return rtn;
}
/* ----- Extend the marked block to the new x,y position ---- */
static void ExtendBlock(WINDOW wnd, int x, int y)
{
    int bbl, bel;
    int ptop = min(wnd->BlkBegLine, wnd->BlkEndLine);
    int pbot = max(wnd->BlkBegLine, wnd->BlkEndLine);
    char *lp = TextLine(wnd, wnd->wtop+y);
    int len = (int) (strchr(lp, '\n') - lp);
    x = max(0, min(x, len));
	y = max(0, y);
    wnd->BlkEndCol = min(len, x+wnd->wleft);
    wnd->BlkEndLine = y+wnd->wtop;
    bbl = min(wnd->BlkBegLine, wnd->BlkEndLine);
    bel = max(wnd->BlkBegLine, wnd->BlkEndLine);
    while (ptop < bbl)    {
        WriteTextLine(wnd, NULL, ptop, false);
        ptop++;
    }
    for (y = bbl; y <= bel; y++)
        WriteTextLine(wnd, NULL, y, false);
    while (pbot > bel)    {
        WriteTextLine(wnd, NULL, pbot, false);
        --pbot;
    }
}
/* ----------- LEFT_BUTTON Message ---------- */
static int LeftButtonMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int MouseX = (int) p1 - GetClientLeft(wnd);
    int MouseY = (int) p2 - GetClientTop(wnd);
    RECT rc = ClientRect(wnd);
    char *lp;
    int len;
    wnd->GoalCol = -1;
    if (KeyBoardMarking)
        return true;
    if (WindowMoving || WindowSizing)
        return false;
    if (TextMarking)    {
        if (!InsideRect(p1, p2, rc))    {
			int x = MouseX, y = MouseY;
			int dir;
			MESSAGE msg = 0;
            if ((int)p2 == GetTop(wnd))
				y++, dir = false, msg = SCROLL;
            else if ((int)p2 == GetBottom(wnd))
				--y, dir = true, msg = SCROLL;
            else if ((int)p1 == GetLeft(wnd))
				--x, dir = false, msg = HORIZSCROLL;
            else if ((int)p1 == GetRight(wnd))
				x++, dir = true, msg = HORIZSCROLL;
			if (msg != 0)	{
                if (SendMessage(wnd, msg, dir, 0))
                    ExtendBlock(wnd, x, y);
                SendMessage(wnd, PAINT, 0, 0);
			}
        }
        return true;
    }
    if (!InsideRect(p1, p2, rc))
        return false;
    if (TextBlockMarked(wnd))    {
        ClearTextBlock(wnd);
        SendMessage(wnd, PAINT, 0, 0);
    }
    if (wnd->wlines)    {
        if (MouseY > wnd->wlines-1)
            return true;
        lp = TextLine(wnd, MouseY+wnd->wtop);
        len = (int) (strchr(lp, '\n') - lp);
        MouseX = min(MouseX, len);
        if (MouseX < wnd->wleft)    {
            MouseX = 0;
            SendMessage(wnd, KEYBOARD, HOME, 0);
        }
        ButtonDown = true;
        ButtonX = MouseX;
        ButtonY = MouseY;
    }
    else
        MouseX = MouseY = 0;
    wnd->WndRow = MouseY;
    SetLinePointer(wnd, MouseY+wnd->wtop);

    if (isMultiLine(wnd) ||
        (!TextBlockMarked(wnd)
            && MouseX+wnd->wleft < (int)strlen(wnd->text)))
        wnd->CurrCol = MouseX+wnd->wleft;
    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
    return true;
}
/* ----------- MOUSE_MOVED Message ---------- */
static int MouseMovedMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int MouseX = (int) p1 - GetClientLeft(wnd);
    int MouseY = (int) p2 - GetClientTop(wnd);
    RECT rc = ClientRect(wnd);
    if (!InsideRect(p1, p2, rc))
        return false;
    if (MouseY > wnd->wlines-1)
        return false;
    if (ButtonDown)    {
        SetAnchor(wnd, ButtonX+wnd->wleft, ButtonY+wnd->wtop);
        TextMarking = true;
		rc = WindowRect(wnd);
        SendMessage(NULL,MOUSE_TRAVEL,(PARAM) &rc, 0);
        ButtonDown = false;
    }
    if (TextMarking && !KeyBoardMarking &&
            !(WindowMoving || WindowSizing))    {
        ExtendBlock(wnd, MouseX, MouseY);
        return true;
    }
    return false;
}
static void StopMarking(WINDOW wnd)
{
    TextMarking = false;
    if (wnd->BlkBegLine > wnd->BlkEndLine)    {
        swap(wnd->BlkBegLine, wnd->BlkEndLine);
        swap(wnd->BlkBegCol, wnd->BlkEndCol);
    }
    if (wnd->BlkBegLine == wnd->BlkEndLine &&
            wnd->BlkBegCol > wnd->BlkEndCol)
        swap(wnd->BlkBegCol, wnd->BlkEndCol);
}
/* ----------- BUTTON_RELEASED Message ---------- */
static int ButtonReleasedMsg(WINDOW wnd)
{
    ButtonDown = false;
    if (TextMarking && !(WindowMoving || WindowSizing))  {
        /* release the mouse ouside the edit box */
        SendMessage(NULL, MOUSE_TRAVEL, 0, 0);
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
                    if (TextBlockMarked(wnd) &&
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
    if (!KeyBoardMarking && TextBlockMarked(wnd) &&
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
            if (isMultiLine(wnd))
                BaseWndProc(EDITBOX, wnd, KEYBOARD, c, p2);
            break;
        case CTRL_PGUP:
        case CTRL_PGDN:
            BaseWndProc(EDITBOX, wnd, KEYBOARD, c, p2);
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
            if (isMultiLine(wnd))    {
                SendMessage(wnd, SCROLLDOC, true, 0);
                wnd->CurrLine = 0;
                wnd->WndRow = 0;
            }
            Home(wnd);
            break;
        case CTRL_END:
			if (isMultiLine(wnd) &&
					wnd->WndRow+wnd->wtop+1 < wnd->wlines
						&& wnd->wlines > 0) {
                SendMessage(wnd, SCROLLDOC, false, 0);
                SetLinePointer(wnd, wnd->wlines-1);
                wnd->WndRow =
                    min(ClientHeight(wnd)-1, wnd->wlines-1);
                Home(wnd);
            }
            End(wnd);
            break;
        case UP:
            if (isMultiLine(wnd))    {
                if (wnd->GoalCol < 0)
                    wnd->GoalCol = wnd->CurrCol;
                Upward(wnd);
            }
            else
                Backward(wnd);  /* single-line: up acts as left */
            break;
        case DN:
            if (isMultiLine(wnd))    {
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
    if (!KeyBoardMarking && TextBlockMarked(wnd))    {
        ClearTextBlock(wnd);
        SendMessage(wnd, PAINT, 0, 0);
    }
    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
    return true;
}
/* -------------- Del key ---------------- */
static void DelKey(WINDOW wnd)
{
    char *currchar = CurrChar;
    wnd->GoalCol = -1;
    int repaint = *currchar == '\n';
    if (TextBlockMarked(wnd))    {
        SendMessage(wnd, COMMAND, ID_DELETETEXT, 0);
        SendMessage(wnd, PAINT, 0, 0);
        return;
    }
    if (isMultiLine(wnd) && *currchar == '\n' && *(currchar+1) == '\0')
        return;
    strcpy(currchar, currchar+1);
    if (repaint)    {
        BuildTextPointers(wnd);
        SendMessage(wnd, PAINT, 0, 0);
    }
    else    {
        ModTextPointers(wnd, wnd->CurrLine+1, -1);
        WriteTextLine(wnd, NULL, wnd->WndRow+wnd->wtop, false);
    }
    wnd->TextChanged = true;
}
/* ------------ Tab key ------------ */
static void TabKey(WINDOW wnd, PARAM p2)
{
    if (isMultiLine(wnd))    {
        int insmd = wnd->InsertMode;
        do  {
            char *cc = CurrChar+1;
            if (!insmd && *cc == '\0')
                break;
            if (wnd->textlen == wnd->MaxTextLength)
                break;
            SendMessage(wnd,KEYBOARD,insmd ? ' ' : FWD,0);
        } while (wnd->CurrCol % cfg.Tabs);
    }
	else
	    PostMessage(GetParent(wnd), KEYBOARD, '\t', p2);
}
/* ------------ Shift+Tab key ------------ */
static void ShiftTabKey(WINDOW wnd, PARAM p2)
{
    if (isMultiLine(wnd))    {
        do  {
            if (CurrChar == GetText(wnd))
                break;
            SendMessage(wnd,KEYBOARD,BS,0);
        } while (wnd->CurrCol % cfg.Tabs);
    }
	else
	    PostMessage(GetParent(wnd), KEYBOARD, SHIFT_HT, p2);
}
/* --------- All displayable typed keys ------------- */
static void KeyTyped(WINDOW wnd, int c)
{
    char *currchar = CurrChar;
    wnd->GoalCol = -1;
    if ((c == '\0') || (c & 0x1000))
        /* ---- not recognized by editor --- */
        return;
    if (!isMultiLine(wnd) && TextBlockMarked(wnd))    {
		SendMessage(wnd, CLEARTEXT, 0, 0);
        currchar = CurrChar;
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
        BuildTextPointers(wnd);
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
            wnd->textlen += max((unsigned int)GROWLENGTH, wnd->textlen);
            /* --- but not above the application-imposed limit --- */
            if (wnd->textlen > wnd->MaxTextLength)
                wnd->textlen = wnd->MaxTextLength;
            wnd->text = DFrealloc(wnd->text, wnd->textlen+2);
            wnd->text[wnd->textlen-1] = '\0';
            currchar = CurrChar;
        }
        memmove(currchar+1, currchar, strlen(currchar)+1);
        ModTextPointers(wnd, wnd->CurrLine+1, 1);
        if (isMultiLine(wnd) && wnd->wlines > 1)
            wnd->textwidth = max(wnd->textwidth,
                (int) (TextLine(wnd, wnd->CurrLine+1)-
                TextLine(wnd, wnd->CurrLine)));
        else
            wnd->textwidth = max(wnd->textwidth,
                (int)strlen(wnd->text));
        WriteTextLine(wnd, NULL,
            wnd->wtop+wnd->WndRow, false);
    }
    /* ----- put the char in the buffer ----- */
    *currchar = c;
    wnd->TextChanged = true;
    if (c == '\n')    {
        wnd->wleft = 0;
        BuildTextPointers(wnd);
        End(wnd);
        Forward(wnd);
        SendMessage(wnd, PAINT, 0, 0);
        return;
    }
    /* ---------- test end of window --------- */
    if (WndCol == ClientWidth(wnd)-1)    {
        if (!isMultiLine(wnd))	{
			if (!(currchar == wnd->text+wnd->MaxTextLength-2))
            SendMessage(wnd, HORIZSCROLL, true, 0);
		}
		else	{
			char *cp = currchar;
	        while (*cp != ' ' && cp != TextLine(wnd, wnd->CurrLine))
	            --cp;
	        if (cp == TextLine(wnd, wnd->CurrLine) ||
	                !wnd->WordWrapMode)
	            SendMessage(wnd, HORIZSCROLL, true, 0);
	        else    {
	            int dif = 0;
	            if (c != ' ')    {
	                dif = (int) (currchar - cp);
	                wnd->CurrCol -= dif;
	                SendMessage(wnd, KEYBOARD, DEL, 0);
	                --dif;
	            }
	            SendMessage(wnd, KEYBOARD, '\n', 0);
	            currchar = CurrChar;
	            wnd->CurrCol = dif;
	            if (c == ' ')
	                return;
	        }
	    }
	}
    /* ------ display the character ------ */
    SetStandardColor(wnd);
	if (wnd->protect)
		c = '*';
    PutWindowChar(wnd, c, WndCol, wnd->WndRow);
    /* ----- advance the pointers ------ */
    wnd->CurrCol++;
}

/* ------------ screen changing key strokes ------------- */
static void DoKeyStroke(WINDOW wnd, int c, PARAM p2)
{
    if (EditorGlobalReadOnly && TestAttribute(wnd, READONLY))
        return;

    if ((unsigned int)p2 == SYSRQKEY)
        goto doNormalKey;	/* verbatim type mode: ^P + any key */

    switch (c)    {
        case RUBOUT:
			if (wnd->CurrCol == 0 && wnd->CurrLine == 0)
				break;
			SendMessage(wnd, KEYBOARD, BS, 0);
			SendMessage(wnd, KEYBOARD, DEL, 0);
			break;
        case DEL:
            DelKey(wnd);
            break;
        case SHIFT_HT:
            if (cfg.Tabs <= 1)
                goto doNormalKey; /* tab-type-through mode */
            ShiftTabKey(wnd, p2);
            break;
        case '\t':
            if (cfg.Tabs <= 1)
                goto doNormalKey; /* tab-type-through mode */
            TabKey(wnd, p2);
            break;
        case '\r':
            if (!isMultiLine(wnd))    {
                PostMessage(GetParent(wnd), KEYBOARD, c, p2);
                break;
            }
            c = '\n';
            /* fall through */
        default:
            doNormalKey:
            if (TextBlockMarked(wnd) && (c & 0x1000) == 0)    {
                /* F-keys should not zap current selection! */
                SendMessage(wnd, COMMAND, ID_DELETETEXT, 0);
                SendMessage(wnd, PAINT, 0, 0);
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
        SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
        return true;
    }
    if (c == ALT_BS)    {
        /* Alt+Bksp undo survives the move to Ctrl+Z accelerators
           (it arrives with ALTKEY set, ahead of the switch) */
        SendMessage(wnd, COMMAND, ID_UNDO, 0);
        return true;
    }
    if (WindowMoving || WindowSizing || ((int)p2 & ALTKEY))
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
            SendMessage(wnd, COMMAND, ID_PASTE, 0);
            return true;
        case CTRL_INS:
            SendMessage(wnd, COMMAND, ID_COPY, 0);
            return true;
        case SHIFT_DEL:
            SendMessage(wnd, COMMAND, ID_CUT, 0);
            return true;
        case CTRL_A:
            /* select the whole text */
            {
                int last = wnd->wlines - 1;
                if (last >= 0)    {
                    char *lp = TextLine(wnd, last);
                    int len = (int) strcspn(lp, "\n");
                    ClearTextBlock(wnd);
                    MarkTextBlock(wnd, 0, 0, last, len);
                    SendMessage(wnd, PAINT, 0, 0);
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
                    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
                    return true;
                }
                StopMarking(wnd); /* ensure un-swapped selection ends */
                TextMarking = tmb;
                /* run the command directly so the shortcut also works
                   inside modal dialogs, which swallow bubbled keys */
                switch ((int)p1) {
                    case CTRL_V:
                        SendMessage(wnd, COMMAND, ID_PASTE, 0);
                        break;
                    case CTRL_X:
                        SendMessage(wnd, COMMAND, ID_CUT, 0);
                        break;
                    case CTRL_C:
                        SendMessage(wnd, COMMAND, ID_COPY, 0);
                        break;
                    case CTRL_Z:
                        SendMessage(wnd, COMMAND, ID_UNDO, 0);
                        break;
                }
                SendMessage(wnd, PAINT, 0, 0);
            }
            return true;
        case CTRL_F4:	/* close */
            {
                bool tmb = TextMarking;
                if (((int)p2 & (CTRLKEY|ALTKEY|LEFTSHIFT|RIGHTSHIFT)) == 0) {
                    p2 = SYSRQKEY; /* Ctrl-... but no modifiers held:
                                      type the control char verbatim */
                    DoKeyStroke(wnd, c, p2);
                    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
                    return true;
                }
                StopMarking(wnd); /* ensure un-swapped selection ends */
                TextMarking = tmb;
            }
            return false; /* bounce back to lower classes */
        case CTRL_P:	/* fetch the next key for verbatim typing */
            SendMessage(GetParent(wnd), ADDSTATUS,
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
            ExtendBlock(wnd, WndCol, wnd->WndRow);
    }
    else if (!TestAttribute(wnd, READONLY))    {
        DoKeyStroke(wnd, c, p2);
        SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
    }
	else if (c == '\t')
	    PostMessage(GetParent(wnd), KEYBOARD, '\t', p2);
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
    if (TextBlockMarked(wnd))    {
        char *bb;
        char *be;
        unsigned int len;
        bool tmb = TextMarking;
        StopMarking(wnd); /* swap marks if begin was after end */
        TextMarking = tmb;
        bb = TextBlockBegin(wnd);
        be = TextBlockEnd(wnd);
        if (bb == be)
            return;	/* empty deletion */
        if (bb >= be) {	/* marks still reversed */
            bb = TextBlockEnd(wnd);
            be = TextBlockBegin(wnd);
        }
        len = (unsigned int) (be - bb);
        SaveDeletedText(wnd, bb, len);
        wnd->TextChanged = true;
        strcpy(bb, be);
        wnd->CurrLine = TextLineNumber(wnd, bb-wnd->BlkBegCol);
        wnd->CurrCol = wnd->BlkBegCol;
        wnd->WndRow = wnd->BlkBegLine - wnd->wtop;
        if (wnd->WndRow < 0)    {
            wnd->wtop = wnd->BlkBegLine;
            wnd->WndRow = 0;
        }
        SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
        ClearTextBlock(wnd);
        BuildTextPointers(wnd);
    }
}
/* ----------- ID_CLEAR Command ---------- */
static void ClearCmd(WINDOW wnd)
{
    if (TextBlockMarked(wnd))    {
        char *bb;
        char *be;
        unsigned int len;
        bool tmb = TextMarking;
        StopMarking(wnd); /* swap marks if begin was after end */
        TextMarking = tmb;
        bb = TextBlockBegin(wnd);
        be = TextBlockEnd(wnd);
        if (bb == be)
            return;	/* empty deletion */
        if (bb >= be) {	/* marks still reversed */
            bb = TextBlockEnd(wnd);
            be = TextBlockBegin(wnd);
        }
        len = (unsigned int) (be - bb);
        SaveDeletedText(wnd, bb, len);
        wnd->CurrLine = TextLineNumber(wnd, bb);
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
        ClearTextBlock(wnd);
        BuildTextPointers(wnd);
        SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
        wnd->TextChanged = true;
    }
}
/* ----------- ID_UNDO Command ---------- */
static void UndoCmd(WINDOW wnd)
{
    if (wnd->DeletedText != NULL)    {
        PasteText(wnd, wnd->DeletedText, wnd->DeletedLength);
        free(wnd->DeletedText);
        wnd->DeletedText = NULL;
        wnd->DeletedLength = 0;
        SendMessage(wnd, PAINT, 0, 0);
    }
}
/* ----------- ID_PARAGRAPH Command ---------- */
static void ParagraphCmd(WINDOW wnd)
{
    int bc, fl;
    char *bl, *bbl, *bel, *bb;

    ClearTextBlock(wnd);
    /* ---- forming paragraph from cursor position --- */
    fl = wnd->wtop + wnd->WndRow;
    bbl = bel = bl = TextLine(wnd, wnd->CurrLine);
    if ((bc = wnd->CurrCol) >= ClientWidth(wnd))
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
        SendMessage(wnd, KEYBOARD, DN, 0);
        return;
    }
    if (*bel == '\0')
        --bel;
    if (*bel == '\n')
        --bel;
    /* --- change all newlines in block to spaces --- */
    while (CurrChar < bel)    {
        if (*CurrChar == '\n')    {
            *CurrChar = ' ';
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
        if ((int)(bbl - bb) == ClientWidth(wnd)-1)    {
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
    BuildTextPointers(wnd);
    /* --- put cursor back at beginning --- */
    wnd->CurrLine = TextLineNumber(wnd, bl);
    wnd->CurrCol = bc;
    if (fl < wnd->wtop)
        wnd->wtop = fl;
    wnd->WndRow = fl - wnd->wtop;
    SendMessage(wnd, PAINT, 0, 0);
    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
    wnd->TextChanged = true;
    BuildTextPointers(wnd);
}
/* ----------- COMMAND Message ---------- */
static int CommandMsg(WINDOW wnd, PARAM p1)
{
    if (EditorGlobalReadOnly && TestAttribute(wnd, READONLY)) {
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
			SearchText(wnd);
			return true;
		case ID_REPLACE:
			ReplaceText(wnd);
			return true;
		case ID_SEARCHNEXT:
			SearchNext(wnd);
			return true;
		case ID_CUT:
			CopyToClipboard(wnd);
			SendMessage(wnd, COMMAND, ID_DELETETEXT, 0);
			SendMessage(wnd, PAINT, 0, 0);
			return true;
		case ID_COPY:
			CopyToClipboard(wnd);
			ClearTextBlock(wnd);
			SendMessage(wnd, PAINT, 0, 0);
			return true;
		case ID_PASTE:
			PasteFromClipboard(wnd);
			SendMessage(wnd, PAINT, 0, 0);
			return true;
        case ID_DELETETEXT:
            DeleteTextCmd(wnd);
			SendMessage(wnd, PAINT, 0, 0);
            return true;
        case ID_CLEAR:
            ClearCmd(wnd);
			SendMessage(wnd, PAINT, 0, 0);
            return true;
        case ID_UNDO:
            UndoCmd(wnd);
			SendMessage(wnd, PAINT, 0, 0);
            return true;
        case ID_PARAGRAPH:
            ParagraphCmd(wnd);
			SendMessage(wnd, PAINT, 0, 0);
            return true;
        case ID_UPCASE:
            UpCaseMarked(wnd);
            wnd->TextChanged = true;
            ClearTextBlock(wnd);
            SendMessage(wnd, PAINT, 0, 0);
            return true;
        case ID_DOWNCASE:
            DownCaseMarked(wnd);
            wnd->TextChanged = true;
            ClearTextBlock(wnd);
            SendMessage(wnd, PAINT, 0, 0);
            return true;
        case ID_WORDCOUNT:
            {
                unsigned bytes, words, lines;
                char statsline[50];
                statsline[0] = 0;
                StatsForMarked(wnd, &bytes, &words, &lines);
                ClearTextBlock(wnd);
                SendMessage(wnd, PAINT, 0, 0);
                sprintf(statsline," %u lines, %u words, %u bytes ",
                    lines, words, bytes);
	        SendMessage(GetParent(wnd), ADDSTATUS,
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
    SendMessage(NULL, HIDE_CURSOR, 0, 0);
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
    rtn = BaseWndProc(EDITBOX, wnd, CLOSE_WINDOW, p1, p2);
    closing_editbox = prev_closing;
    return rtn;
}
/* ------- Window processing module for EDITBOX class ------ */
int EditBoxProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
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
				SendMessage(NULL, HIDE_CURSOR, 0, 0);
            /* fall through */
        case PAINT:
        case MOVE:
            rtn = BaseWndProc(EDITBOX, wnd, msg, p1, p2);
            SendMessage(wnd,KEYBOARD_CURSOR,WndCol,wnd->WndRow);
            return rtn;
        case SIZE:
            return SizeMsg(wnd, p1, p2);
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
    return BaseWndProc(EDITBOX, wnd, msg, p1, p2);
}
/* ------ save deleted text for the Undo command ------ */
static void SaveDeletedText(WINDOW wnd, char *bbl, unsigned int len)
{
    wnd->DeletedLength = len;
    wnd->DeletedText=DFrealloc(wnd->DeletedText,len);
    memmove(wnd->DeletedText, bbl, len);
}
/* ---- cursor right key: right one character position ---- */
static void Forward(WINDOW wnd)
{
    char *cc = CurrChar+1;
    wnd->GoalCol = -1;
    if (*CurrChar == '\0')
        return;
    if (*CurrChar == '\n')    {
        if (*cc != '\0') {
            Home(wnd);
            Downward(wnd);
        }
    }
    else    {
        wnd->CurrCol++;
        if (WndCol == ClientWidth(wnd))
            SendMessage(wnd, HORIZSCROLL, true, 0);
    }
}
/* ----- stick the moving cursor to the end of the line ---- */
static void StickEnd(WINDOW wnd)
{
    char *cp = TextLine(wnd, wnd->CurrLine);
    char *cp1 = strchr(cp, '\n');
    int len = cp1 ? (int) (cp1 - cp) : 0;
    int goal = wnd->GoalCol >= 0 ? wnd->GoalCol : wnd->CurrCol;
    wnd->CurrCol = min(len, goal);
    if (wnd->wleft > wnd->CurrCol)    {
        wnd->wleft = max(0, wnd->CurrCol - 4);
        SendMessage(wnd, PAINT, 0, 0);
    }
    else if (wnd->CurrCol-wnd->wleft >= ClientWidth(wnd))    {
        wnd->wleft = wnd->CurrCol - (ClientWidth(wnd)-1);
        SendMessage(wnd, PAINT, 0, 0);
    }
}
/* --------- cursor down key: down one line --------- */
static void Downward(WINDOW wnd)
{
    if (isMultiLine(wnd) &&
            wnd->WndRow+wnd->wtop+1 < wnd->wlines)  {
        wnd->CurrLine++;
        if (wnd->WndRow == ClientHeight(wnd)-1)
			SendMessage(wnd, SCROLL, true, 0);
        wnd->WndRow++;
        StickEnd(wnd);
    }
}
/* -------- cursor up key: up one line ------------ */
static void Upward(WINDOW wnd)
{
    if (isMultiLine(wnd) && wnd->CurrLine != 0)    {
        --wnd->CurrLine;
        if (wnd->WndRow == 0)
			SendMessage(wnd, SCROLL, false, 0);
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
            SendMessage(wnd, HORIZSCROLL, false, 0);
    }
    else if (isMultiLine(wnd) && wnd->CurrLine != 0)    {
        Upward(wnd);
        End(wnd);
    }
}
/* -------- End key: to end of line ------- */
static void End(WINDOW wnd)
{
    wnd->GoalCol = -1;
    while (*CurrChar && *CurrChar != '\n')
        ++wnd->CurrCol;
    if (WndCol >= ClientWidth(wnd))    {
        wnd->wleft = wnd->CurrCol - (ClientWidth(wnd)-1);
        SendMessage(wnd, PAINT, 0, 0);
    }
}
/* -------- Home key: to beginning of line ------- */
static void Home(WINDOW wnd)
{
    wnd->GoalCol = -1;
    wnd->CurrCol = 0;
    if (wnd->wleft != 0)    {
        wnd->wleft = 0;
        SendMessage(wnd, PAINT, 0, 0);
    }
}
/* -- Ctrl+cursor right key: to beginning of next word -- */
static void NextWord(WINDOW wnd)
{
    int savetop = wnd->wtop;
    int saveleft = wnd->wleft;
    ClearVisible(wnd);
    while (!isWhite(*CurrChar))    {
        char *cc = CurrChar+1;
        if (*cc == '\0')
            break;
        Forward(wnd);
    }
    while (isWhite(*CurrChar))    {
        char *cc = CurrChar+1;
        if (*cc == '\0')
            break;
        Forward(wnd);
    }
    SetVisible(wnd);
    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
    if (wnd->wtop != savetop || wnd->wleft != saveleft)
        SendMessage(wnd, PAINT, 0, 0);
}
/* -- Ctrl+cursor left key: to beginning of previous word -- */
static void PrevWord(WINDOW wnd)
{
    int savetop = wnd->wtop;
    int saveleft = wnd->wleft;
    ClearVisible(wnd);
    Backward(wnd);
    while (isWhite(*CurrChar))    {
        if (wnd->CurrLine == 0 && wnd->CurrCol == 0)
            break;
        Backward(wnd);
    }
    while (wnd->CurrCol != 0 && !isWhite(*CurrChar))
        Backward(wnd);
    if (isWhite(*CurrChar))
        Forward(wnd);
    SetVisible(wnd);
    if (wnd->wleft != saveleft)
        if (wnd->CurrCol >= saveleft)
            if (wnd->CurrCol - saveleft < ClientWidth(wnd))
                wnd->wleft = saveleft;
    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
    if (wnd->wtop != savetop || wnd->wleft != saveleft)
        SendMessage(wnd, PAINT, 0, 0);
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
        if (wnd->WndRow >= ClientHeight(wnd) && ClientHeight(wnd) > 0) {
            wnd->wtop = bl - ClientHeight(wnd) + 1;
            wnd->WndRow = ClientHeight(wnd)-1;
        }
    }
    /* keep the cursor column inside the horizontal window */
    if (bc < wnd->wleft)
        wnd->wleft = bc;
    else if (bc - wnd->wleft >= ClientWidth(wnd))
        wnd->wleft = bc - ClientWidth(wnd) + 1;
    ClearTextBlock(wnd);
    SendMessage(wnd, PAINT, 0, 0);
    SendMessage(wnd, KEYBOARD_CURSOR, WndCol, wnd->WndRow);
}
/* ----- set anchor point for marking text block ----- */
static void SetAnchor(WINDOW wnd, int mx, int my)
{
    ClearTextBlock(wnd);
    wnd->GoalCol = -1;
    /* ------ set the anchor ------ */
    wnd->BlkBegLine = wnd->BlkEndLine = my;
    wnd->BlkBegCol = wnd->BlkEndCol = mx;
    SendMessage(wnd, PAINT, 0, 0);
}

/* In-place text block case conversion and statistics (port of the
   upstream 0.7d additions; toupper/tolower/isspace via ctype.h) */
void UpCaseMarked(WINDOW wnd)
{
    if (TextBlockMarked(wnd))    {
        char *bb = TextBlockBegin(wnd);
        char *be = TextBlockEnd(wnd);
        if (bb >= be) {
            bb = TextBlockEnd(wnd);
            be = TextBlockBegin(wnd);
        }
        while (bb < be) {
           bb[0] = toupper((unsigned char)bb[0]);
           bb++;
        }
    }
}

void DownCaseMarked(WINDOW wnd)
{
    if (TextBlockMarked(wnd))    {
        char *bb = TextBlockBegin(wnd);
        char *be = TextBlockEnd(wnd);
        if (bb >= be) {
            bb = TextBlockEnd(wnd);
            be = TextBlockBegin(wnd);
        }
        while (bb < be) {
           bb[0] = tolower((unsigned char)bb[0]);
           bb++;
        }
    }
}

void StatsForMarked(WINDOW wnd, unsigned *bytes, unsigned *words, unsigned *lines)
{
    bytes[0] = words[0] = lines[0] = 0;
    if (TextBlockMarked(wnd))    {
    	int inWord = 0;
        char *bb = TextBlockBegin(wnd);
        char *be = TextBlockEnd(wnd);
        if (bb >= be) {
            bb = TextBlockEnd(wnd);
            be = TextBlockBegin(wnd);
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
