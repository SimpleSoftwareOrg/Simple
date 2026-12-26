#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/src/reljudge_internal.h"

enum { BYTE_BITS = 8, WIDEST = 8, WIDE_BITS = 64 };

const reljudge_kind *reljudge_kind_of(const reljudge_book *book, uint16_t kind) {
    for (uint32_t index = 0; index < book->kind_count; index++) {
        if (book->kinds[index].kind == kind) return &book->kinds[index];
    }
    return NULL;
}

bool reljudge_is_number(reljudge_sort sort) {
    return sort == RELJUDGE_UNSIGNED || sort == RELJUDGE_SIGNED;
}

static bool width_fits(const reljudge_field *field) {
    bool number = reljudge_is_number(field->sort) || field->sort == RELJUDGE_PART;
    if (!number) return field->width > 0;
    return field->width > 0 && field->width <= WIDEST && (field->width & (field->width - 1u)) == 0;
}

static bool fields_cover(const reljudge_field *fields, uint32_t count, uint32_t bytes) {
    uint32_t reached = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (fields[index].offset != reached || !width_fits(&fields[index])) return false;
        if (fields[index].width > bytes - reached) return false;
        reached += fields[index].width;
    }
    return reached == bytes;
}

static bool items_fit(const reljudge_kind *kind, uint32_t tail_bytes) {
    if (kind->item_bytes == 0 || tail_bytes % kind->item_bytes != 0) return false;
    return fields_cover(&kind->fields[kind->fixed_fields], kind->item_fields, kind->item_bytes);
}

bool reljudge_record_fits(const reljudge_kind *kind, const reljudge_record *record) {
    if (record->length < kind->fixed_bytes) return false;
    if (!fields_cover(kind->fields, kind->fixed_fields, kind->fixed_bytes)) return false;
    if (kind->tail == RELJUDGE_LIST_TAIL) return items_fit(kind, record->length - kind->fixed_bytes);
    return kind->tail == RELJUDGE_TEXT_TAIL || record->length == kind->fixed_bytes;
}

uint64_t reljudge_bits(const unsigned char *bytes, const reljudge_field *field) {
    uint64_t bits = 0;
    uint32_t used = field->width * BYTE_BITS;
    for (uint32_t left = field->width; left > 0; left--) bits = bits << BYTE_BITS | bytes[field->offset + left - 1u];
    if (field->sort != RELJUDGE_SIGNED || used == WIDE_BITS || bits >> (used - 1u) == 0) return bits;
    return bits | UINT64_MAX << used;
}

reljudge_wide reljudge_number(uint64_t bits, reljudge_sort sort) {
    bool below_zero = sort == RELJUDGE_SIGNED && bits >> (WIDE_BITS - 1) != 0;
    reljudge_wide rest = UINT64_MAX - bits;
    return below_zero ? -rest - 1 : bits;
}
