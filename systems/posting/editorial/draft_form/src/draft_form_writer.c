#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/draft_form/src/draft_form_internal.h"

enum {
    DRAFT_FORM_DIGITS_MAX = 20,
    DRAFT_FORM_DASH_BYTES = 3,
    DRAFT_FORM_UTF16_PAIR_UNITS = 2
};

static const char draft_form_digits[] = "0123456789";
static const char draft_form_hard_space[] = "\xC2\xA0";

void draft_form_put(draft_form_writer *writer, core_str_t text) {
    if (text.len == 0 || writer->full) return;
    if (text.len > writer->room - writer->used) {
        writer->full = true;
        return;
    }
    if (writer->data != NULL) memcpy(writer->data + writer->used, text.ptr, text.len);
    writer->used += text.len;
    writer->units += draft_form_units(text, writer->letters);
}

void draft_form_put_word(draft_form_writer *writer, const char *word) {
    draft_form_put(writer, core_str_from_cstr(word));
}

void draft_form_put_number(draft_form_writer *writer, uint64_t value, uint32_t digits) {
    char text[DRAFT_FORM_DIGITS_MAX];
    size_t place = sizeof text;
    uint64_t rest = value;
    while (place > 0 && (rest > 0 || sizeof text - place < digits)) {
        place -= 1u;
        text[place] = draft_form_digits[rest % CORE_DECIMAL_BASE];
        rest /= CORE_DECIMAL_BASE;
    }
    draft_form_put(writer, (core_str_t){text + place, sizeof text - place});
}

static bool draft_form_long_dash(core_str_t text, size_t offset) {
    return core_str_starts_with((core_str_t){text.ptr + offset, text.len - offset}, core_str_from_cstr("\xE2\x80\x93")) ||
           core_str_starts_with((core_str_t){text.ptr + offset, text.len - offset}, core_str_from_cstr("\xE2\x80\x94"));
}

static size_t draft_form_spaces(core_str_t text, size_t start) {
    size_t offset = start;
    while (offset < text.len) {
        core_str_t rest = {text.ptr + offset, text.len - offset};
        if (core_str_starts_with(rest, core_str_from_cstr(draft_form_hard_space))) offset += sizeof draft_form_hard_space - 1u;
        else if (rest.ptr[0] == ' ' || rest.ptr[0] == '\t' || rest.ptr[0] == '\r') offset += 1u;
        else return offset - start;
    }
    return offset - start;
}

bool draft_form_cyrillic_capital(unsigned char tail) {
    return tail >= DRAFT_FORM_CYRILLIC_CAPITAL_TAIL_FIRST && tail <= DRAFT_FORM_CYRILLIC_CAPITAL_TAIL_LAST;
}

static bool draft_form_capital(core_str_t text, size_t offset) {
    unsigned char lead;
    unsigned char next;
    if (offset >= text.len) return false;
    lead = (unsigned char)text.ptr[offset];
    if (lead >= 'A' && lead <= 'Z') return true;
    if (lead != DRAFT_FORM_CYRILLIC_LEAD || offset + 1u >= text.len) return false;
    next = (unsigned char)text.ptr[offset + 1u];
    return next == DRAFT_FORM_CYRILLIC_IO_TAIL || draft_form_cyrillic_capital(next);
}

static size_t draft_form_sentence_gap(core_str_t text, size_t offset) {
    char mark = text.ptr[offset];
    size_t spaces;
    if (mark != '.' && mark != '!' && mark != '?') return 0;
    spaces = draft_form_spaces(text, offset + 1u);
    return draft_form_capital(text, offset + 1u + spaces) ? spaces : 0;
}

static size_t draft_form_put_piece(draft_form_writer *writer, core_str_t text, size_t offset, draft_form_clean how) {
    char letter = text.ptr[offset];
    size_t gap;
    if (letter == '\r') return 1u;
    if (how != DRAFT_FORM_CLEAN_LINE && draft_form_long_dash(text, offset)) {
        draft_form_put_word(writer, "-");
        return DRAFT_FORM_DASH_BYTES;
    }
    if (how == DRAFT_FORM_CLEAN_LINE && (letter == '\n' || letter == '\t')) {
        draft_form_put_word(writer, " ");
        return 1u;
    }
    draft_form_put(writer, (core_str_t){text.ptr + offset, 1u});
    gap = how == DRAFT_FORM_CLEAN_SENTENCES ? draft_form_sentence_gap(text, offset) : 0;
    if (gap > 0) draft_form_put_word(writer, "\n");
    return 1u + gap;
}

void draft_form_put_clean(draft_form_writer *writer, core_str_t text, draft_form_clean how) {
    size_t offset = 0;
    while (offset < text.len) offset += draft_form_put_piece(writer, text, offset, how);
}

uint32_t draft_form_units(core_str_t text, bool letters) {
    uint32_t units = 0;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char lead = (unsigned char)text.ptr[index];
        if (json_utf8_continues(lead)) continue;
        units += !letters && lead >= UTF8_FOUR_BYTE_LEAD ? DRAFT_FORM_UTF16_PAIR_UNITS : 1u;
    }
    return units;
}
