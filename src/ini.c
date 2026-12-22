/* ------------- ini.c ------------- */
/*
 * Simple INI-file parser and serializer.
 *
 * A df_ini is an ordered list of sections, each an ordered list of
 * name=value properties. Section and property indices are stable only
 * until a removal; lookups by name (df_ini_find_*) are the portable
 * way to address entries. Names and values up to 31/63 bytes are kept
 * inline; longer strings spill to the heap automatically.
 *
 * df_ini_save writes the document into a caller buffer (or, with
 * data == NULL, just returns the required size including the NUL).
 */

#include "ini.h"
#include "dfalloc.h"
#include <stdlib.h>
#include <string.h>

#define INI_INITIAL_CAPACITY 256
#define INI_SECTION_NAME_SMALL 32
#define INI_PROPERTY_NAME_SMALL 32
#define INI_PROPERTY_VALUE_SMALL 64

struct df_ini_section {
    char name[INI_SECTION_NAME_SMALL];
    char *name_large;
};

struct df_ini_property {
    int section;
    char name[INI_PROPERTY_NAME_SMALL];
    char *name_large;
    char value[INI_PROPERTY_VALUE_SMALL];
    char *value_large;
};

struct df_ini {
    struct df_ini_section *sections;
    int section_capacity;
    int section_count;

    struct df_ini_property *properties;
    int property_capacity;
    int property_count;
};

static int df_ini_strnicmp(const char *a, const char *b, size_t n)
{
#ifdef _WIN32
    return strnicmp(a, b, n);
#else
    return strncasecmp(a, b, n);
#endif
}

static const char *df_ini_section_str(const struct df_ini_section *s)
{
    return s->name_large ? s->name_large : s->name;
}

static const char *df_ini_property_name_str(const struct df_ini_property *p)
{
    return p->name_large ? p->name_large : p->name;
}

static const char *df_ini_property_value_str(const struct df_ini_property *p)
{
    return p->value_large ? p->value_large : p->value;
}

/* store src into the small/large string pair; frees any previous *large.
   len <= 0 means src is NUL-terminated and strlen is used. */
static void df_ini_str_set(char *small, size_t small_size, char **large,
                           const char *src, int len)
{
    if (len <= 0)
        len = (int) strlen(src);
    free(*large);
    *large = NULL;
    if ((size_t) len + 1 >= small_size) {
        *large = df_malloc((size_t) len + 1);
        memcpy(*large, src, (size_t) len);
        (*large)[len] = '\0';
    } else {
        memcpy(small, src, (size_t) len);
        small[len] = '\0';
    }
}

/* index of the 'property'-th property belonging to 'section',
   or DF_INI_NOT_FOUND */
static int df_ini_property_index(const df_ini *ini, int section, int property)
{
    int i, p;

    if (ini && section >= 0 && section < ini->section_count) {
        p = 0;
        for (i = 0; i < ini->property_count; ++i) {
            if (ini->properties[i].section == section) {
                if (p == property)
                    return i;
                ++p;
            }
        }
    }
    return DF_INI_NOT_FOUND;
}

/* ---------------- lifecycle ---------------- */

df_ini *df_ini_create(void)
{
    df_ini *ini = df_malloc(sizeof(*ini));

    ini->sections = df_malloc(INI_INITIAL_CAPACITY * sizeof(*ini->sections));
    ini->section_capacity = INI_INITIAL_CAPACITY;
    ini->section_count = 1; /* section 0 is the global section */
    ini->sections[0].name[0] = '\0';
    ini->sections[0].name_large = NULL;

    ini->properties = df_malloc(INI_INITIAL_CAPACITY * sizeof(*ini->properties));
    ini->property_capacity = INI_INITIAL_CAPACITY;
    ini->property_count = 0;

    return ini;
}

df_ini *df_ini_load(const char *data)
{
    df_ini *ini = df_ini_create();
    const char *ptr = data;
    int s = 0;

    if (ptr) {
        while (*ptr) {
            const char *start, *start2;
            int l;

            /* trim leading whitespace */
            while (*ptr && *ptr <= ' ')
                ++ptr;
            if (!*ptr)
                break;

            if (*ptr == ';') {                          /* comment */
                while (*ptr && *ptr != '\n')
                    ++ptr;
            } else if (*ptr == '[') {                   /* section */
                ++ptr;
                start = ptr;
                while (*ptr && *ptr != ']' && *ptr != '\n')
                    ++ptr;
                if (*ptr == ']') {
                    s = df_ini_section_add(ini, start, (int) (ptr - start));
                    ++ptr;
                }
            } else {                                    /* property */
                start = ptr;
                while (*ptr && *ptr != '=' && *ptr != '\n')
                    ++ptr;
                if (*ptr == '=') {
                    l = (int) (ptr - start);
                    ++ptr;
                    while (*ptr && *ptr <= ' ' && *ptr != '\n')
                        ++ptr;
                    start2 = ptr;
                    while (*ptr && *ptr != '\n')
                        ++ptr;
                    while (ptr >= start2 && *(--ptr) <= ' ')
                        ;
                    ++ptr;
                    if (ptr == start2)
                        df_ini_property_add(ini, s, start, l, "", 1);
                    else
                        df_ini_property_add(ini, s, start, l, start2,
                                            (int) (ptr - start2));
                }
            }
        }
    }
    return ini;
}

int df_ini_save(const df_ini *ini, char *data, int size)
{
    int s, p, i, pos;

    if (!ini)
        return 0;

    pos = 0;
    for (s = 0; s < ini->section_count; ++s) {
        const char *n = df_ini_section_str(&ini->sections[s]);
        int l = (int) strlen(n);

        if (l > 0) {
            if (data && pos < size)
                data[pos] = '[';
            ++pos;
            for (i = 0; i < l; ++i) {
                if (data && pos < size)
                    data[pos] = n[i];
                ++pos;
            }
            if (data && pos < size)
                data[pos] = ']';
            ++pos;
            if (data && pos < size)
                data[pos] = '\n';
            ++pos;
        }

        for (p = 0; p < ini->property_count; ++p) {
            if (ini->properties[p].section == s) {
                const struct df_ini_property *prop = &ini->properties[p];

                n = df_ini_property_name_str(prop);
                l = (int) strlen(n);
                for (i = 0; i < l; ++i) {
                    if (data && pos < size)
                        data[pos] = n[i];
                    ++pos;
                }
                if (data && pos < size)
                    data[pos] = '=';
                ++pos;
                n = df_ini_property_value_str(prop);
                l = (int) strlen(n);
                for (i = 0; i < l; ++i) {
                    if (data && pos < size)
                        data[pos] = n[i];
                    ++pos;
                }
                if (data && pos < size)
                    data[pos] = '\n';
                ++pos;
            }
        }

        if (pos > 0) {
            if (data && pos < size)
                data[pos] = '\n';
            ++pos;
        }
    }

    if (data && pos < size)
        data[pos] = '\0';
    ++pos;
    return pos;
}

void df_ini_destroy(df_ini *ini)
{
    int i;

    if (!ini)
        return;
    for (i = 0; i < ini->property_count; ++i) {
        free(ini->properties[i].value_large);
        free(ini->properties[i].name_large);
    }
    for (i = 0; i < ini->section_count; ++i)
        free(ini->sections[i].name_large);
    free(ini->properties);
    free(ini->sections);
    free(ini);
}

/* ---------------- queries ---------------- */

int df_ini_section_count(const df_ini *ini)
{
    return ini ? ini->section_count : 0;
}

const char *df_ini_section_name(const df_ini *ini, int section)
{
    if (ini && section >= 0 && section < ini->section_count)
        return df_ini_section_str(&ini->sections[section]);
    return NULL;
}

int df_ini_property_count(const df_ini *ini, int section)
{
    int i, count = 0;

    if (ini) {
        for (i = 0; i < ini->property_count; ++i)
            if (ini->properties[i].section == section)
                ++count;
    }
    return count;
}

const char *df_ini_property_name(const df_ini *ini, int section, int property)
{
    int p;

    if (ini && section >= 0 && section < ini->section_count) {
        p = df_ini_property_index(ini, section, property);
        if (p != DF_INI_NOT_FOUND)
            return df_ini_property_name_str(&ini->properties[p]);
    }
    return NULL;
}

const char *df_ini_property_value(const df_ini *ini, int section, int property)
{
    int p;

    if (ini && section >= 0 && section < ini->section_count) {
        p = df_ini_property_index(ini, section, property);
        if (p != DF_INI_NOT_FOUND)
            return df_ini_property_value_str(&ini->properties[p]);
    }
    return NULL;
}

int df_ini_find_section(const df_ini *ini, const char *name, int name_length)
{
    int i;

    if (ini && name) {
        if (name_length <= 0)
            name_length = (int) strlen(name);
        for (i = 0; i < ini->section_count; ++i) {
            const char *other = df_ini_section_str(&ini->sections[i]);
            if (strlen(other) == (size_t) name_length &&
                    df_ini_strnicmp(name, other, (size_t) name_length) == 0)
                return i;
        }
    }
    return DF_INI_NOT_FOUND;
}

int df_ini_find_property(const df_ini *ini, int section, const char *name, int name_length)
{
    int i, c;

    if (ini && name && section >= 0 && section < ini->section_count) {
        if (name_length <= 0)
            name_length = (int) strlen(name);
        c = 0;
        for (i = 0; i < ini->property_count; ++i) {
            if (ini->properties[i].section == section) {
                const char *other = df_ini_property_name_str(&ini->properties[i]);
                if (strlen(other) == (size_t) name_length &&
                        df_ini_strnicmp(name, other, (size_t) name_length) == 0)
                    return c;
                ++c;
            }
        }
    }
    return DF_INI_NOT_FOUND;
}

/* ---------------- mutation ---------------- */

int df_ini_section_add(df_ini *ini, const char *name, int length)
{
    if (ini && name) {
        if (length <= 0)
            length = (int) strlen(name);
        if (ini->section_count >= ini->section_capacity) {
            ini->section_capacity *= 2;
            ini->sections = df_realloc(ini->sections,
                ini->section_capacity * sizeof(*ini->sections));
        }
        struct df_ini_section *s = &ini->sections[ini->section_count];
        s->name_large = NULL;
        df_ini_str_set(s->name, sizeof(s->name), &s->name_large, name, length);
        return ini->section_count++;
    }
    return DF_INI_NOT_FOUND;
}

void df_ini_property_add(df_ini *ini, int section, const char *name,
                         int name_length, const char *value, int value_length)
{
    struct df_ini_property *prop;

    if (!ini || !name || section < 0 || section >= ini->section_count)
        return;
    if (name_length <= 0)
        name_length = (int) strlen(name);
    if (value_length <= 0)
        value_length = (int) strlen(value);

    if (ini->property_count >= ini->property_capacity) {
        ini->property_capacity *= 2;
        ini->properties = df_realloc(ini->properties,
            ini->property_capacity * sizeof(*ini->properties));
    }

    prop = &ini->properties[ini->property_count];
    prop->section = section;
    prop->name_large = NULL;
    prop->value_large = NULL;
    df_ini_str_set(prop->name, sizeof(prop->name), &prop->name_large,
                   name, name_length);
    df_ini_str_set(prop->value, sizeof(prop->value), &prop->value_large,
                   value, value_length);
    ++ini->property_count;
}

void df_ini_section_remove(df_ini *ini, int section)
{
    int p;

    if (ini && section >= 0 && section < ini->section_count) {
        free(ini->sections[section].name_large);
        for (p = ini->property_count - 1; p >= 0; --p) {
            if (ini->properties[p].section == section) {
                free(ini->properties[p].value_large);
                free(ini->properties[p].name_large);
                ini->properties[p] = ini->properties[--ini->property_count];
            }
        }
        ini->sections[section] = ini->sections[--ini->section_count];
        for (p = 0; p < ini->property_count; ++p)
            if (ini->properties[p].section == ini->section_count)
                ini->properties[p].section = section;
    }
}

void df_ini_property_remove(df_ini *ini, int section, int property)
{
    int p;

    if (ini && section >= 0 && section < ini->section_count) {
        p = df_ini_property_index(ini, section, property);
        if (p != DF_INI_NOT_FOUND) {
            free(ini->properties[p].value_large);
            free(ini->properties[p].name_large);
            ini->properties[p] = ini->properties[--ini->property_count];
        }
    }
}

void df_ini_section_name_set(df_ini *ini, int section, const char *name, int length)
{
    if (ini && name && section >= 0 && section < ini->section_count)
        df_ini_str_set(ini->sections[section].name,
            sizeof(ini->sections[0].name),
            &ini->sections[section].name_large, name, length);
}

void df_ini_property_name_set(df_ini *ini, int section, int property,
                              const char *name, int length)
{
    int p;

    if (ini && name && section >= 0 && section < ini->section_count) {
        p = df_ini_property_index(ini, section, property);
        if (p != DF_INI_NOT_FOUND)
            df_ini_str_set(ini->properties[p].name,
                sizeof(ini->properties[0].name),
                &ini->properties[p].name_large, name, length);
    }
}

void df_ini_property_value_set(df_ini *ini, int section, int property,
                               const char *value, int length)
{
    int p;

    if (ini && value && section >= 0 && section < ini->section_count) {
        p = df_ini_property_index(ini, section, property);
        if (p != DF_INI_NOT_FOUND)
            df_ini_str_set(ini->properties[p].value,
                sizeof(ini->properties[0].value),
                &ini->properties[p].value_large, value, length);
    }
}
