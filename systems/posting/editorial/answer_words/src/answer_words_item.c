#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

enum {
    ANSWER_WORDS_ITEM_ROOM = 64,
    ANSWER_WORDS_DESK_COUNT_ROOM = 14,
    ANSWER_WORDS_QUOTE_FRAME = sizeof " \n" - 1u
};

static void put_batch_byte(char *dst, uint16_t *used, char value) {
    size_t next = (size_t)*used + 1u;
    dst[*used] = value;
    (void)posting_values_narrow_u16(next, used);
}

static void put_batch_u32(char *dst, uint16_t *used, uint32_t value) {
    char temp[10];
    size_t count = 0u;
    if (value == 0u) { put_batch_byte(dst, used, '0'); return; }
    while (value > 0u && count < sizeof temp) {
        temp[count] = "0123456789"[value % CORE_DECIMAL_BASE];
        count += 1u;
        value /= CORE_DECIMAL_BASE;
    }
    while (count > 0u) { count -= 1u; put_batch_byte(dst, used, temp[count]); }
}

static void append_batch_desk_info(char *dst, uint16_t *used, const answer_words_item *item) {
    size_t flen = strlen(item->field);
    if ((size_t)*used + flen + ANSWER_WORDS_DESK_COUNT_ROOM > EDITORIAL_POSTING_TAIL_MAX) return;
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, item->count);
    put_batch_byte(dst, used, ' ');
    for (size_t idx = 0u; idx < flen; idx++) put_batch_byte(dst, used, item->field[idx]);
}

static void append_batch_pictures(char *dst, uint16_t *used, const answer_words_item *item) {
    if (item->least == 0u) return;
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, item->count);
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, item->least);
}

static void append_batch_too_long(char *dst, uint16_t *used, const answer_words_item *item) {
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, item->count);
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, item->most);
}

static void append_batch_moved(char *dst, uint16_t *used, const answer_words_item *item) {
    char packed[POSTING_LINES_MOVED_BYTES];
    const size_t len = posting_lines_pack_moved(&item->moved, packed);
    if (len == 0) return;
    put_batch_byte(dst, used, ' ');
    for (size_t idx = 0u; idx < len; idx++) put_batch_byte(dst, used, packed[idx]);
}

static void append_batch_quote(char *dst, uint16_t *used, const answer_words_item *item) {
    if (item->quote.ptr == NULL || item->quote.len == 0u) return;
    if ((size_t)*used + item->quote.len + ANSWER_WORDS_QUOTE_FRAME > EDITORIAL_POSTING_TAIL_MAX) return;
    put_batch_byte(dst, used, ' ');
    for (size_t idx = 0u; idx < item->quote.len; idx++) {
        unsigned char byte = (unsigned char)item->quote.ptr[idx];
        char shown = item->quote.ptr[idx];
        if (core_ascii_control(byte)) shown = ' ';
        put_batch_byte(dst, used, shown);
    }
}

static void append_batch_numbers(char *dst, uint16_t *used, const answer_words_item *item) {
    if (item->reason == POSTING_REASON_DESK_UNTYPEABLE && item->field != NULL) append_batch_desk_info(dst, used, item);
    if (item->reason == POSTING_REASON_TOO_FEW_PICTURES) append_batch_pictures(dst, used, item);
    if (item->reason == POSTING_REASON_TOO_LONG && item->count > item->most) append_batch_too_long(dst, used, item);
}

static void append_batch_facts(char *dst, uint16_t *used, const answer_words_item *item) {
    append_batch_numbers(dst, used, item);
    if (item->reason == POSTING_REASON_RESTRICTED_TERM || item->reason == POSTING_REASON_FORBIDDEN_PRICE) {
        append_batch_quote(dst, used, item);
    }
    if (item->reason == POSTING_REASON_OK && item->is_moved != 0) {
        put_batch_byte(dst, used, ' ');
        put_batch_u32(dst, used, item->shown_day > 0 ? (uint32_t)item->shown_day : 0u);
    }
    if (item->reason == POSTING_REASON_PLACE_CHANGED) append_batch_moved(dst, used, item);
}

void answer_words_put_item(char dst[EDITORIAL_POSTING_TAIL_MAX], uint16_t *tail_used, const answer_words_item *item) {
    uint16_t used = *tail_used;
    size_t next_used = (size_t)used + POSTING_LINES_PERIOD_ID_SIGNS;
    if ((size_t)used + ANSWER_WORDS_ITEM_ROOM > EDITORIAL_POSTING_TAIL_MAX) return;
    posting_fields_format_hex(item->post_id, EDITORIAL_ID_BYTES, dst + used);
    if (!posting_values_narrow_u16(next_used, &used)) return;
    put_batch_byte(dst, &used, ' ');
    put_batch_byte(dst, &used, item->reason == POSTING_REASON_OK ? '1' : '0');
    put_batch_byte(dst, &used, ' ');
    put_batch_u32(dst, &used, item->reason);
    append_batch_facts(dst, &used, item);
    put_batch_byte(dst, &used, '\n');
    *tail_used = used;
}
