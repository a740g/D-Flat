/* ---------- dfalloc.c ---------- */

#include "dflat.h"

static void AllocationError(void)
{
	WINDOW wnd;
	static BOOL OnceIn = FALSE;
	extern jmp_buf AllocError;
	extern BOOL AllocTesting;
	static char *ErrMsg[] = {
		"\xDA\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xBF",
		"\xB3 Out of Memory! \xB3",
		"\xC0\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xD9"
	};
	int x, y;
	char savbuf[108];
	RECT rc = {30,11,47,13};

	if (!OnceIn)	{
		OnceIn = TRUE;
		/* ------ close all windows ------ */
		SendMessage(ApplicationWindow, CLOSE_WINDOW, 0, 0);
        getvideo(rc, savbuf);
		for (x = 0; x < 18; x++)	{
			for (y = 0; y < 3; y++)		{
				int c = (255 & (*(*(ErrMsg+y)+x))) | 0x7000;
				PutVideoChar(x+rc.lf, y+rc.tp, c);
			}
		}
		getkey();
        storevideo(rc, savbuf);
		if (AllocTesting)
			longjmp(AllocError, 1);
	}
}

void *DFcalloc(size_t nitems, size_t size)
{
	void *rtn = calloc(nitems, size);
	if (size && rtn == NULL)
		AllocationError();
	return rtn;
}

void *DFmalloc(size_t size)
{
	void *rtn = malloc(size);
	if (size && rtn == NULL)
		AllocationError();
	return rtn;
}

void *DFrealloc(void *block, size_t size)
{
	void *rtn = realloc(block, size);
	if (size && rtn == NULL)
		AllocationError();
	return rtn;
}

/* Grow a caller-owned scratch buffer to at least 'need' bytes,
   doubling from the current capacity. Used for display-line assembly
   where the required size depends on runtime content (window width,
   text-line length) rather than a fixed constant. Long-lived buffers
   keep their capacity; the only limit is available memory. */
void *DFGrowBuf(void **buf, size_t *cap, size_t need)
{
    if (need > *cap)    {
        size_t ncap = *cap ? *cap : 256;
        while (ncap < need)
            ncap *= 2;
        *buf = DFrealloc(*buf, ncap);
        *cap = ncap;
    }
    return *buf;
}
