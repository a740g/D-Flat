/* ------------- config.c ------------- */

#include "dflat.h"
#include "ini.h"

/* ----- default colors for color video system ----- */
static unsigned char color_tbl[CLASSCOUNT][4][2] = {
    /* ------------ NORMAL ------------ */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ---------- APPLICATION --------- */
    {{LIGHTGRAY, BLUE},  /* STD_COLOR    */
     {LIGHTGRAY, BLUE},  /* SELECT_COLOR */
     {LIGHTGRAY, BLUE},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLUE}}, /* HILITE_COLOR */

    /* ------------ TEXTBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------ LISTBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- EDITBOX ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLUE},   /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- MENUBAR ------------- */
    {{BLACK, LIGHTGRAY}, /* STD_COLOR    */
     {BLACK, CYAN},      /* SELECT_COLOR */
     {BLACK, LIGHTGRAY}, /* FRAME_COLOR  */
     {DARKGRAY, RED}},   /* HILITE_COLOR
                           Inactive, Shortcut (both FG) */

    /* ---------- POPDOWNMENU --------- */
    {{BLACK, CYAN},      /* STD_COLOR    */
     {BLACK, LIGHTGRAY}, /* SELECT_COLOR */
     {BLACK, CYAN},      /* FRAME_COLOR  */
     {DARKGRAY, RED}},   /* HILITE_COLOR
                            Inactive ,Shortcut (both FG) */

    /* ------------ PICTUREBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------- DIALOG ----------- */
    {{LIGHTGRAY, BLUE},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY}, /* SELECT_COLOR */
     {LIGHTGRAY, BLUE},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLUE}}, /* HILITE_COLOR */

    /* ------------ BOX --------------- */
    {{LIGHTGRAY, BLUE},  /* STD_COLOR    */
     {LIGHTGRAY, BLUE},  /* SELECT_COLOR */
     {LIGHTGRAY, BLUE},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLUE}}, /* HILITE_COLOR */

    /* ------------ BUTTON ------------ */
    {{BLACK, CYAN},       /* STD_COLOR    */
     {WHITE, CYAN},       /* SELECT_COLOR */
     {BLACK, CYAN},       /* FRAME_COLOR  */
     {DARKGRAY, RED}},    /* HILITE_COLOR
                             Inactive ,Shortcut (both FG) */
                          /* ------------ COMBOBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------- TEXT ----------- */
    {{0xff, 0xff},  /* STD_COLOR    */
     {0xff, 0xff},  /* SELECT_COLOR */
     {0xff, 0xff},  /* FRAME_COLOR  */
     {0xff, 0xff}}, /* HILITE_COLOR */

    /* ------------- RADIOBUTTON ----------- */
    {{LIGHTGRAY, BLUE},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY}, /* SELECT_COLOR */
     {LIGHTGRAY, BLUE},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLUE}}, /* HILITE_COLOR */

    /* ------------- CHECKBOX ----------- */
    {{LIGHTGRAY, BLUE},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY}, /* SELECT_COLOR */
     {LIGHTGRAY, BLUE},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLUE}}, /* HILITE_COLOR */

    /* ------------ SPINBUTTON ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- ERRORBOX ----------- */
    {{YELLOW, RED},  /* STD_COLOR    */
     {YELLOW, RED},  /* SELECT_COLOR */
     {YELLOW, RED},  /* FRAME_COLOR  */
     {YELLOW, RED}}, /* HILITE_COLOR */

    /* ----------- MESSAGEBOX --------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- HELPBOX ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLUE},   /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {WHITE, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- STATUSBAR ------------- */
    {{BLACK, CYAN},  /* STD_COLOR    */
     {BLACK, CYAN},  /* SELECT_COLOR */
     {BLACK, CYAN},  /* FRAME_COLOR  */
     {BLACK, CYAN}}, /* HILITE_COLOR */

    /* ----------- VALUEBOX ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLUE},   /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- TITLEBAR ------------ */
    {{BLACK, CYAN},  /* STD_COLOR    */
     {BLACK, CYAN},  /* SELECT_COLOR */
     {BLACK, CYAN},  /* FRAME_COLOR  */
     {WHITE, CYAN}}, /* HILITE_COLOR */

    /* ------------ DUMMY ------------- */
    {{GREEN, LIGHTGRAY}, /* STD_COLOR    */
     {GREEN, LIGHTGRAY}, /* SELECT_COLOR */
     {GREEN, LIGHTGRAY}, /* FRAME_COLOR  */
     {GREEN, LIGHTGRAY}} /* HILITE_COLOR */
};

/* ----- default colors for mono video system ----- */
static unsigned char bw_tbl[CLASSCOUNT][4][2] = {
    /* ------------ NORMAL ------------ */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ---------- APPLICATION --------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ------------ TEXTBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------ LISTBOX ----------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- EDITBOX ------------ */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- MENUBAR ------------- */
    {{LIGHTGRAY, BLACK}, /* STD_COLOR    */
     {BLACK, LIGHTGRAY}, /* SELECT_COLOR */
     {BLACK, LIGHTGRAY}, /* FRAME_COLOR  */
     {DARKGRAY, WHITE}}, /* HILITE_COLOR
                            Inactive, Shortcut (both FG) */

    /* ---------- POPDOWNMENU --------- */
    {{LIGHTGRAY, BLACK}, /* STD_COLOR    */
     {BLACK, LIGHTGRAY}, /* SELECT_COLOR */
     {LIGHTGRAY, BLACK}, /* FRAME_COLOR  */
     {DARKGRAY, WHITE}}, /* HILITE_COLOR
                            Inactive ,Shortcut (both FG) */

    /* ------------ PICTUREBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------- DIALOG ----------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ------------ BOX --------------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ------------ BUTTON ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {WHITE, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {DARKGRAY, WHITE}},  /* HILITE_COLOR
                             Inactive ,Shortcut (both FG) */
                          /* ------------ COMBOBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------- TEXT ----------- */
    {{0xff, 0xff},  /* STD_COLOR    */
     {0xff, 0xff},  /* SELECT_COLOR */
     {0xff, 0xff},  /* FRAME_COLOR  */
     {0xff, 0xff}}, /* HILITE_COLOR */

    /* ------------- RADIOBUTTON ----------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ------------- CHECKBOX ----------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ------------ SPINBUTTON ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- ERRORBOX ----------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ----------- MESSAGEBOX --------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ----------- HELPBOX ------------ */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {WHITE, BLACK},      /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {WHITE, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- STATUSBAR ------------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- VALUEBOX ------------ */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- TITLEBAR ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------ DUMMY ------------- */
    {{BLACK, LIGHTGRAY}, /* STD_COLOR    */
     {BLACK, LIGHTGRAY}, /* SELECT_COLOR */
     {BLACK, LIGHTGRAY}, /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}} /* HILITE_COLOR */
};
/* ----- default colors for reverse mono video ----- */
static unsigned char reverse_tbl[CLASSCOUNT][4][2] = {
    /* ------------ NORMAL ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- APPLICATION --------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------ TEXTBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------ LISTBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- EDITBOX ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- MENUBAR ------------- */
    {{BLACK, LIGHTGRAY}, /* STD_COLOR    */
     {LIGHTGRAY, BLACK}, /* SELECT_COLOR */
     {LIGHTGRAY, BLACK}, /* FRAME_COLOR  */
     {DARKGRAY, WHITE}}, /* HILITE_COLOR
                            Inactive, Shortcut (both FG) */

    /* ---------- POPDOWNMENU --------- */
    {{LIGHTGRAY, BLACK}, /* STD_COLOR    */
     {BLACK, LIGHTGRAY}, /* SELECT_COLOR */
     {LIGHTGRAY, BLACK}, /* FRAME_COLOR  */
     {DARKGRAY, WHITE}}, /* HILITE_COLOR
                            Inactive ,Shortcut (both FG) */

    /* ------------ PICTUREBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------- DIALOG ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------ BOX --------------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------ BUTTON ------------ */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {WHITE, BLACK},      /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {DARKGRAY, WHITE}},  /* HILITE_COLOR
                             Inactive ,Shortcut (both FG) */
                          /* ------------ COMBOBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------- TEXT ----------- */
    {{0xff, 0xff},  /* STD_COLOR    */
     {0xff, 0xff},  /* SELECT_COLOR */
     {0xff, 0xff},  /* FRAME_COLOR  */
     {0xff, 0xff}}, /* HILITE_COLOR */

    /* ------------- RADIOBUTTON ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------- CHECKBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ------------ SPINBUTTON ----------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- ERRORBOX ----------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- MESSAGEBOX --------- */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {BLACK, LIGHTGRAY},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ----------- HELPBOX ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {WHITE, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- STATUSBAR ------------- */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ----------- VALUEBOX ------------ */
    {{BLACK, LIGHTGRAY},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {BLACK, LIGHTGRAY},  /* FRAME_COLOR  */
     {BLACK, LIGHTGRAY}}, /* HILITE_COLOR */

    /* ---------- TITLEBAR ------------ */
    {{LIGHTGRAY, BLACK},  /* STD_COLOR    */
     {LIGHTGRAY, BLACK},  /* SELECT_COLOR */
     {LIGHTGRAY, BLACK},  /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}}, /* HILITE_COLOR */

    /* ------------ DUMMY ------------- */
    {{LIGHTGRAY, BLACK}, /* STD_COLOR    */
     {LIGHTGRAY, BLACK}, /* SELECT_COLOR */
     {LIGHTGRAY, BLACK}, /* FRAME_COLOR  */
     {LIGHTGRAY, BLACK}} /* HILITE_COLOR */
};

/* ------ default configuration values ------- */
static CONFIG cfg = {
    VERSION, 0, /* Color                       */
    true,       /* Editor Insert Mode          */
    4,          /* Editor tab stops            */
    true,       /* Editor word wrap            */
    false,      /* Editor global read-only     */
    true,       /* Application Border          */
    true,       /* Application Title           */
    true,       /* Application window resizable */
    true,       /* Status Bar                  */
    true,       /* Textured application window */
    {{{0}}},    /* Colors                       */
    1,          /* Display zoom                 */
    0,          /* Last grid width in cells     */
    0           /* Last grid height in cells    */
};

/* The application's argv, defined here (next to df_config_build_filename, its
   main consumer) rather than in applicat.c so that tools linking only
   config.o don't drag the whole application framework into the link. */

void df_config_build_filename(char *path, const char *fn, const char *ext) {
    char *cp;
    size_t len = strlen(df_app_state()->args[0]);
    size_t need = strlen(fn) + strlen(ext) + 1;

    /* path buffers are MAXPATH+1 bytes; reserve room for fn + ext */
    if (len + need > MAXPATH)
        len = MAXPATH - need;
    memcpy(path, df_app_state()->args[0], len);
    path[len] = '\0';
    cp = strrchr(path, '\\');
    if (cp == NULL)
        cp = strrchr(path, '/');
    if (cp == NULL)
        cp = path;
    else
        cp++;
    strcpy(cp, fn);
    strcat(cp, ext);
}

static FILE *df_config_open(char *mode) {
    char path[MAXPATH + 1];
    df_config_build_filename(path, df_app_state()->name, ".ini");
    return fopen(path, mode);
}

/* Read a whole file into a NUL-terminated buffer; NULL on failure */
static char *read_file(FILE *fp) {
    char *data;
    long size;
    fseek(fp, 0L, SEEK_END);
    size = ftell(fp);
    fseek(fp, 0L, SEEK_SET);
    if (size < 0)
        return NULL;
    data = malloc((size_t)size + 1);
    if (data == NULL)
        return NULL;
    if (fread(data, 1, (size_t)size, fp) != (size_t)size) {
        free(data);
        return NULL;
    }
    data[size] = '\0';
    return data;
}

/* Load the .ini file named by df_config_open; NULL if absent/unreadable */
static df_ini *load_config_ini(void) {
    FILE *fp = df_config_open("rb");
    df_ini *ini;
    char *data;
    if (fp == NULL)
        return NULL;
    data = read_file(fp);
    fclose(fp);
    if (data == NULL)
        return NULL;
    ini = df_ini_load(data);
    free(data);
    return ini;
}

/* Integer property lookup with default */
static int cfg_ini_get_int(df_ini *ini, int section, const char *name, int def) {
    int p = df_ini_find_property(ini, section, name, 0);
    if (p == DF_INI_NOT_FOUND)
        return def;
    return atoi(df_ini_property_value(ini, section, p));
}

/* Set an integer property, updating in place or appending */
static void cfg_ini_set_int(df_ini *ini, int section, const char *name, int value) {
    char buf[16];
    int p = df_ini_find_property(ini, section, name, 0);
    sprintf(buf, "%d", value);
    if (p != DF_INI_NOT_FOUND)
        df_ini_property_value_set(ini, section, p, buf, 0);
    else
        df_ini_property_add(ini, section, name, 0, buf, 0);
}

/* Find a section by name, creating it if necessary */
static int cfg_ini_ensure_section(df_ini *ini, const char *name) {
    int s = df_ini_find_section(ini, name, 0);
    if (s == DF_INI_NOT_FOUND)
        s = df_ini_section_add(ini, name, 0);
    return s;
}

/* ------ load a configuration file from disk ------- */
bool df_config_load(void) {
    static bool ConfigLoaded = false;
    if (ConfigLoaded == false) {
        df_ini *ini;
        ini = load_config_ini();
        if (ini != NULL) {
            int disp = df_ini_find_section(ini, "Display", 0);
            int edit = df_ini_find_section(ini, "Editor", 0);
            if (disp != DF_INI_NOT_FOUND) {
                cfg.mono = (char)cfg_ini_get_int(ini, disp, "Mono", cfg.mono);
                cfg.Zoom = cfg_ini_get_int(ini, disp, "Zoom", cfg.Zoom);
                cfg.CellsX = cfg_ini_get_int(ini, disp, "CellsX", cfg.CellsX);
                cfg.CellsY = cfg_ini_get_int(ini, disp, "CellsY", cfg.CellsY);
                cfg.Border = (bool)cfg_ini_get_int(ini, disp, "Border", cfg.Border);
                cfg.Title = (bool)cfg_ini_get_int(ini, disp, "Title", cfg.Title);
                cfg.Resizable = (bool)cfg_ini_get_int(ini, disp, "Resizable", cfg.Resizable);
                cfg.StatusBar = (bool)cfg_ini_get_int(ini, disp, "StatusBar", cfg.StatusBar);
                cfg.Texture = (bool)cfg_ini_get_int(ini, disp, "Texture", cfg.Texture);
            }
            if (edit != DF_INI_NOT_FOUND) {
                cfg.InsertMode = (bool)cfg_ini_get_int(ini, edit, "InsertMode", cfg.InsertMode);
                cfg.WordWrap = (bool)cfg_ini_get_int(ini, edit, "WordWrap", cfg.WordWrap);
                cfg.Tabs = cfg_ini_get_int(ini, edit, "Tabs", cfg.Tabs);
                cfg.ReadOnly = (bool)cfg_ini_get_int(ini, edit, "ReadOnly", cfg.ReadOnly);
            }
            df_ini_destroy(ini);
            ConfigLoaded = true;
        }
    }
    /* populate the active palette immediately so windows created
       before the application window (e.g. startup message boxes)
       get real colors; SelectColors() re-applies the same table
       when the application window is created */
    if (cfg.mono == 1)
        memcpy(cfg.clr, bw_tbl, sizeof bw_tbl);
    else if (cfg.mono == 2)
        memcpy(cfg.clr, reverse_tbl, sizeof reverse_tbl);
    else
        memcpy(cfg.clr, color_tbl, sizeof color_tbl);
    df_editbox_state()->global_readonly = cfg.ReadOnly;
    return ConfigLoaded;
}

/* ------ save a configuration file to disk ------- */
void df_config_save(void) {
    df_ini *ini = load_config_ini();
    int disp, edit;
    char *data;
    int size;
    FILE *fp;

    if (ini == NULL)
        ini = df_ini_create();
    disp = cfg_ini_ensure_section(ini, "Display");
    edit = cfg_ini_ensure_section(ini, "Editor");

    cfg_ini_set_int(ini, disp, "Mono", cfg.mono);
    cfg_ini_set_int(ini, disp, "Zoom", cfg.Zoom);
    cfg_ini_set_int(ini, disp, "CellsX", cfg.CellsX);
    cfg_ini_set_int(ini, disp, "CellsY", cfg.CellsY);
    cfg_ini_set_int(ini, disp, "Border", cfg.Border);
    cfg_ini_set_int(ini, disp, "Title", cfg.Title);
    cfg_ini_set_int(ini, disp, "Resizable", cfg.Resizable);
    cfg_ini_set_int(ini, disp, "StatusBar", cfg.StatusBar);
    cfg_ini_set_int(ini, disp, "Texture", cfg.Texture);

    cfg_ini_set_int(ini, edit, "InsertMode", cfg.InsertMode);
    cfg_ini_set_int(ini, edit, "WordWrap", cfg.WordWrap);
    cfg_ini_set_int(ini, edit, "Tabs", cfg.Tabs);
    cfg_ini_set_int(ini, edit, "ReadOnly", cfg.ReadOnly);

    /* df_ini_save returns the size including the NUL terminator */
    size = df_ini_save(ini, NULL, 0);
    data = malloc((size_t)size);
    if (data != NULL) {
        df_ini_save(ini, data, size);
        fp = df_config_open("wb");
        if (fp != NULL) {
            fwrite(data, 1, (size_t)size - 1, fp);
            fclose(fp);
        }
        free(data);
    }
    df_ini_destroy(ini);
}

/* --------- set window colors --------- */
void df_config_set_standard(WINDOW wnd) {
    df_video_state()->foreground = df_window_std_fg(wnd);
    df_video_state()->background = df_window_std_bg(wnd);
}

void df_config_set_reverse(WINDOW wnd) {
    df_video_state()->foreground = df_window_select_fg(wnd);
    df_video_state()->background = df_window_select_bg(wnd);
}

/* -------- state accessors -------- */
CONFIG *df_config(void) {
    return &cfg;
}

unsigned char (*df_color_table(void))[4][2] {
    return color_tbl;
}

unsigned char (*df_mono_table(void))[4][2] {
    return bw_tbl;
}

unsigned char (*df_reverse_table(void))[4][2] {
    return reverse_tbl;
}
