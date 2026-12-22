/* ----------- dfrect.h ------------ */
/* DFWrap: C++ rectangle wrapper (adapted from the 1995 Dr. Dobb's
   Journal DFWrap classes by Jacob Filipp) */
#ifndef DFRECT_H
#define DFRECT_H

/* rect.h declares C functions; keep them at C linkage so they bind
   to the library's symbols (dfwnd.h only wraps dflat.h itself). */
#ifdef __cplusplus
extern "C" {
#endif
#include "rect.h"
#ifdef __cplusplus
}
#endif

class Rect {
    RECT m_rect;

  public:
    Rect(RECT rc) : m_rect(rc) { /* ... */ }

    Rect(int x = 0, int y = 0, int ht = 1, int wd = 1) {
        m_rect.lf = x;
        m_rect.tp = y;
        m_rect.rt = x + wd - 1;
        m_rect.bt = y + ht - 1;
    }

    operator RECT() const {
        return m_rect;
    }

    int Left() const {
        return m_rect.lf;
    }

    int Top() const {
        return m_rect.tp;
    }

    int Height() const {
        return m_rect.bt - m_rect.tp + 1;
    }

    int Width() const {
        return m_rect.rt - m_rect.lf + 1;
    }

    int Right() const {
        return m_rect.rt;
    }

    int Bottom() const {
        return m_rect.bt;
    }

    int Area() const {
        return Height() * Width();
    }
};
#endif
