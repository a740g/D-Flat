/* ------------- calendar.c ------------- */
#include "dflat.h"

#define CALHEIGHT 17
#define CALWIDTH 33

static int DyMo[] = {31,28,31,30,31,30,31,31,30,31,30,31};
static struct tm ttm, ctm;
static int dys[42];
static WINDOW Cwnd;

/* returns true if year (0-based, not 1900-based) is a leap year */
static bool isLeapYear(int year)
{
    if (!(year % 400))
        return true; /* e.g. 2000 is a leap year */
    if (!(year % 100))
        return false; /* e.g. 1900 and 2100 are not */
    if (!(year % 4))
        return true; /* multiple of 4? Then it is a leap year */
    return false;   /* default: not a leap year */
}

/* Fixes ttm.tm_mday for a given month and year,
 * and recomputes the day of week and day of year
 * values. (tm_mday, tm_mon, tm_year -> tm_wday, tm_yday).
 * wday 0: Sunday. yday 0: Jan 1st. year 0: 1900.
 * mon 0: Jan. */
static void FixDate(void)
{
    int i, j;
    /* ---- adjust Feb for leap year ---- */
    DyMo[1] = isLeapYear(1900 + ttm.tm_year) ? 29 : 28;

    /* enforce ranges: 1..?? for mday, 0..11 for mon */
    /* day overflow carries into the next month (Feb 31 -> Mar 3) */
    while (ttm.tm_mday > DyMo[ttm.tm_mon]) {
        ttm.tm_mday -= DyMo[ttm.tm_mon];
        ttm.tm_mon++;
        if (ttm.tm_mon > 11) {
            ttm.tm_mon = 0;
            ttm.tm_year++;
        }
    }

    /* re-calculate yday in 0..??? range */
    ttm.tm_yday = 0;
    i = 0;
    while (i < ttm.tm_mon) {
        ttm.tm_yday += DyMo[i];
        i++;
    }
    ttm.tm_yday += ttm.tm_mday - 1; /* mday is 1 based! */

   /* 1st of January of 1900 (tm_year base) was a Monday (wday = 1) */
   i = 0; /* year-1900 */
   j = 1; /* wday of Jan 1 1900: Monday */
   if (ttm.tm_year >= 80) { /* leap closer: start at 1980 */
       i = 80;	/* year offset of 1980 */
       j = 2;	/* Jan 1 1980 was a Tuesday */
   }
   while (i < ttm.tm_year) {
     j += isLeapYear(i+1900) ? 2 : 1; /* shift 1 or 2 days each year */
     if (j>6)
         j -= 7; /* wrap back in range */
     i++;
   }
   ttm.tm_wday = (j + ttm.tm_yday) % 7; /* "day of year" helps us! */
}

/* ---- build calendar dates array ---- */
static void BuildDateArray(void)
{
    int offset, dy = 0;
    memset(dys, 0, sizeof dys);
    FixDate();
    /* ----- compute the weekday for the 1st ----- */
    offset = ((ttm.tm_mday-1) - ttm.tm_wday) % 7;
    if (offset < 0)
        offset += 7;
    if (offset)
        offset = (offset - 7) * -1;
    /* ----- build the dates into the array ---- */
    for (dy = 1; dy <= DyMo[ttm.tm_mon]; dy++)
        dys[offset++] = dy;
}

static void CreateWindowMsg(WINDOW wnd)
{
    int x, y;
    df_pictbox_draw_box(wnd, 1, 2, CALHEIGHT-4, CALWIDTH-4);
    for (x = 5; x < CALWIDTH-4; x += 4)
        df_pictbox_draw_vector(wnd, x, 2, CALHEIGHT-4, false);
    for (y = 4; y < CALHEIGHT-3; y+=2)
        df_pictbox_draw_vector(wnd, 1, y, CALWIDTH-4, true);
}

static void DisplayDates(WINDOW wnd)
{
    int week, day;
    char dyln[10];
    int offset;
    char banner[CALWIDTH-1];
    char banner1[30];

    df_config_set_standard(wnd);
    df_window_put_line(wnd, "Sun Mon Tue Wed Thu Fri Sat", 2, 1);
    memset(banner, ' ', CALWIDTH-2);
    strftime(banner1, 16, "%B, %Y", &ttm);
    offset = (CALWIDTH-2 - strlen(banner1)) / 2;
    strcpy(banner+offset, banner1);
    strcat(banner, "    ");
    df_window_put_line(wnd, banner, 0, 0);
    BuildDateArray();
    for (week = 0; week < 6; week++)    {
        for (day = 0; day < 7; day++)    {
            int dy = dys[week*7+day];
            if (dy == 0)
                strcpy(dyln, "   ");
            else    {
                if (dy == ctm.tm_mday && ttm.tm_mon == ctm.tm_mon &&
                        ttm.tm_year == ctm.tm_year)
                    sprintf(dyln, "%c%c%c%2d %c",
                        CHANGECOLOR,
                        df_window_select_fg(wnd)+0x80,
                        df_window_select_bg(wnd)+0x80,
                        dy, RESETCOLOR);
                else
                    sprintf(dyln, "%2d ", dy);
            }
            df_config_set_standard(wnd);
            df_window_put_line(wnd, dyln, 2 + day * 4, 3 + week*2);
        }
    }
}

static int KeyboardMsg(WINDOW wnd, PARAM p1)
{
    switch ((int)p1)    {
        case PGUP:
            if (ttm.tm_mon == 0)    {
                ttm.tm_mon = 12;
                ttm.tm_year--;
            }
            ttm.tm_mon--;
            FixDate();
            DisplayDates(wnd);
            return true;
        case PGDN:
            ttm.tm_mon++;
            if (ttm.tm_mon == 12)    {
                ttm.tm_mon = 0;
                ttm.tm_year++;
            }
            FixDate();
            DisplayDates(wnd);
            return true;
        default:
            break;
    }
    return false;
}

static int CalendarProc(WINDOW wnd,MESSAGE msg,
                                PARAM p1,PARAM p2)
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
            DisplayDates(wnd);
            return true;
        case COMMAND:
            if ((int)p1 == ID_HELP)    {
                df_help_display(wnd, "df_calendar_open");
                return true;
            }
            break;
        case CLOSE_WINDOW:
            Cwnd = NULL;
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

void df_calendar_open(WINDOW pwnd)
{
    if (Cwnd == NULL)    {
        time_t tim = time(NULL);
        ttm = *localtime(&tim);
        ctm = ttm;  /* store current calendar day and month */
        Cwnd = df_window_create(PICTUREBOX,
                    "df_calendar_open",
                    -1, -1, CALHEIGHT, CALWIDTH,
                    NULL, pwnd, CalendarProc,
                    SHADOW     |
                    MINMAXBOX  |
                    NOMAXIMIZE |
                    CONTROLBOX |
                    MOVEABLE   |
                    HASBORDER
        );
        df_msg_send(Cwnd, SHOW_WINDOW, 0, 0);
    }
    df_msg_send(Cwnd, SETFOCUS, true, 0);
    /* Repaint last: the focus change above can trigger an ancestor
       PAINT that erases this window's area (first-clear path does
       not restore overlapped children). */
    df_msg_send(Cwnd, PAINT, 0, 0);
}
