#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/cases/cases_export/src/cases_export_paper_parts.h"

enum { HEX_BASE = 16, NIBBLE_BITS = 4, LOW_NIBBLE = 15, CODE_DIGITS = 4, LONG_DIGITS = 6, LAST_SHORT_CODE = 0xFFFF };

enum { TWO_LEAD_MASK = 0x1F, THREE_LEAD_MASK = 0x0F, FOUR_LEAD_MASK = 0x07 };

typedef struct code_range {
    uint32_t first;
    uint32_t last;
} code_range;

typedef struct glyph {
    uint32_t code;
    uint32_t bytes;
    bool valid;
} glyph;

static const char hex_digits[] = "0123456789ABCDEF";
static const char hash_digits[] = "0123456789abcdef";
static const uint32_t lead_masks[] = {0, 0, TWO_LEAD_MASK, THREE_LEAD_MASK, FOUR_LEAD_MASK};
static const code_range hidden_codes[] = {{0, 8},           {10, 31},         {127, 159},       {0xAD, 0xAD},     {0x061C, 0x061C},
                                          {0x180E, 0x180E}, {0x200B, 0x200B}, {0x200E, 0x200F}, {0x2028, 0x202E}, {0x2060, 0x206F},
                                          {0xFEFF, 0xFEFF}, {0xFFF9, 0xFFFB}, {0xE0000, 0xE007F}};

static bool hidden(uint32_t code) {
    for (uint32_t index = 0; index < sizeof hidden_codes / sizeof hidden_codes[0]; index++) {
        if (code >= hidden_codes[index].first && code <= hidden_codes[index].last) return true;
    }
    return false;
}

static glyph glyph_at(core_str_t text, size_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr + place;
    size_t length = json_utf8_seq_len(bytes, text.len - place);
    glyph read = {.code = bytes[0], .bytes = 1, .valid = length != 0u};
    if (length < UTF8_MULTIBYTE_MIN_LENGTH) return read;
    read.code = bytes[0] & lead_masks[length];
    for (size_t index = 1; index < length; index++) read.code = read.code << UTF8_CONTINUATION_BITS | (bytes[index] & UTF8_CONTINUATION_MASK);
    read.bytes = length & UINT32_MAX;
    return read;
}

static void put_mark(core_buf_t *out, const glyph *read) {
    char shown[LONG_DIGITS];
    uint32_t digits = read->code > LAST_SHORT_CODE ? LONG_DIGITS : CODE_DIGITS;
    for (uint32_t index = 0; index < digits; index++) {
        shown[index] = hex_digits[read->code >> (NIBBLE_BITS * (digits - 1u - index)) & LOW_NIBBLE];
    }
    core_buf_put_str(out, core_str_from_cstr(read->valid ? "[U+" : "[byte "));
    core_buf_put(out, shown, digits);
    core_buf_put_char(out, ']');
}

static void put_span(core_buf_t *out, core_str_t text) {
    for (size_t place = 0; place < text.len;) {
        glyph read = glyph_at(text, place);
        if (!read.valid || hidden(read.code)) {
            put_mark(out, &read);
        } else {
            core_buf_put(out, text.ptr + place, read.bytes);
        }
        place += read.bytes;
    }
}

static size_t fitting(core_str_t line, uint32_t width) {
    size_t place = 0;
    size_t after_space = 0;
    for (uint32_t shown = 0; shown < width && place < line.len; shown++) {
        place += glyph_at(line, place).bytes;
        if (line.ptr[place - 1u] == ' ') after_space = place;
    }
    return place < line.len && after_space > 0u ? after_space : place;
}

static void put_wrapped(cases_export_paper *paper, core_str_t line) {
    const char *mark = line.len > 0u ? "| " : "|";
    do {
        size_t bytes = fitting(line, CASES_EXPORT_PAPER_WIDTH);
        core_buf_put_str(&paper->out, core_str_from_cstr(mark));
        put_span(&paper->out, (core_str_t){line.ptr, bytes});
        cases_export_paper_line(paper, "");
        line = (core_str_t){line.ptr + bytes, line.len - bytes};
        mark = "|+ ";
    } while (line.len > 0u);
}

void cases_export_paper_short(cases_export_paper *paper, core_str_t text) {
    size_t bytes = fitting(text, CASES_EXPORT_PAPER_SHORT);
    cases_export_paper_flush(paper);
    put_span(&paper->out, (core_str_t){text.ptr, bytes});
    while (bytes < text.len) {
        text = (core_str_t){text.ptr + bytes, text.len - bytes};
        bytes = fitting(text, CASES_EXPORT_PAPER_WIDTH);
        core_buf_put_str(&paper->out, core_str_from_cstr("\n|+ "));
        put_span(&paper->out, (core_str_t){text.ptr, bytes});
    }
}

void cases_export_paper_block(cases_export_paper *paper, core_str_t text) {
    size_t start = 0;
    cases_export_paper_flush(paper);
    if (text.len == 0u) return;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] != '\n') continue;
        put_wrapped(paper, (core_str_t){text.ptr + start, place - start});
        start = place + 1u;
    }
    put_wrapped(paper, (core_str_t){text.ptr + start, text.len - start});
}

void cases_export_paper_hash(cases_export_paper *paper, const uint8_t hash[CASES_HASH_BYTES]) {
    cases_export_paper_flush(paper);
    for (uint32_t place = 0; place < CASES_HASH_BYTES; place++) {
        core_buf_put_char(&paper->out, hash_digits[hash[place] >> NIBBLE_BITS]);
        core_buf_put_char(&paper->out, hash_digits[hash[place] & LOW_NIBBLE]);
    }
}
