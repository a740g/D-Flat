/* ---------------- ini.h ---------------- */
/* Interface for src/ini.c — declarations match its definitions. */
#ifndef INI_H
#define INI_H

#ifdef __cplusplus
extern "C" {
#endif

#define DF_INI_GLOBAL_SECTION (0)
#define DF_INI_NOT_FOUND (-1)

typedef struct df_ini df_ini;

df_ini *df_ini_create(void);
df_ini *df_ini_load(const char *data);

int df_ini_save(const df_ini *ini, char *data, int size);
void df_ini_destroy(df_ini *ini);

int df_ini_section_count(const df_ini *ini);
char const *df_ini_section_name(const df_ini *ini, int section);

int df_ini_property_count(const df_ini *ini, int section);
char const *df_ini_property_name(const df_ini *ini, int section, int property);
char const *df_ini_property_value(const df_ini *ini, int section, int property);

int df_ini_find_section(const df_ini *ini, char const *name, int name_length);
int df_ini_find_property(const df_ini *ini, int section, char const *name, int name_length);

int df_ini_section_add(df_ini *ini, char const *name, int length);
void df_ini_property_add(df_ini *ini, int section, char const *name, int name_length, char const *value, int value_length);
void df_ini_section_remove(df_ini *ini, int section);
void df_ini_property_remove(df_ini *ini, int section, int property);

void df_ini_section_name_set(df_ini *ini, int section, char const *name, int length);
void df_ini_property_name_set(df_ini *ini, int section, int property, char const *name, int length);
void df_ini_property_value_set(df_ini *ini, int section, int property, char const *value, int length);


#ifdef __cplusplus
}
#endif

#endif /* INI_H */
