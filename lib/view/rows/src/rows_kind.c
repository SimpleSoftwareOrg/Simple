#include <stddef.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_CLOCK_MINUTES = 1440 };

static const uint64_t rows_exact_max = 9007199254740991u;

static bool rows_item_negative(const rows_item *item) {
    return rows_item_number_tag(item) != ROWS_TAG_UNSIGNED && (item->value >> 63u) != 0;
}

bool rows_item_exact(const rows_item *item) {
    uint64_t magnitude = rows_item_negative(item) ? 0u - item->value : item->value;
    return magnitude <= rows_exact_max;
}

bool rows_kind_takes(uint8_t kind, const rows_item *item) {
    bool number = item->payload == NULL;
    bool cents = number && rows_item_number_tag(item) == ROWS_TAG_CENTS;
    if (kind <= ROWS_COLUMN_PICTURE) return true;
    if (kind == ROWS_COLUMN_SWITCH) return number;
    if (kind == ROWS_COLUMN_MONEY) return cents;
    if (kind == ROWS_COLUMN_SHARE) return number && rows_item_number_tag(item) == ROWS_TAG_UNSIGNED && item->value <= ROWS_SHARE_WHOLE;
    return kind >= ROWS_COLUMN_STATE ? !number : number && !cents;
}

bool rows_link_sound(core_str_t text) {
    core_str_t thing = {0};
    core_str_t own = {0};
    if (!core_str_split_once(text, core_str_from_cstr(":"), &thing, &own)) return false;
    return rows_name_sound(thing) && rows_id_plain(own) && core_str_find(own, core_str_from_cstr("/")) == CORE_NPOS;
}

static bool rows_value_good(uint8_t kind, const rows_item *item) {
    if (!rows_item_exact(item)) return false;
    return kind != ROWS_COLUMN_CLOCK || item->value < ROWS_CLOCK_MINUTES;
}

static void rows_write_told(const rows_words *words, uint8_t kind, const rows_item *item, json_writer_t *writer) {
    int64_t value = 0;
    memcpy(&value, &item->value, sizeof value);
    core_str_t told = words->told(words->context, kind, value);
    json_w_string(writer, told.len > 0 && rows_letters_good(told) ? told : words->broken);
}

void rows_kind_write(const rows_words *words, uint8_t kind, const rows_item *item, json_writer_t *writer) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    uint8_t tag = rows_item_negative(item) ? ROWS_TAG_SIGNED : ROWS_TAG_UNSIGNED;
    if (!rows_value_good(kind, item)) {
        json_w_string(writer, words->broken);
    } else if (words->told != NULL) {
        rows_write_told(words, kind, item, writer);
    } else {
        json_w_number_text(writer, (core_str_t){digits, rows_number_text(tag, item->value, digits)});
    }
}
