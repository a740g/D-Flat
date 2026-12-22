/* ---------------- search.c ------------- */
#include "dflat.h"

static int CheckCase = true;
static int Replacing = false;
static int lastsize;

/* - case-insensitive, white-space-normalized char compare - */
static bool SearchCmp(int a, int b)
{
    if (b == '\n')
        b = ' ';
    if (CheckCase)
        return a != b;
    return tolower(a) != tolower(b);
}

/* ----- replace a matching block of text ----- */
static void replacetext(WINDOW wnd, char *cp1, DBOX *db)
{
    char *cr = df_dial_editbox_text(db, ID_REPLACEWITH);
    char *cp = df_dial_editbox_text(db, ID_SEARCHFOR);
    int oldlen = strlen(cp); /* length of text being replaced */
    int newlen = strlen(cr); /* length of replacing text      */
    int dif;
	lastsize = newlen;
    if (oldlen < newlen)    {
        /* ---- new text expands text size ---- */
        dif = newlen-oldlen;
        if (wnd->textlen < strlen(wnd->text)+dif)    {
            /* ---- need to reallocate the text buffer ---- */
            int offset = (int)(cp1-(char*)wnd->text);
            wnd->textlen += dif;
            wnd->text = df_realloc(wnd->text, wnd->textlen+2);
            cp1 = wnd->text + offset;
        }
        memmove(cp1+dif, cp1, strlen(cp1)+1);
    }
    else if (oldlen > newlen)    {
        /* ---- new text collapses text size ---- */
        dif = oldlen-newlen;
        memmove(cp1, cp1+dif, strlen(cp1)+1);
    }
    strncpy(cp1, cr, newlen);
}

/* ------- search for the occurrance of a string ------- */
static void SearchTextBox(WINDOW wnd, int incr)
{
    char *s1 = NULL, *s2, *cp1;
    DBOX *db = Replacing ? df_replace_dialog() : df_search_dialog();
    char *cp = df_dial_editbox_text(db, ID_SEARCHFOR);
    bool rpl = true;
    static int FoundOne;
    static int fromBeginning;
    static int OrigCol, OrigLine;

    if (!incr) {
        FoundOne = false;
        OrigCol = wnd->CurrCol;
        OrigLine = wnd->CurrLine;
        fromBeginning = wnd->CurrCol == 0 && wnd->CurrLine == 0;
    }

    if (Replacing && df_checkbox_setting(df_replace_dialog(), ID_REPLACEALL)) {
        wnd->CurrCol = 0;
        wnd->CurrLine = 0;
        fromBeginning = 1;
    }

again:
    while (rpl == true && cp != NULL && *cp)    {
        rpl = Replacing ?
                df_checkbox_setting(df_replace_dialog(), ID_REPLACEALL) :
                false;
        if (df_window_text_block_marked(wnd))    {
            df_window_clear_text_block(wnd);
            df_msg_send(wnd, PAINT, 0, 0);
        }
        /* search for a match starting at cursor position */
        cp1 = (char*)df_window_curr_char(wnd);
        if (incr)
            cp1 += lastsize;    /* start past the last hit */
        /* --- compare at each character position --- */
        while (*cp1)    {
            s1 = cp;
            s2 = cp1;
            while (*s1 && *s1 != '\n')    {
                if (SearchCmp(*s1, *s2))
                    break;
                s1++, s2++;
            }
            if (*s1 == '\0' || *s1 == '\n')
                break;
            cp1++;
        }
        if (s1 != NULL && (*s1 == 0 || *s1 == '\n'))    {
            /* ----- match at *cp1 ------- */
            FoundOne = true;

            /* mark a block at beginning of matching text */
            wnd->BlkEndLine = df_textbox_line_number(wnd, s2);
            wnd->BlkBegLine = df_textbox_line_number(wnd, cp1);
            if (wnd->BlkEndLine < wnd->BlkBegLine)
                wnd->BlkEndLine = wnd->BlkBegLine;
            wnd->BlkEndCol =
                (int)(s2 - (char*)df_window_text_line(wnd, wnd->BlkEndLine));
            wnd->BlkBegCol =
                (int)(cp1 - (char*)df_window_text_line(wnd, wnd->BlkBegLine));

            /* position the cursor at the matching text */
            wnd->CurrCol = wnd->BlkBegCol;
            wnd->CurrLine = wnd->BlkBegLine;

			/* -- remember the size of the matching text -- */
			lastsize = strlen(cp);

            /* align the window scroll to matching text */
            if (lastsize < df_window_client_width(wnd)-1) {
                if (df_window_curr_col_offset(wnd) + lastsize > df_window_client_width(wnd)-1) {
                    wnd->wleft = wnd->CurrCol - (df_window_client_width(wnd)-lastsize);
                }
            }
            else if (df_window_curr_col_offset(wnd) > df_window_client_width(wnd)-1) {
                wnd->wleft = wnd->CurrCol;
            }
            if (wnd->CurrCol < wnd->wleft) {
                wnd->wleft = wnd->CurrCol;
            }

            wnd->wtop = df_max(0, df_min(df_max(wnd->CurrLine - 7, 0),
                            wnd->wlines - df_window_client_height(wnd)));
            wnd->WndRow = wnd->CurrLine - wnd->wtop;

            df_msg_send(wnd, PAINT, 0, 0);
            df_msg_send(wnd, KEYBOARD_CURSOR,
                df_window_curr_col_offset(wnd), wnd->WndRow);

            if (Replacing)    {
                if (rpl || df_msgbox_yes_no("Replace the text?"))  {
                    replacetext(wnd, cp1, db);
                    wnd->TextChanged = true;
                    df_textbox_build_pointers(wnd);
                	if (rpl)    {
                    	incr = true;
                    	continue;
                	}
                }
                df_window_clear_text_block(wnd);
                df_msg_send(wnd, PAINT, 0, 0);
            }
            return;
        }
        break;
    }
    if (!fromBeginning) {
        if (df_msgbox_yes_no("End reached. Start from beginning?")) {
            wnd->CurrCol = 0;
            wnd->CurrLine = 0;
            fromBeginning = 1;
            rpl = true;
            incr = false;
            goto again;
        }
    } else {
        if (FoundOne && !(Replacing && df_checkbox_setting(df_replace_dialog(), ID_REPLACEALL)))
            df_msgbox_show("Search", "No more occurances.");
    }

    if (!FoundOne) {
        df_msgbox_show("Search", "No matching text found");
        wnd->CurrCol = OrigCol;
        wnd->CurrLine = OrigLine;
    }
}

/* ------- search for the occurrance of a string,
        replace it with a specified string ------- */
void df_search_replace(WINDOW wnd)
{
	Replacing = true;
	lastsize = 0;
    if (CheckCase)
        df_dial_set_check_box(df_replace_dialog(), ID_MATCHCASE);
    if (df_dial_dialog(NULL, df_replace_dialog(), true, NULL))    {
        CheckCase=df_checkbox_setting(df_replace_dialog(),ID_MATCHCASE);
        SearchTextBox(wnd, false);
    }
}

/* ------- search for the first occurrance of a string ------ */
void df_search_text(WINDOW wnd)
{
	Replacing = false;
	lastsize = 0;
    if (CheckCase)
        df_dial_set_check_box(df_search_dialog(), ID_MATCHCASE);
    if (df_dial_dialog(NULL, df_search_dialog(), true, NULL))    {
        CheckCase=df_checkbox_setting(df_search_dialog(),ID_MATCHCASE);
        SearchTextBox(wnd, false);
    }
}

/* ------- search for the next occurrance of a string ------- */
void df_search_next(WINDOW wnd)
{
    SearchTextBox(wnd, true);
}
