/* -------------- valuebox.c -------------- */

#include "dflat.h"

/* VALUEBOX: a single-line numeric input derived from EDITBOX.
   When a VALUERANGE is set (SetValueRange), printable input is
   filtered to numeric characters, Up/Dn step by Step, PgUp/PgDn
   jump to Max/Min, and all values are clamped to [Min, Max]. */

static double ParseValue(const char *text, BOOL isInt)
{
    if (text == NULL || *text == '\0')
        return 0.0;
    if (isInt)
        return (double) strtol(text, NULL, 10);
    return strtod(text, NULL);
}

static void FormatValue(char *buf, size_t len, double value, BOOL isInt)
{
    if (isInt)
        snprintf(buf, len, "%ld", (long) value);
    else
        snprintf(buf, len, "%.15g", value);
}

static void DisplayValue(WINDOW wnd, double value)
{
    const VALUERANGE *r = wnd->valuerange;
    char buf[64];
    FormatValue(buf, sizeof buf, value, r ? r->Integer : FALSE);
    SendMessage(wnd, SETTEXT, (PARAM) buf, 0);
    SendMessage(wnd, KEYBOARD, END, 0);
    SendMessage(wnd, PAINT, 0, 0);
}

void SetWindowValue(WINDOW wnd, double value)
{
    const VALUERANGE *r = wnd->valuerange;
    if (r != NULL)    {
        if (value > r->Max) value = r->Max;
        if (value < r->Min) value = r->Min;
    }
    DisplayValue(wnd, value);
}

BOOL GetWindowValue(WINDOW wnd, double *out)
{
    const char *s = wnd->text;
    const VALUERANGE *r = wnd->valuerange;
    char *endptr;
    double v;
    if (s == NULL || out == NULL)
        return FALSE;
    while (isspace((unsigned char) *s))
        s++;
    if (*s == '\0')
        return FALSE;
    v = (r != NULL && r->Integer) ?
            (double) strtol(s, &endptr, 10) : strtod(s, &endptr);
    while (endptr != NULL && isspace((unsigned char) *endptr))
        endptr++;
    if (endptr == s || *endptr != '\0')
        return FALSE;
    *out = v;
    return TRUE;
}

void SetValueRange(WINDOW wnd, const VALUERANGE *range)
{
    if (range == NULL)    {
        free(wnd->valuerange);
        wnd->valuerange = NULL;
        return;
    }
    wnd->valuerange = DFrealloc(wnd->valuerange, sizeof(VALUERANGE));
    *wnd->valuerange = *range;
}

const VALUERANGE *GetValueRange(WINDOW wnd)
{
    return wnd->valuerange;
}

static int SetValue(WINDOW wnd, double value)
{
    const VALUERANGE *r = wnd->valuerange;
    if (r == NULL)
        return FALSE;
    if (value > r->Max) value = r->Max;
    if (value < r->Min) value = r->Min;
    DisplayValue(wnd, value);
    return TRUE;
}

static int StepValue(WINDOW wnd, double delta)
{
    const VALUERANGE *r = wnd->valuerange;
    if (r == NULL)
        return FALSE;
    return SetValue(wnd, ParseValue(wnd->text, r->Integer) + delta);
}

static BOOL KeyAllowed(int c, BOOL isInt)
{
    if (c >= '0' && c <= '9')
        return TRUE;
    if (c == '+' || c == '-')
        return TRUE;
    if (!isInt && (c == '.' || c == 'e' || c == 'E'))
        return TRUE;
    return FALSE;
}

/* ----------- KEYBOARD Message ---------- */
static int KeyboardMsg(WINDOW wnd, PARAM p1, PARAM p2)
{
    int c = (int) p1;
    const VALUERANGE *r = wnd->valuerange;
    if (r == NULL)
        return FALSE;
    /* stepping keys, only without Ctrl/Alt modifiers */
    if (!((int) p2 & (CTRLKEY | ALTKEY)))    {
        switch (c)    {
            case UP:
                return StepValue(wnd,  r->Step);
            case DN:
                return StepValue(wnd, -r->Step);
            case PGUP:
                return SetValue(wnd, r->Max);
            case PGDN:
                return SetValue(wnd, r->Min);
            default:
                break;
        }
    }
    /* filter printable characters to numeric input */
    if (c >= ' ' && c < OFFSET && !KeyAllowed(c, r->Integer))
        return TRUE;    /* swallow the invalid character */
    return FALSE;       /* let EditBoxProc handle the key */
}

/* ------- window processing module for VALUEBOX class ------ */
int ValueBoxProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    switch (msg)    {
        case KEYBOARD:
            if (KeyboardMsg(wnd, p1, p2))
                return TRUE;
            break;
        case CLOSE_WINDOW:
            free(wnd->valuerange);
            wnd->valuerange = NULL;
            break;
        default:
            break;
    }
    return BaseWndProc(VALUEBOX, wnd, msg, p1, p2);
}
