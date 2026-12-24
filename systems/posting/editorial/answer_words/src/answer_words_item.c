#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static void put_batch_byte(char *dst, uint16_t *used, char value) {
    size_t next = (size_t)*used + 1u;
    dst[*used] = value;
    (void)posting_values_narrow_u16(next, used);
}

static void put_batch_digit(char *dst, uint16_t *used, uint32_t digit) {
    static const char digits[10] = "0123456789";
    if (digit < 10u) put_batch_byte(dst, used, digits[digit]);
}

static void put_batch_u32(char *dst, uint16_t *used, uint32_t value) {
    char temp[10];
    size_t count = 0u;
    if (value == 0u) { put_batch_byte(dst, used, '0'); return; }
    while (value > 0u && count < sizeof temp) {
        temp[count] = "0123456789"[value % 10u];
        count += 1u;
        value /= 10u;
    }
    while (count > 0u) { count -= 1u; put_batch_byte(dst, used, temp[count]); }
}

static void append_batch_desk_info(char *dst, uint16_t *used, const answer_words_item *item) {
    size_t flen = strlen(item->field);
    if ((size_t)*used + flen + 14u > EDITORIAL_POSTING_TAIL_MAX) return;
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

static bool names_a_field(const answer_words_item *item) {
    return item->count != 0u && (item->reason == POSTING_REASON_RESTRICTED_TERM || item->reason == POSTING_REASON_FORBIDDEN_PRICE);
}

static void append_batch_field(char *dst, uint16_t *used, const answer_words_item *item) {
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, item->count);
}

void answer_words_put_item(char dst[EDITORIAL_POSTING_TAIL_MAX], uint16_t *tail_used, const answer_words_item *item) {
    uint16_t used = *tail_used;
    size_t next_used = (size_t)used + 32u;
    if ((size_t)used + 64u > EDITORIAL_POSTING_TAIL_MAX) return;
    posting_fields_format_hex(item->post_id, EDITORIAL_ID_BYTES, dst + used);
    if (!posting_values_narrow_u16(next_used, &used)) return;
    put_batch_byte(dst, &used, ' ');
    put_batch_byte(dst, &used, item->reason == POSTING_REASON_OK ? '1' : '0');
    put_batch_byte(dst, &used, ' ');
    if (item->reason >= 10u) put_batch_digit(dst, &used, item->reason / 10u);
    put_batch_digit(dst, &used, item->reason % 10u);
    if (item->reason == POSTING_REASON_DESK_UNTYPEABLE && item->field != NULL) append_batch_desk_info(dst, &used, item);
    if (item->reason == POSTING_REASON_TOO_FEW_PICTURES) append_batch_pictures(dst, &used, item);
    if (names_a_field(item)) append_batch_field(dst, &used, item);
    put_batch_byte(dst, &used, '\n');
    *tail_used = used;
}
