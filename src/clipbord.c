/* ----------- clipbord.c ------------ */
/*
 * Clipboard bridge to the native OS clipboard via platform.
 *
 * D-Flat text is 8-bit CP437; the OS clipboard exchanges UTF-8, so all
 * text is converted at this boundary. There is no internal clipboard
 * state - the OS clipboard is the single source of truth, which lets
 * D-Flat applications exchange text with any other application.
 */
#include "dflat.h"
/* Declarations only: the platform layer is implemented in platform.c;
   plain prototypes avoid C99 inline-declaration warnings. */
#include "platform.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* CP437 glyphs 0x80-0xFF mapped to Unicode code points */
static const unsigned short cp437_hi[128] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5, 0x00C9, 0x00E6, 0x00C6,
    0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192, 0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1,
    0x00AA, 0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB, 0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555,
    0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510, 0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566,
    0x2560, 0x2550, 0x256C, 0x2567, 0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590,
    0x2580, 0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4, 0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229, 0x2261, 0x00B1,
    0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0};

/* reverse map (Unicode -> CP437), built once, sorted by code point */
static unsigned short rev_cp[128];
static unsigned char rev_byte[128];
static int rev_ready = false;

static void BuildReverseMap(void) {
    int i, j;
    for (i = 0; i < 128; i++) {
        rev_cp[i] = cp437_hi[i];
        rev_byte[i] = (unsigned char)(i + 0x80);
    }
    for (i = 1; i < 128; i++) {
        unsigned short c = rev_cp[i];
        unsigned char b = rev_byte[i];
        for (j = i; j > 0 && rev_cp[j - 1] > c; j--) {
            rev_cp[j] = rev_cp[j - 1];
            rev_byte[j] = rev_byte[j - 1];
        }
        rev_cp[j] = c;
        rev_byte[j] = b;
    }
    rev_ready = true;
}

static int CpToCp437(unsigned int cp) {
    int lo = 0, hi = 127;
    if (!rev_ready)
        BuildReverseMap();
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (rev_cp[mid] == cp)
            return rev_byte[mid];
        if (rev_cp[mid] < cp)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

/* Convert CP437 text to a NUL-terminated UTF-8 string (malloc'd) */
static char *Cp437ToUtf8(const char *src, size_t len, size_t *outlen) {
    char *out = df_malloc(len * 3 + 1);
    char *op = out;
    size_t i;
    for (i = 0; i < len; i++) {
        unsigned char c = (unsigned char)src[i];
        unsigned int cp = (c < 0x80) ? c : cp437_hi[c - 0x80];
        if (cp < 0x80)
            *op++ = (char)cp;
        else if (cp < 0x800) {
            *op++ = (char)(0xC0 | (cp >> 6));
            *op++ = (char)(0x80 | (cp & 0x3F));
        } else {
            *op++ = (char)(0xE0 | (cp >> 12));
            *op++ = (char)(0x80 | ((cp >> 6) & 0x3F));
            *op++ = (char)(0x80 | (cp & 0x3F));
        }
    }
    *op = '\0';
    *outlen = (size_t)(op - out);
    return out;
}

/* Convert NUL-free UTF-8 text to CP437 (malloc'd, NUL-terminated).
   CRLF/CR normalize to LF; unmapped or invalid sequences become '?'. */
static char *Utf8ToCp437(const char *src, size_t len, size_t *outlen) {
    char *out = df_malloc(len + 1);
    char *op = out;
    size_t i = 0;
    while (i < len) {
        unsigned char c = (unsigned char)src[i];
        unsigned int cp;
        size_t need, k;
        if (c < 0x80) {
            cp = c;
            need = 1;
        } else if ((c & 0xE0) == 0xC0) {
            cp = c & 0x1F;
            need = 2;
        } else if ((c & 0xF0) == 0xE0) {
            cp = c & 0x0F;
            need = 3;
        } else if ((c & 0xF8) == 0xF0) {
            cp = c & 0x07;
            need = 4;
        } else {
            cp = 0xFFFD;
            need = 1;
        }
        if (need > 1) {
            if (i + need > len) {
                cp = 0xFFFD;
                need = 1;
            } else {
                for (k = 1; k < need; k++) {
                    unsigned char cc = (unsigned char)src[i + k];
                    if ((cc & 0xC0) != 0x80) {
                        cp = 0xFFFD;
                        need = 1;
                        break;
                    }
                    cp = (cp << 6) | (cc & 0x3F);
                }
            }
        }
        i += need;
        if (cp == '\r') {
            *op++ = '\n';
            if (i < len && src[i] == '\n')
                i++;
            continue;
        }
        if (cp < 0x80)
            *op++ = (char)cp;
        else {
            int b = CpToCp437(cp);
            *op++ = (b >= 0) ? (char)b : '?';
        }
    }
    *op = '\0';
    *outlen = (size_t)(op - out);
    return out;
}

/* Clipboard calls require a live platform window; headless builds have
   none, so all clipboard operations safely no-op there. */
static bool DFClipboardReady(void) {
    return df_screen_context() != NULL && df_screen_context()->window != NULL;
}

bool df_clipboard_has_text(void) {
    DF_DataTransfer d;
    if (!DFClipboardReady())
        return false;
    return df_read_clipboard_string_ptr(NULL, 0, &d) && d.length > 1;
}

static bool DFWriteClipboardText(const char *cp437, size_t len) {
    size_t ulen;
    char *utf8;
    DF_DataTransfer dt;
    bool ok;
    if (!DFClipboardReady() || len == 0)
        return false;
    utf8 = Cp437ToUtf8(cp437, len, &ulen);
    dt.data = utf8;
    dt.length = ulen + 1;
    dt.type = DF_DATA_TEXT;
    ok = df_write_clipboard(&dt);
    free(utf8);
    return ok;
}

void df_clipboard_copy(WINDOW wnd) {
    if (df_window_text_block_marked(wnd)) {
        char *bb = df_window_text_block_begin(wnd);
        char *be = df_window_text_block_end(wnd);
        if (bb >= be) {
            bb = df_window_text_block_end(wnd);
            be = df_window_text_block_begin(wnd);
        }
        DFWriteClipboardText(bb, (size_t)(be - bb));
    }
}

void df_clipboard_copy_text(const char *text) {
    DFWriteClipboardText(text, strlen(text));
}

bool df_clipboard_paste(WINDOW wnd) {
    const DF_DataTransfer *d;
    char *txt;
    size_t len, tlen;
    bool ok = false;
    if (!DFClipboardReady())
        return false;
    d = df_read_clipboard_string();
    if (d == NULL || d->data == NULL || d->length < 2)
        return false;
    len = d->length;
    if (d->data[len - 1] == '\0')
        len--;
    if (len == 0)
        return false;
    txt = Utf8ToCp437(d->data, len, &tlen);
    if (tlen > 0 && tlen <= (size_t)UINT_MAX)
        ok = df_clipboard_paste_text(wnd, txt, (unsigned)tlen);
    free(txt);
    return ok;
}

bool df_clipboard_paste_text(WINDOW wnd, char *SaveTo, unsigned len) {
    if (SaveTo != NULL && len > 0) {
        unsigned plen = strlen(wnd->text) + len;

        if (plen <= wnd->MaxTextLength) {
            if (plen + 1 > wnd->textlen) {
                wnd->text = df_realloc(wnd->text, plen + 3);
                wnd->textlen = plen + 1;
            }
            memmove(df_window_curr_char(wnd) + len, df_window_curr_char(wnd), strlen(df_window_curr_char(wnd)) + 1);
            memmove(df_window_curr_char(wnd), SaveTo, len);
            df_textbox_build_pointers(wnd);
            wnd->TextChanged = true;
            return true;
        }
    }
    return false;
}
