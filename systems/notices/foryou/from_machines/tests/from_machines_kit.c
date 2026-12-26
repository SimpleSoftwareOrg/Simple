#include "systems/notices/foryou/from_machines/tests/from_machines_kit.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

static uint32_t kit_size_u32(size_t value) {
    uint32_t out = 0;
    memcpy(&out, &value, sizeof out);
    return out;
}

from_machines_meta from_machines_kit_meta(uint64_t source) {
    from_machines_meta meta;
    memset(&meta, 0, sizeof meta);
    meta.source = source;
    meta.source_system = 1;
    return meta;
}

void from_machines_kit_out(from_machines_out *out, uint8_t *bytes, size_t capacity) {
    out->bytes = bytes;
    out->capacity = capacity;
    out->length = 0;
}

bool from_machines_kit_clean_text(const char *text, size_t length) {
    const unsigned char *bytes = (const unsigned char *)text;
    size_t offset = 0;
    while (offset < length) {
        size_t width = json_utf8_seq_len(bytes + offset, length - offset);
        if (width == 0 || json_utf8_hidden(bytes + offset, width)) return false;
        if (bytes[offset] < 0x20u || bytes[offset] == 0x7Fu) return false;
        offset += width;
    }
    return true;
}

static bool kit_choices_match(uint16_t kind, const notice_texts *texts, uint8_t count) {
    const notice_kind_row *row = notice_kinds_by_number(kind);
    if (row == NULL || count != row->answers.count) return false;
    for (uint8_t index = 0; index < count; index++) {
        size_t want_len = strlen(row->answers.words[index]);
        if (texts->choices[index].len != want_len) return false;
        if (memcmp(texts->choices[index].bytes, row->answers.words[index], want_len) != 0) return false;
    }
    return true;
}

static bool kit_copy_texts(from_machines_view *view, const ev_bytes *tail, const notice_texts *texts) {
    if (texts->title.len > NOTICE_TITLE_MOST || texts->words.len > NOTICE_WORDS_MOST) return false;
    memcpy(view->title, texts->title.bytes, texts->title.len);
    memcpy(view->words, texts->words.bytes, texts->words.len);
    view->title_len = texts->title.len;
    view->words_len = texts->words.len;
    size_t choices_off = (size_t)view->raise.title_bytes + view->raise.words_bytes;
    memcpy(view->choices, tail->bytes + choices_off, view->raise.choices_bytes);
    view->choices_len = view->raise.choices_bytes;
    return from_machines_kit_clean_text(view->title, view->title_len) && from_machines_kit_clean_text(view->words, view->words_len);
}

bool from_machines_kit_read_raise(const from_machines_out *out, from_machines_view *view) {
    notice_texts texts;
    memset(view, 0, sizeof *view);
    if (out->length < sizeof(notice_raise) || out->length > FROM_MACHINES_RAISE_MAX) return false;
    uint32_t total = kit_size_u32(out->length);
    if (evcat_layout(&notice_raise_entry, out->bytes, total) != EVCAT_VALID) return false;
    if (evcat_values(&notice_raise_entry, out->bytes, total) != EVCAT_VALID) return false;
    memcpy(&view->raise, out->bytes, sizeof view->raise);
    if (!notice_raise_holds(&view->raise)) return false;
    ev_bytes tail = {.bytes = out->bytes + sizeof(notice_raise), .len = kit_size_u32(out->length - sizeof(notice_raise))};
    if (!notice_texts_read(&view->raise, tail, &texts)) return false;
    if (!kit_copy_texts(view, &tail, &texts)) return false;
    if (view->raise.text_seal != 0 || view->raise.words_seal != 0) return false;
    return kit_choices_match(view->raise.kind, &texts, view->raise.choices);
}

bool from_machines_kit_read_over(const from_machines_out *out, from_machines_view *view) {
    memset(view, 0, sizeof *view);
    if (out->length != FROM_MACHINES_OVER_BYTES) return false;
    uint32_t total = kit_size_u32(out->length);
    if (evcat_layout(&notice_over_entry, out->bytes, total) != EVCAT_VALID) return false;
    if (evcat_values(&notice_over_entry, out->bytes, total) != EVCAT_VALID) return false;
    memcpy(&view->over, out->bytes, sizeof view->over);
    return true;
}

bool from_machines_kit_contains(const char *hay, const char *needle) {
    return strstr(hay, needle) != NULL;
}

void from_machines_kit_hex(const uint8_t subject[NOTICE_SUBJECT_BYTES], char out[NOTICE_SUBJECT_BYTES * 2 + 1]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < NOTICE_SUBJECT_BYTES; index++) {
        out[index * 2] = digits[(subject[index] >> 4) & 0x0Fu];
        out[index * 2 + 1] = digits[subject[index] & 0x0Fu];
    }
    out[NOTICE_SUBJECT_BYTES * 2] = '\0';
}
