#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/draft_text/draft_text.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

enum {
    DRAFT_TEXT_DECIMAL_MAX = 20,
    DRAFT_TEXT_CENTS_PER_EURO = 100,
    DRAFT_TEXT_CENT_DIGITS = 2
};

typedef struct draft_text_text_buf {
    char *data;
    size_t cap;
    size_t used;
    bool first_section;
} draft_text_text_buf;

static const char DRAFT_TEXT_DECIMAL_DIGITS[CORE_DECIMAL_BASE] = "0123456789";
static const char DRAFT_TEXT_SECTION_GAP[] = "\n\n";

static void draft_text_append_raw(draft_text_text_buf *buf, const char *bytes, size_t len) {
    size_t room;
    size_t copy;
    if (buf->used >= buf->cap || len == 0) return;
    room = buf->cap - buf->used;
    copy = len < room ? len : room;
    memcpy(buf->data + buf->used, bytes, copy);
    buf->used += copy;
}

static void draft_text_append_word(draft_text_text_buf *buf, const char *word) {
    draft_text_append_raw(buf, word, strlen(word));
}

static void draft_text_append_utf8(draft_text_text_buf *buf, const char *bytes, size_t len, size_t max_len) {
    size_t room = buf->used < buf->cap ? buf->cap - buf->used : 0;
    size_t safe = posting_utf8_prefix(bytes, len <= max_len ? len : max_len, room);
    if (safe > 0) draft_text_append_raw(buf, bytes, safe);
}

static void draft_text_begin_section(draft_text_text_buf *buf) {
    if (buf->first_section) {
        buf->first_section = false;
        return;
    }
    draft_text_append_word(buf, DRAFT_TEXT_SECTION_GAP);
}

static void draft_text_append_lineup(draft_text_text_buf *buf, const draft_text_slice *djs, size_t name_cap) {
    size_t safe = posting_utf8_prefix(djs->bytes, djs->len <= djs->cap ? djs->len : djs->cap, djs->cap);
    size_t start = 0;
    bool first = true;
    if (safe == 0) return;
    draft_text_begin_section(buf);
    draft_text_append_word(buf, "Lineup: ");
    for (size_t index = 0; index <= safe; index++) {
        if (index < safe && djs->bytes[index] != '\n') continue;
        if (index > start) {
            if (!first) draft_text_append_word(buf, ", ");
            draft_text_append_utf8(buf, djs->bytes + start, index - start, name_cap);
            first = false;
        }
        start = index + 1u;
    }
}

static size_t draft_text_format_u64(uint64_t value, char out[DRAFT_TEXT_DECIMAL_MAX]) {
    char temp[DRAFT_TEXT_DECIMAL_MAX];
    size_t count = 0;
    if (value == 0) {
        out[0] = '0';
        return 1u;
    }
    while (value > 0 && count < sizeof temp) {
        temp[count] = DRAFT_TEXT_DECIMAL_DIGITS[value % CORE_DECIMAL_BASE];
        count += 1u;
        value /= CORE_DECIMAL_BASE;
    }
    for (size_t index = 0; index < count; index++) out[index] = temp[count - 1u - index];
    return count;
}

static void draft_text_append_price(draft_text_text_buf *buf, int64_t price) {
    char digits[DRAFT_TEXT_DECIMAL_MAX];
    uint64_t cents;
    uint64_t rest;
    if (price <= 0) {
        draft_text_append_word(buf, "free");
        return;
    }
    cents = (uint64_t)price;
    rest = cents % DRAFT_TEXT_CENTS_PER_EURO;
    draft_text_append_raw(buf, digits, draft_text_format_u64(cents / DRAFT_TEXT_CENTS_PER_EURO, digits));
    draft_text_append_word(buf, ".");
    digits[0] = DRAFT_TEXT_DECIMAL_DIGITS[rest / CORE_DECIMAL_BASE];
    digits[1] = DRAFT_TEXT_DECIMAL_DIGITS[rest % CORE_DECIMAL_BASE];
    draft_text_append_raw(buf, digits, DRAFT_TEXT_CENT_DIGITS);
    draft_text_append_word(buf, " EUR");
}

static void draft_text_append_ticket_row(draft_text_text_buf *buf, const draft_text_ticket *ticket, bool use_bg) {
    const draft_text_slice *name = use_bg ? &ticket->name_bg : &ticket->name_en;
    draft_text_append_word(buf, "\n- ");
    if (name->len > 0) draft_text_append_utf8(buf, name->bytes, name->len, name->cap);
    else draft_text_append_word(buf, "ticket");
    draft_text_append_word(buf, ": ");
    draft_text_append_price(buf, ticket->price);
    if (ticket->per_couple != 0) draft_text_append_word(buf, " (per couple)");
}

static void draft_text_append_tickets(draft_text_text_buf *buf, const draft_text_input *input, bool use_bg) {
    draft_text_ticket ticket;
    uint8_t count = input->has_tickets != 0 ? input->ticket_count : 0;
    if (count == 0) return;
    if (count > DRAFT_TEXT_TICKETS_MAX) count = DRAFT_TEXT_TICKETS_MAX;
    draft_text_begin_section(buf);
    draft_text_append_word(buf, "Tickets:");
    for (uint8_t index = 0; index < count; index++) {
        input->ticket_of(input->context, index, &ticket);
        draft_text_append_ticket_row(buf, &ticket, use_bg);
    }
}

static size_t draft_text_build_cut_suffix(uint16_t mask, char suffix[DRAFT_TEXT_SUFFIX_MAX]) {
    static const char *const cut_names[] = {
        "djs", "description_en", "description_bg", "short_description_en",
        "short_description_bg", "dress_code", "dress_code_bg", "tickets", "images"};
    draft_text_text_buf buf = {.data = suffix, .cap = DRAFT_TEXT_SUFFIX_MAX, .used = 0, .first_section = true};
    bool first = true;
    if (mask == 0) return 0;
    draft_text_append_word(&buf, "Cut: ");
    for (uint16_t bit = 0; bit < sizeof cut_names / sizeof cut_names[0]; bit++) {
        if (((mask >> bit) & 1u) == 0) continue;
        if (!first) draft_text_append_word(&buf, ", ");
        draft_text_append_word(&buf, cut_names[bit]);
        first = false;
    }
    return buf.used;
}

static void draft_text_append_lang_body(draft_text_text_buf *buf, const draft_text_input *input, bool use_bg) {
    const draft_text_slice *teaser = use_bg ? &input->short_description_bg : &input->short_description_en;
    const draft_text_slice *description = use_bg ? &input->description_bg : &input->description_en;
    if (teaser->len > 0) {
        draft_text_begin_section(buf);
        draft_text_append_utf8(buf, teaser->bytes, teaser->len, teaser->cap);
    }
    if (description->len > 0) {
        draft_text_begin_section(buf);
        draft_text_append_utf8(buf, description->bytes, description->len, description->cap);
    }
}

static void draft_text_append_dress(draft_text_text_buf *buf, const draft_text_input *input, bool use_bg) {
    const draft_text_slice *dress = use_bg ? &input->dress_code_bg : &input->dress_code;
    if (dress->len == 0) return;
    draft_text_begin_section(buf);
    draft_text_append_word(buf, "Dress code: ");
    draft_text_append_utf8(buf, dress->bytes, dress->len, dress->cap);
}

static uint16_t draft_text_clamp_u16_len(size_t value) {
    uint16_t result = 0;
    if (value > EDITORIAL_TEXT_MAX) return EDITORIAL_TEXT_MAX;
    memcpy(&result, &value, sizeof result);
    return result;
}

static void draft_text_append_event_body(draft_text_text_buf *buf, const draft_text_input *input, bool use_bg) {
    if (input->name.len > 0) {
        draft_text_begin_section(buf);
        draft_text_append_utf8(buf, input->name.bytes, input->name.len, input->name.cap);
    }
    if (input->has_content != 0) draft_text_append_lang_body(buf, input, use_bg);
    if (input->has_content != 0) draft_text_append_lineup(buf, &input->djs, input->dj_name_cap);
    if (input->has_content != 0) draft_text_append_dress(buf, input, use_bg);
    draft_text_append_tickets(buf, input, use_bg);
}

uint16_t draft_text_assemble(const draft_text_input *input, const char lang[EDITORIAL_LANG_BYTES],
                             char out[EDITORIAL_TEXT_MAX], char suffix[DRAFT_TEXT_SUFFIX_MAX]) {
    size_t cut_len;
    size_t reserve;
    size_t body_cap;
    draft_text_text_buf buf;
    if (input == NULL || lang == NULL || out == NULL || suffix == NULL) return 0;
    if (input->ticket_of == NULL || input->image_of == NULL) return 0;
    cut_len = draft_text_build_cut_suffix(input->cut_mask, suffix);
    reserve = cut_len > 0 ? cut_len + sizeof DRAFT_TEXT_SECTION_GAP - 1u : 0;
    body_cap = reserve < EDITORIAL_TEXT_MAX ? EDITORIAL_TEXT_MAX - reserve : 0;
    buf = (draft_text_text_buf){.data = out, .cap = body_cap, .used = 0, .first_section = true};
    draft_text_append_event_body(&buf, input, drafting_is_bg(lang));
    buf.used = posting_utf8_prefix(out, buf.used, body_cap);
    if (cut_len > 0) {
        buf.cap = EDITORIAL_TEXT_MAX;
        draft_text_begin_section(&buf);
        draft_text_append_raw(&buf, suffix, cut_len);
    }
    return draft_text_clamp_u16_len(buf.used);
}
