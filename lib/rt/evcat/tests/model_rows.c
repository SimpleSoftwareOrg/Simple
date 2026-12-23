#include "lib/rt/evcat/tests/model_rows.h"

#include <stdio.h>

static uint32_t scalar_bytes(ev_scalar scalar) {
    static const uint32_t widths[] = {0, 1, 2, 4, 8, 1, 2, 4, 8, 1};
    return widths[scalar];
}

static size_t rows_at(const model_part *part, uint32_t offset, const ev_field *field) {
    size_t found = 0;
    for (size_t index = 0; index < part->row_count; index++) {
        const model_row *row = &part->rows[index];
        if (row->low != field->low || row->high != field->high || row->bytes != scalar_bytes(field->scalar)) continue;
        for (uint32_t element = 0; element < row->count; element++)
            found += row->offset + element * row->bytes == offset ? 1u : 0u;
    }
    return found;
}

static bool field_has_rows(const model_part *part, const ev_field *field) {
    for (uint32_t element = 0; element < field->count; element++) {
        uint32_t offset = field->offset + element * scalar_bytes(field->scalar);
        if (rows_at(part, offset, field) == 1) continue;
        fprintf(stderr, "model rows: %s.%s at %u needs one row %lld..%lld\n", part->entry, field->name, offset,
                (long long)field->low, (long long)field->high);
        return false;
    }
    return true;
}

bool model_rows_equal(const model_part *part) {
    size_t of_fields = 0;
    size_t of_rows = 0;
    for (uint16_t index = 0; index < part->field_count; index++) {
        if (!part->fields[index].bounded) continue;
        if (!field_has_rows(part, &part->fields[index])) return false;
        of_fields += part->fields[index].count;
    }
    for (size_t index = 0; index < part->row_count; index++) of_rows += part->rows[index].count;
    if (of_rows == of_fields) return true;
    fprintf(stderr, "model rows: %s has %zu values in rows, %zu in the catalog\n", part->entry, of_rows, of_fields);
    return false;
}
