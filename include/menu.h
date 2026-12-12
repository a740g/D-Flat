/* ------------ menu.h ------------- */

#ifndef MENU_H
#define MENU_H

/* cascade depth is no longer capped: the menubar keeps a growable
   stack of open cascaded-menu windows */

/* ----------- popdown menu selection structure
       one for each selection on a popdown menu --------- */
struct PopDown {
    char *SelectionTitle;  /* title of the selection */
    int ActionId;          /* the command executed        */
    int Accelerator;       /* the accelerator key         */
    int Attrib;  /* INACTIVE | CHECKED | TOGGLE | CASCADED*/
    char *help;            /* Help mnemonic               */
};

/* ----------- popdown menu structure
       one for each popdown menu on the menu bar -------- */
typedef struct Menu {
    char *Title;           /* title on the menu bar       */
    void (*PrepMenu)(void *, struct Menu *); /* function  */
	char *StatusText;      /* text for the status bar     */
	int CascadeId;   /* command id of cascading selection */
    int Selection;         /* most recent selection       */
    struct PopDown *Selections; /* sentinel-terminated list */
} MENU;

/* ----- one for each menu bar ----- */
typedef struct MenuBar {
	int ActiveSelection;
	MENU *PullDown;        /* sentinel-terminated list    */
} MBAR;

/* --------- macros to define a menu bar with
                 popdowns and selections ------------- */
#define SEPCHAR "\xc4"
/* The (char*)/(func-ptr) casts keep these initializers valid in both
   C and C++ (string literals are const in C++, NULL may be a long). */
#define DEFMENU(m) MBAR m = {-1,(MENU[]){
#define POPDOWN(ttl,func,stat)     {(char*)(ttl),(func),(char*)(stat),-1,0,(struct PopDown[]){
#define CASCADED_POPDOWN(id,func)  {(char*)NULL,(func),(char*)NULL,id,0,(struct PopDown[]){
#define SELECTION(stxt,acc,id,attr)   {(char*)(stxt),acc,id,attr,(char*)#acc},
#define SEPARATOR                     {(char*)SEPCHAR,0,0,0,(char*)NULL},
#define ENDPOPDOWN                    {(char*)NULL,0,0,0,(char*)NULL}}},
#define ENDMENU                {(char *)-1,(void (*)(void *,struct Menu *))NULL,(char*)NULL,0,0,(struct PopDown *)NULL} }};

/* -------- menu selection attributes -------- */
#define INACTIVE    1
#define CHECKED     2
#define TOGGLE      4
#define CASCADED    8    

/* --------- the standard menus ---------- */
/* Each application defines its own menu bar MBAR (see
   DEFMENU); only the generic SystemMenu is provided here. */
extern MBAR SystemMenu;
extern MBAR *ActiveMenuBar;

int MenuHeight(struct PopDown *);
int MenuWidth(struct PopDown *);

#endif
