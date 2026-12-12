/* ----------------- dialbox.h ---------------- */

#ifndef DIALOG_H
#define DIALOG_H

#include <stdio.h>

#define OFF FALSE
#define ON  TRUE

/* -------- dialog box and control window structure ------- */
typedef struct  {
    char *title;    /* window title         */
    int x, y;       /* relative coordinates */
    int h, w;       /* size                 */
} DIALOGWINDOW;

/* ------ one of these for each control window ------- */
typedef struct {
    DIALOGWINDOW dwnd;
    CLASS Class;    /* LISTBOX, BUTTON, etc */
    char *itext;    /* initialized text     */
    int command;    /* command code         */
    char *help;     /* help mnemonic        */
    BOOL isetting;  /* initially ON or OFF  */
    BOOL setting;   /* ON or OFF            */
    void *wnd;      /* window handle        */
} CTLWINDOW;

/* --------- one of these for each dialog box ------- */
typedef struct {
    char *HelpName;
    DIALOGWINDOW dwnd;
    CTLWINDOW *ctl;    /* sentinel-terminated list    */
} DBOX;

/* -------- macros for dialog box resource compile --------
   The (char*)/(CLASS) casts keep these initializers valid in both
   C and C++ (string literals are const in C++). */
#define DIALOGBOX(db) DBOX db={ (char*)#db,
#define DB_TITLE(ttl,x,y,h,w) {(char*)(ttl),x,y,h,w},(CTLWINDOW[]){
#define CONTROL(ty,tx,x,y,h,w,c) 						\
				{{(char*)NULL,x,y,h,w},ty,					\
				(ty==EDITBOX||ty==COMBOBOX||ty==VALUEBOX?(char*)NULL:(char*)(tx)),	\
				c,(char*)#c,(ty==BUTTON?ON:OFF),OFF,(void*)NULL},

#define ENDDB {{(char*)NULL,0,0,0,0},(CLASS)0,(char*)NULL,0,(char*)NULL,FALSE,FALSE,(void*)NULL} }};

#define Cancel  " Cancel "
#define Ok      "   OK   "
#define Yes     "  Yes   "
#define No      "   No   "

#endif
