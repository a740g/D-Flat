/* --------- helpbox.h ----------- */

#ifndef HELPBOX_H
#define HELPBOX_H

/* --------- linked list of help text collections -------- */
struct helps {
    char *hname;
	char *comment;
    long hptr;
    int bit;
    int hheight;
    int hwidth;
	int nexthlp;
	int prevhlp;
    void *hwnd;
	char *PrevName;
	char *NextName;
	struct helps *NextHelp;
};

#endif
