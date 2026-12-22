/* ------------ barchart.c ----------- */
#include "dflat.h"

#define BCHEIGHT 12
#define BCWIDTH 44
#define COLWIDTH 4

static WINDOW Bwnd;

/* ------- project schedule array ------- */
static struct ProjChart {
    char *prj;
    int start, stop;
} projs[] = {
    {"Center St", 0,3},
    {"City Hall", 0,5},
    {"Rt 395   ", 1,4},
    {"Sky Condo", 2,3},
    {"Out Hs   ", 0,4},
    {"Bk Palace", 1,5}
};

static char *Title =  "              PROJECT SCHEDULE";
static char *Months = "           Jan Feb Mar Apr May Jun";

static int BarChartProc(WINDOW wnd, MESSAGE msg,
                                    PARAM p1, PARAM p2)
{
    switch (msg)    {
        case COMMAND:
            if ((int)p1 == ID_HELP)    {
                df_help_display(wnd, "BarChart");
                return true;
            }
            break;
        case CLOSE_WINDOW:
            Bwnd = NULL;
            break;
        default:
            break;
    }
    return df_window_default_wndproc(wnd, msg, p1, p2);
}

void BarChart(WINDOW pwnd)
{
    int pct = sizeof projs / sizeof(struct ProjChart);
    int i;

    if (Bwnd == NULL)    {
        Bwnd = df_window_create(PICTUREBOX,
                    "BarChart",
                    -1, -1, BCHEIGHT, BCWIDTH,
                    NULL, pwnd, BarChartProc,
                    SHADOW     |
                    CONTROLBOX |
                    MOVEABLE   |
                    HASBORDER
        );
        df_msg_send(Bwnd, ADDTEXT, (PARAM) Title, 0);
        df_msg_send(Bwnd, ADDTEXT, (PARAM) "", 0);
        for (i = 0; i < pct; i++)    {
            df_msg_send(Bwnd,ADDTEXT,(PARAM)projs[i].prj,0);
            df_pictbox_draw_bar(Bwnd, SOLIDBAR+(i%4),
                11+projs[i].start*COLWIDTH, 2+i,
                (1 + projs[i].stop-projs[i].start) * COLWIDTH,
                true);
        }
        df_msg_send(Bwnd, ADDTEXT, (PARAM) "", 0);
        df_msg_send(Bwnd, ADDTEXT, (PARAM) Months, 0);
        df_pictbox_draw_box(Bwnd, 10, 1, pct+2, 25);
        df_msg_send(Bwnd, SHOW_WINDOW, 0, 0);
    }
    df_msg_send(Bwnd, SETFOCUS, true, 0);
    /* Repaint last: the focus change above can trigger an ancestor
       PAINT that erases this window's area (first-clear path does
       not restore overlapped children). */
    df_msg_send(Bwnd, PAINT, 0, 0);
}
