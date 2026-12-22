/* ------------- asciitab.c ------------- */
/* ASCII table viewer, adapted from FDOS EDIT asciitab.c (public domain) */
#include "dflat.h"

#define ASCIIHEIGHT 20
#define ASCIIWIDTH 41	/* highlights cannot be at very right edge, */
	/* so ASCIIWIDTH has to be a bit too big, at least 3 chars  */
	/* after the last highlight, e.g. 41. */

static int ascii_highlight;
static WINDOW ATwnd;


static void DisplayAsciitab(WINDOW wnd)
{
    int x, y, i, ch;
    char content[80];

    df_config_set_standard(wnd);
    memset(content, ' ', 80);
    df_window_put_line(wnd, "  + 0 1 2 3 4 5 6 7 8 9 A B C D E F ", 0, 0);
    ch = 0;
    for (y = 0; y < 16; y++) {
        i = 0;
        content[i++] = ' ';
        content[i++] = (y < 10) ? ('0' + y) : ('A' + (y-10));
        content[i++] = '0';
        content[i++] = ' ';
        for (x = 0; x < 16; x++) {
            if (ascii_highlight == ch) {
                content[i++] = CHANGECOLOR;	/* next chars must be 8x 8x */
                content[i++] = df_window_select_fg(wnd)+0x80;
                content[i++] = df_window_select_bg(wnd)+0x80;
            }
            /* df_window_select_bg(wnd)+0x80 thechar ' ' RESETCOLOR now...   */
            content[i++] = ch;	/* see video.h df_video_puts limitations! */
            if (((unsigned char)content[i-1] == CHANGECOLOR)
                || ((unsigned char)content[i-1] == RESETCOLOR)
                || (!content[i-1])
                || ((unsigned char)content[i-1] == ('\t' | 0x80))
                || ((unsigned char)content[i-1] == ('\f' | 0x80))
                )
                content[i-1] = '*';
            if (ascii_highlight == ch)
                content[i++] = RESETCOLOR;
            content[i++] = ' ';
            ch++;
        } /* x loop */
        content[i++] = (y < 10) ? ('0' + y) : ('A' + (y-10));
        content[i++] = '0';
        content[i++] = ' ';
        content[i++] = 0;
        df_window_put_line(wnd, content, 0, y+1);
    } /* y loop */
    content[0] = 0;
    i = ascii_highlight;
    if (((unsigned char)i == CHANGECOLOR)
        || ((unsigned char)i == RESETCOLOR)
        || (!i)
        || (i == ('\t' | 0x80)) || (i == ('\f' | 0x80))
        ) i = '*';
    sprintf(content,"  Character: Alt-%d (0x%02x) (\\%03o) '%c'    ",
        ascii_highlight, ascii_highlight, ascii_highlight, (char)i);
    df_window_put_line(wnd, content, 0, 17);
}


static void CreateWindowMsg(WINDOW wnd)
{
    ascii_highlight = 0;
    DisplayAsciitab(wnd);
}


static int KeyboardMsg(WINDOW wnd, PARAM p1)
{
    switch ((int)p1)    {
        case UP:
        case PGUP:
            ascii_highlight -= 16;
            break;
        case DN:
        case PGDN:
            ascii_highlight += 16;
            break;
        case BS:	/* left arrow */
            ascii_highlight--;
            break;
        case FWD:	/* right arrow */
            ascii_highlight++;
            break;
        default:
            return false;
    }
    if (ascii_highlight < 0) ascii_highlight += 256;
    if (ascii_highlight > 255) ascii_highlight -= 256;
    DisplayAsciitab(wnd);
    return true;
}


static int AsciitabProc(WINDOW wnd,MESSAGE msg, PARAM p1,PARAM p2)
{
    switch (msg)    {
        case CREATE_WINDOW:
            df_window_default_wndproc(wnd, msg, p1, p2);
            CreateWindowMsg(wnd);
            return true;
        case KEYBOARD:
            if (KeyboardMsg(wnd, p1))
                return true;
            break;
        case PAINT:
            df_window_default_wndproc(wnd, msg, p1, p2);
            DisplayAsciitab(wnd);
            return true;
        case COMMAND:
            if ((int)p1 == ID_HELP)    {
                df_help_display(wnd, "ASCII Table");
                return true;
            }
            break;
        case CLOSE_WINDOW:
            ATwnd = NULL;
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}


void df_ascii_table(WINDOW pwnd)
{
    if (ATwnd == NULL)    {
        ATwnd = df_window_create(PICTUREBOX,
                    "ASCII Table",
                    -1, -1, ASCIIHEIGHT, ASCIIWIDTH,
                    NULL, pwnd, AsciitabProc,
                    SHADOW | MINMAXBOX | NOMAXIMIZE | CONTROLBOX | MOVEABLE | HASBORDER
        );
        df_msg_send(ATwnd, SHOW_WINDOW, 0, 0);
    }
    df_msg_send(ATwnd, SETFOCUS, true, 0);
    df_msg_send(ATwnd, PAINT, 0, 0);
}
