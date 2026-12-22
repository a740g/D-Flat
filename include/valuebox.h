/* ---------------- valuebox.h ---------------- */
/* Interface for src/valuebox.c — declarations match its definitions. */
#ifndef VALUEBOX_H
#define VALUEBOX_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

void df_valuebox_set_window_value(WINDOW wnd, double value);
bool df_valuebox_get_window_value(WINDOW wnd, double *out);
void df_valuebox_set_range(WINDOW wnd, const VALUERANGE *range);
int df_valuebox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2);
const VALUERANGE *df_valuebox_get_range(WINDOW);


#ifdef __cplusplus
}
#endif

#endif /* VALUEBOX_H */
