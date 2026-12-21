/* --------------------- video.c -------------------- */

#include "dflat.h"

BOOL ClipString;

/* Temporary buffer for scrolling operations (grown on demand) */
static short *temp_buffer;
static size_t temp_buffer_cap;

/* -- a window wrote cells: any SAVESELF buffer covering them may now
   hold stale pixels, so drop it and let the hide path repaint the
   true underlying windows. The writer and its ancestors are skipped:
   a window's own save holds what is under it, which its writes do
   not change, and an ancestor's save predates the writer's pixels -- */
static void InvalidateForWrite(WINDOW wnd, int x1, int y1, int x2, int y2)
{
    RECT rc;
    rc.lf = x1; rc.tp = y1; rc.rt = x2; rc.bt = y2;
    InvalidateVideoSaves(rc, wnd);
}

/* -- read a rectangle of video memory into a save buffer -- */
void getvideo(RECT rc, void *bf)
{
    hide_mousecursor();
    df_screen_read_rect(RectTop(rc), RectLeft(rc), RectBottom(rc), RectRight(rc), bf);
    show_mousecursor();
}

/* -- write a rectangle of video memory from a save buffer -- */
void storevideo(RECT rc, void *bf)
{
    hide_mousecursor();
    df_screen_write_rect(RectTop(rc), RectLeft(rc), RectBottom(rc), RectRight(rc), bf);
    show_mousecursor();
}

/* -------- read a character of video memory ------- */
unsigned int GetVideoChar(int x, int y)
{
    int c;
    hide_mousecursor();
    c = df_screen_read_char(y, x);
    show_mousecursor();
    return c;
}

/* -------- write a character of video memory ------- */
void PutVideoChar(int x, int y, int c)
{
    if (x >= 0 && y >= 0 && x < SCREENWIDTH && y < SCREENHEIGHT)    {
        hide_mousecursor();
        df_screen_write_char(c & 0xFF, y, x, c >> 8);
        show_mousecursor();
        InvalidateForWrite(NULL, x, y, x, y);
    }
}

BOOL CharInView(WINDOW wnd, int x, int y)
{
	WINDOW nwnd = NextWindow(wnd);
	WINDOW pwnd;
	RECT rc;
    int x1 = GetLeft(wnd)+x;
    int y1 = GetTop(wnd)+y;

	if (!TestAttribute(wnd, VISIBLE))
		return FALSE;
    if (!TestAttribute(wnd, NOCLIP))    {
        WINDOW wnd1 = GetParent(wnd);
        while (wnd1 != NULL)    {
            /* --- clip character to parent's borders -- */
			if (!TestAttribute(wnd1, VISIBLE))
				return FALSE;
			if (!InsideRect(x1, y1, ClientRect(wnd1)))
                return FALSE;
            wnd1 = GetParent(wnd1);
        }
    }
	while (nwnd != NULL)	{
		if (!isHidden(nwnd) /* && !isAncestor(wnd, nwnd) */ )	{
			rc = WindowRect(nwnd);
    		if (TestAttribute(nwnd, SHADOW))    {
                /* stepped drop shadow: two columns right of the
                   rows below the top, one row below offset two
                   from the left edge */
                if (((x1 == rc.rt+1 || x1 == rc.rt+2) &&
                        y1 > rc.tp && y1 <= rc.bt) ||
                    (y1 == rc.bt+1 && x1 >= rc.lf+2 &&
                        x1 <= rc.rt+2))
                    return FALSE;
    		}
			if (!TestAttribute(nwnd, NOCLIP))	{
				pwnd = nwnd;
				while (GetParent(pwnd))	{
					pwnd = GetParent(pwnd);
					rc = subRectangle(rc, ClientRect(pwnd));
				}
			}
			if (InsideRect(x1,y1,rc))
				return FALSE;
		}
		nwnd = NextWindow(nwnd);
	}
    return (x1 >= 0 && y1 >= 0 &&
            x1 < SCREENWIDTH && y1 < SCREENHEIGHT);
}

/* -------- write a character to a window ------- */
void wputch(WINDOW wnd, int c, int x, int y)
{
	if (CharInView(wnd, x, y))	{
		int ch = (c & 255) | (clr(foreground, background) << 8);
		int xc = GetLeft(wnd)+x;
		int yc = GetTop(wnd)+y;
        hide_mousecursor();
        df_screen_write_char(ch & 0xFF, yc, xc, ch >> 8);
        show_mousecursor();
		InvalidateForWrite(wnd, xc, yc, xc, yc);
	}
}

/* ------- write a string to a window ---------- */
void wputs(WINDOW wnd, void *s, int x, int y)
{
	int x1 = GetLeft(wnd)+x;
	int x2 = x1;
	int y1 = GetTop(wnd)+y;
    if (x1 < SCREENWIDTH && y1 < SCREENHEIGHT && isVisible(wnd))	{
		static short *ln;
		static size_t ln_cap;
		short *cp1;
	    unsigned char *str = s;
	    int fg = foreground;
    	int bg = background;
	    int len;
		int off = 0;
        /* the expanded cell count never exceeds the source byte
           count, so strlen(str)+1 cells always suffices */
        ln = DFGrowBuf((void **)&ln, &ln_cap,
                       (strlen((char *)str) + 1) * sizeof(short));
        cp1 = ln;
        while (*str)    {
            if (*str == CHANGECOLOR)    {
                str++;
                foreground = (*str++) & 0x7f;
                background = (*str++) & 0x7f;
                continue;
            }
            if (*str == RESETCOLOR)    {
                foreground = fg & 0x7f;
                background = bg & 0x7f;
                str++;
                continue;
            }
			if (*str == ('\t' | 0x80) || *str == ('\f' | 0x80))
	   	        *cp1 = ' ' | (clr(foreground, background) << 8);
			else 
	   	        *cp1 = (*str & 255) | (clr(foreground, background) << 8);
			if (ClipString)
				if (!CharInView(wnd, x, y))
					*cp1 = df_screen_read_char(y1, x2);
			cp1++;
			str++;
			x++;
			x2++;
        }
        foreground = fg;
        background = bg;
   		len = (int)(cp1-ln);
   		if (x1+len > SCREENWIDTH)
       		len = SCREENWIDTH-x1;

		if (!ClipString && !TestAttribute(wnd, NOCLIP))	{
			/* -- clip the line to within ancestor windows -- */
			RECT rc = WindowRect(wnd);
			WINDOW nwnd = GetParent(wnd);
			while (len > 0 && nwnd != NULL)	{
				if (!isVisible(nwnd))	{
					len = 0;
					break;
				}
				rc = subRectangle(rc, ClientRect(nwnd));
				nwnd = GetParent(nwnd);
			}
			while (len > 0 && !InsideRect(x1+off,y1,rc))	{
				off++;
				--len;
			}
			if (len > 0)	{
				x2 = x1+off+len-1;
				while (len && !InsideRect(x2,y1,rc))	{
					--x2;
					--len;
				}
			}
		}
		if (len > 0)	{
        	hide_mousecursor();
			/* Write characters one by one using VGA emulation */
			for (int i = 0; i < len; i++) {
				df_screen_write_char(ln[off+i] & 0xFF, y1, x1+off+i, (ln[off+i] >> 8) & 0xFF);
			}
        	show_mousecursor();
			InvalidateForWrite(wnd, x1+off, y1, x1+off+len-1, y1);
		}
    }
}

/* --------- scroll the window. d: 1 = up, 0 = dn ---------- */
void scroll_window(WINDOW wnd, RECT rc, int d)
{
    int top = RectTop(rc);
    int bottom = RectBottom(rc);
    int left = RectLeft(rc);
    int right = RectRight(rc);
    int width = right - left + 1;
    int i;
    
    hide_mousecursor();

    temp_buffer = DFGrowBuf((void **)&temp_buffer, &temp_buffer_cap,
                            (size_t)width * sizeof(short));

    if (d) {  /* Scroll up */
        /* Move each line up by 1 */
        for (i = top; i < bottom; i++) {
            df_screen_read_rect(i+1, left, i+1, right, temp_buffer);
            df_screen_write_rect(i, left, i, right, temp_buffer);
        }
        /* Clear the bottom line */
        for (i = left; i <= right; i++) {
            df_screen_write_char(' ', bottom, i, clr(foreground, background));
        }
    } else {  /* Scroll down */
        /* Move each line down by 1 */
        for (i = bottom; i > top; i--) {
            df_screen_read_rect(i-1, left, i-1, right, temp_buffer);
            df_screen_write_rect(i, left, i, right, temp_buffer);
        }
        /* Clear the top line */
        for (i = left; i <= right; i++) {
            df_screen_write_char(' ', top, i, clr(foreground, background));
        }
    }
    
    show_mousecursor();
    InvalidateForWrite(wnd, left, top, right, bottom);
}
