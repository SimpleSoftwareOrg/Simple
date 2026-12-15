#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_file/src/cases_file_glue.h"

void cases_file_dropped(uint32_t *dropped) {
    if (*dropped < UINT32_MAX) (*dropped)++;
}

uint32_t cases_file_bounded(uint32_t count, uint32_t most) {
    return count < most ? count : most;
}

bool cases_file_slice_holds(uint32_t used, uint32_t most, uint32_t start, uint32_t bytes) {
    if (used > most || start > used) return false;
    return bytes <= used - start;
}

bool cases_file_tail_holds(ev_bytes tail, uint32_t bytes) {
    if (tail.len != bytes) return false;
    return tail.bytes != NULL || bytes == 0u;
}

bool cases_file_day_holds(int32_t day) {
    return day >= CASES_DAY_MIN && day <= CASES_DAY_MAX;
}

void cases_file_cut(const cases_file_pool *pool, uint32_t start, uint32_t bytes) {
    uint32_t used = *pool->used;
    uint32_t end = start + bytes;
    if (bytes == 0u || !cases_file_slice_holds(used, pool->most, start, bytes)) return;
    memmove(pool->bytes + start, pool->bytes + end, used - end);
    used -= bytes;
    memset(pool->bytes + used, 0, bytes);
    *pool->used = used;
}

uint32_t cases_file_put(const cases_file_pool *pool, const unsigned char *bytes, uint32_t count) {
    uint32_t start = *pool->used;
    if (count == 0u || start > pool->most || count > pool->most - start) return start;
    memcpy(pool->bytes + start, bytes, count);
    *pool->used = start + count;
    return start;
}
