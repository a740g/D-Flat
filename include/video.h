/* ---------------- video.h ----------------- */

#ifndef VIDEO_H
#define VIDEO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"
#include "rect.h"

void df_video_read_rect(RECT, void *);
void df_video_store_rect(RECT, void *);
void df_video_putch(WINDOW, int, int, int);
unsigned int df_video_get_char(int, int);
void df_video_put_char(int, int, int);
void df_video_puts(WINDOW, void *, int, int);
void df_video_scroll_window(WINDOW, RECT, int);

static inline int df_video_color(int fg, int bg) {
    return fg | (bg << 4);
}

static inline int df_video_offset(int x, int y) {
    return y * (df_screen_get_width() * 2) + x * 2;
}

static inline int df_video_char(int x, int y) {
    return df_video_get_char(x, y) & 255;
}

bool df_video_char_in_view(WINDOW wnd, int x, int y);
bool df_video_point_in_bars(int x, int y);
bool df_video_cursor_in_view(WINDOW wnd, int x, int y);

DF_VideoState *df_video_state(void);

#ifdef __cplusplus
}
#endif

#endif
