/* ----------- classes.h ------------ */
/*
 *         Class definition source file
 *         Make class changes to this source file
 *         Other source files will adapt
 *
 *         You must add entries to the color tables in
 *         CONFIG.C for new classes.
 *
 *        Class Name  Base Class   Processor       Attribute
 *       ------------  --------- ---------------  -----------
 */

// clang-format off

ClassDef(  NORMAL,      -1,      df_normal_wndproc,      0 )
ClassDef(  APPLICATION, NORMAL,  df_application_wndproc, VISIBLE   |
                                                  SAVESELF  |
                                                  CONTROLBOX )
ClassDef(  TEXTBOX,     NORMAL,  df_textbox_wndproc,     0          )
ClassDef(  LISTBOX,     TEXTBOX, df_listbox_wndproc,     0          )
ClassDef(  EDITBOX,     TEXTBOX, df_editbox_wndproc,     0          )
ClassDef(  MENUBAR,     NORMAL,  df_menubar_wndproc,     NOCLIP     )
ClassDef(  POPDOWNMENU, LISTBOX, df_popdown_wndproc,     SAVESELF  |
                                                  NOCLIP    |
                                                  HASBORDER  |
                                                  INSETFRAME )
ClassDef(  PICTUREBOX,  TEXTBOX, df_picturebox_wndproc,     0          )
ClassDef(  DIALOG,      NORMAL,  df_dialog_wndproc,      SHADOW    |
                                                  MOVEABLE  |
                                                  CONTROLBOX|
                                                  HASBORDER |
                                                  NOCLIP     )
ClassDef(  BOX,         NORMAL,  df_box_wndproc,         HASBORDER  )
ClassDef(  BUTTON,      TEXTBOX, df_button_wndproc,      SHADOW     )
ClassDef(  COMBOBOX,    EDITBOX, df_combobox_wndproc,       0          )
ClassDef(  TEXT,        TEXTBOX, df_text_wndproc,        0          )
ClassDef(  RADIOBUTTON, TEXTBOX, df_radiobutton_wndproc, 0          )
ClassDef(  CHECKBOX,    TEXTBOX, df_checkbox_wndproc,    0          )
ClassDef(  SPINBUTTON,  LISTBOX, df_spinbutton_wndproc,  0          )
ClassDef(  ERRORBOX,    DIALOG,  NULL,            SHADOW    |
                                                  HASBORDER  )
ClassDef(  MESSAGEBOX,  DIALOG,  NULL,            SHADOW    |
                                                  HASBORDER  )
ClassDef(  HELPBOX,     DIALOG,  df_helpbox_wndproc,     MOVEABLE  |
                                                  SAVESELF  |
                                                  HASBORDER |
                                                  NOCLIP    |
                                                  CONTROLBOX )
ClassDef(  STATUSBAR,   TEXTBOX, df_statusbar_wndproc,   NOCLIP     )
ClassDef(  VALUEBOX,    EDITBOX, df_valuebox_wndproc,    0          )

/*
 *  ========> Add new classes here <========
 */

/* ---------- pseudo classes to create enums, etc. ---------- */
ClassDef(  TITLEBAR,    -1,      NULL,            0          )
ClassDef(  DUMMY,       -1,      NULL,            HASBORDER  )

    // clang-format on
