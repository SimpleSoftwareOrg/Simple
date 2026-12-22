#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_output/run_output.h"

enum {
    TEXT_TAB = 0x09,
    TEXT_RETURN = 0x0d,
    TEXT_ESC = 0x1b,
    TEXT_SPACE = 0x20,
    TEXT_FINAL_FIRST = 0x40,
    TEXT_CSI_OPEN = 0x5b,
    TEXT_FINAL_LAST = 0x7e,
    TEXT_DELETE = 0x7f,
    TEXT_REPLACEMENT_BYTES = 3
};

enum {
    UTF_CONT_FIRST = 0x80,
    UTF_F4_HIGH = 0x8f,
    UTF_F0_LOW = 0x90,
    UTF_ED_HIGH = 0x9f,
    UTF_E0_LOW = 0xa0,
    UTF_CONT_LAST = 0xbf,
    UTF_TWO_FIRST = 0xc2,
    UTF_TWO_LAST = 0xdf,
    UTF_E0 = 0xe0,
    UTF_E1 = 0xe1,
    UTF_EC = 0xec,
    UTF_ED = 0xed,
    UTF_EE = 0xee,
    UTF_EF = 0xef,
    UTF_F0 = 0xf0,
    UTF_F1 = 0xf1,
    UTF_F3 = 0xf3,
    UTF_F4 = 0xf4,
    UTF_TAIL_ONE = 1,
    UTF_TAIL_TWO = 2,
    UTF_TAIL_THREE = 3
};

enum { ESCAPE_NONE = 0, ESCAPE_SEEN = 1, ESCAPE_CSI = 2 };

typedef struct utf_lead {
    uint8_t first;
    uint8_t last;
    uint8_t tail;
    uint8_t low;
    uint8_t high;
} utf_lead;

static const utf_lead utf_leads[] = {
    {UTF_TWO_FIRST, UTF_TWO_LAST, UTF_TAIL_ONE, UTF_CONT_FIRST, UTF_CONT_LAST},
    {UTF_E0, UTF_E0, UTF_TAIL_TWO, UTF_E0_LOW, UTF_CONT_LAST},
    {UTF_E1, UTF_EC, UTF_TAIL_TWO, UTF_CONT_FIRST, UTF_CONT_LAST},
    {UTF_ED, UTF_ED, UTF_TAIL_TWO, UTF_CONT_FIRST, UTF_ED_HIGH},
    {UTF_EE, UTF_EF, UTF_TAIL_TWO, UTF_CONT_FIRST, UTF_CONT_LAST},
    {UTF_F0, UTF_F0, UTF_TAIL_THREE, UTF_F0_LOW, UTF_CONT_LAST},
    {UTF_F1, UTF_F3, UTF_TAIL_THREE, UTF_CONT_FIRST, UTF_CONT_LAST},
    {UTF_F4, UTF_F4, UTF_TAIL_THREE, UTF_CONT_FIRST, UTF_F4_HIGH},
};

static const char text_replacement[] = "\xef\xbf\xbd";
static const char text_mark[] = "\xe2\x80\xa6";
static const char text_newline[] = "\n";

_Static_assert(sizeof text_mark - 1u == RUN_OUTPUT_MARK_BYTES, "the mark is three bytes");
_Static_assert(sizeof text_replacement - 1u == TEXT_REPLACEMENT_BYTES, "U+FFFD is three bytes");

static void put_raw(run_output_text *text, const void *bytes, uint32_t len) {
    if (len > text->cap - text->used) return;
    memcpy(text->bytes + text->used, bytes, len);
    text->used += len;
}

static void put_char(run_output_text *text, const void *bytes, uint32_t len) {
    if (text->long_line || text->used - text->line_start + len > RUN_OUTPUT_LINE_MAX) {
        text->long_line = true;
        return;
    }
    put_raw(text, bytes, len);
}

static void put_replacement(run_output_text *text) {
    put_char(text, text_replacement, TEXT_REPLACEMENT_BYTES);
}

void run_output_text_start(run_output_text *text, unsigned char *bytes, uint32_t cap) {
    memset(text, 0, sizeof *text);
    text->bytes = bytes;
    text->cap = bytes == NULL ? 0u : cap;
}

static bool escape_step(run_output_text *text, uint8_t byte) {
    bool printable = byte >= TEXT_SPACE && byte < TEXT_DELETE;
    if (text->escape == ESCAPE_SEEN) {
        text->escape = byte == TEXT_CSI_OPEN ? ESCAPE_CSI : ESCAPE_NONE;
        return printable;
    }
    if (byte >= TEXT_SPACE && byte < TEXT_FINAL_FIRST) return true;
    text->escape = ESCAPE_NONE;
    return byte >= TEXT_FINAL_FIRST && byte <= TEXT_FINAL_LAST;
}

static bool lead_step(run_output_text *text, uint8_t byte) {
    for (size_t index = 0; index < sizeof utf_leads / sizeof utf_leads[0]; index++) {
        const utf_lead *lead = &utf_leads[index];
        if (byte < lead->first || byte > lead->last) continue;
        text->pending[0] = byte;
        text->pending_len = 1;
        text->need = lead->tail;
        text->low = lead->low;
        text->high = lead->high;
        return true;
    }
    return false;
}

static bool continue_step(run_output_text *text, uint8_t byte) {
    if (byte < text->low || byte > text->high) {
        text->need = 0;
        text->pending_len = 0;
        put_replacement(text);
        return false;
    }
    text->pending[text->pending_len] = byte;
    text->pending_len++;
    text->low = UTF_CONT_FIRST;
    text->high = UTF_CONT_LAST;
    text->need--;
    if (text->need == 0u) put_char(text, text->pending, text->pending_len);
    return true;
}

static void start_step(run_output_text *text, uint8_t byte) {
    if (byte == TEXT_ESC) {
        text->escape = ESCAPE_SEEN;
        return;
    }
    if (byte == TEXT_RETURN) return;
    if (byte == TEXT_TAB || (byte >= TEXT_SPACE && byte < TEXT_DELETE)) {
        put_char(text, &byte, 1);
        return;
    }
    if (!lead_step(text, byte)) put_replacement(text);
}

void run_output_text_byte(run_output_text *text, uint8_t byte) {
    if (text->escape != ESCAPE_NONE && escape_step(text, byte)) return;
    if (text->need > 0u && continue_step(text, byte)) return;
    start_step(text, byte);
}

void run_output_text_end(run_output_text *text, bool cut) {
    if (text->need > 0u) put_replacement(text);
    if (cut || text->long_line) put_raw(text, text_mark, RUN_OUTPUT_MARK_BYTES);
    put_raw(text, text_newline, sizeof text_newline - 1u);
    text->line_start = text->used;
    text->need = 0;
    text->pending_len = 0;
    text->escape = ESCAPE_NONE;
    text->long_line = false;
}
