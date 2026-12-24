#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/outindex/src/outindex_parts.h"

static outindex_result result_of(const outindex_row *row) {
    return (outindex_result){.key = row->name, .digest = row->digest, .workspace = row->first, .edit = row->second, .hour = row->number};
}

bool outindex_find(const outindex *index, const outindex_digest *key, outindex_result *result) {
    const outindex_row *row = index->ready ? outindex_table_find(index, key) : NULL;
    if (row == NULL) return false;
    *result = result_of(row);
    return true;
}

uint32_t outindex_count(const outindex *index) {
    return index->ready ? index->count : 0u;
}

bool outindex_at(const outindex *index, uint32_t number, outindex_result *result) {
    if (number >= outindex_count(index)) return false;
    *result = result_of(&index->rows[OUTINDEX_FIXED_ROWS + number]);
    return true;
}

static outindex_rc add_one(outindex *index, const outindex_result *result) {
    const outindex_row *known = outindex_table_find(index, &result->key);
    outindex_row row = {.kind = OUTINDEX_RESULT,
                        .number = result->hour,
                        .first = result->workspace,
                        .second = result->edit,
                        .name = result->key,
                        .digest = result->digest};
    if (known != NULL && known->number > row.number) row.number = known->number;
    outindex_seal(&row);
    if (known != NULL && memcmp(known, &row, sizeof row) == 0) return OUTINDEX_OK;
    return outindex_push(index, row);
}

static outindex_rc use_one(outindex *index, const outindex_digest *key, uint32_t hour) {
    const outindex_row *known = outindex_table_find(index, key);
    if (known == NULL || known->number >= hour) return OUTINDEX_OK;
    return outindex_push(index, (outindex_row){.kind = OUTINDEX_USED, .number = hour, .name = *key});
}

static outindex_rc drop_one(outindex *index, const outindex_digest *key) {
    if (outindex_table_find(index, key) == NULL) return OUTINDEX_OK;
    return outindex_push(index, (outindex_row){.kind = OUTINDEX_GONE, .name = *key});
}

static outindex_rc finish(outindex *index, outindex_visit visit) {
    const outindex_rc written = outindex_flush(index);
    if (written != OUTINDEX_OK) visit.said = written;
    return outindex_leave(index, visit);
}

outindex_rc outindex_add(outindex *index, const outindex_result *results, size_t count) {
    outindex_visit visit = outindex_enter(index);
    if (visit.said != OUTINDEX_OK) return outindex_leave(index, visit);
    for (size_t place = 0; place < count && visit.said == OUTINDEX_OK; place++) visit.said = add_one(index, &results[place]);
    return finish(index, visit);
}

outindex_rc outindex_use(outindex *index, const outindex_digest *keys, size_t count, uint32_t hour) {
    outindex_visit visit = outindex_enter(index);
    if (visit.said != OUTINDEX_OK) return outindex_leave(index, visit);
    for (size_t place = 0; place < count && visit.said == OUTINDEX_OK; place++) visit.said = use_one(index, &keys[place], hour);
    return finish(index, visit);
}

outindex_rc outindex_drop(outindex *index, const outindex_digest *keys, size_t count) {
    outindex_visit visit = outindex_enter(index);
    if (visit.said != OUTINDEX_OK) return outindex_leave(index, visit);
    for (size_t place = 0; place < count && visit.said == OUTINDEX_OK; place++) visit.said = drop_one(index, &keys[place]);
    return finish(index, visit);
}
