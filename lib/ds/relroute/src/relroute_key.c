#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/relroute/relroute.h"

enum { BYTE_BITS = 8, WIDEST = 8 };

static const relroute_row *row_of(const relroute_table *table, uint16_t kind) {
    for (uint32_t index = 0; index < table->count; index++) {
        if (table->rows[index].kind == kind) return &table->rows[index];
    }
    return NULL;
}

static bool fits(relroute_field field, uint32_t length) {
    bool whole = field.width <= WIDEST && (field.width & (field.width - 1u)) == 0;
    return field.width == 0 || (whole && field.width <= length && field.offset <= length - field.width);
}

static bool row_fits(const relroute_row *row, uint32_t length) {
    bool all_fit = fits(row->customer, length);
    for (uint32_t index = 0; index < RELROUTE_PROPERTIES; index++) all_fit = all_fit && fits(row->properties[index], length);
    return all_fit;
}

static uint64_t number_at(const unsigned char *bytes, relroute_field field) {
    uint64_t number = 0;
    for (uint32_t left = field.width; left > 0; left--) number = number << BYTE_BITS | bytes[field.offset + left - 1u];
    return number;
}

relroute_reading relroute_key(const relroute_table *table, const relroute_event *event, relroute_known *known) {
    const relroute_row *row = row_of(table, event->kind);
    *known = (relroute_known){0};
    if (row == NULL) return RELROUTE_NO_ROW;
    if (!row_fits(row, event->length)) return RELROUTE_REFUSED;
    known->customer = number_at(event->bytes, row->customer);
    for (uint32_t index = 0; index < RELROUTE_PROPERTIES; index++) {
        known->properties[index] = number_at(event->bytes, row->properties[index]);
    }
    return RELROUTE_READ;
}
