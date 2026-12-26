#include <stdint.h>
#include <string.h>

#include "lib/ds/textpool/src/textpool_internal.h"
#include "lib/ds/textpool/textpool.h"

textpool_row *textpool_row_at(const textpool *pool, uint32_t link) {
    return &pool->memory.rows[link - 1u];
}

static textpool_link *link_at(textpool *pool, textpool_chain chain, uint32_t link) {
    return link == 0 ? &pool->ends[chain] : &textpool_row_at(pool, link)->links[chain];
}

void textpool_append(textpool *pool, textpool_chain chain, uint32_t link) {
    uint32_t last = pool->ends[chain].before;
    *link_at(pool, chain, link) = (textpool_link){.before = last, .after = 0};
    link_at(pool, chain, last)->after = link;
    pool->ends[chain].before = link;
}

void textpool_take(textpool *pool, textpool_chain chain, uint32_t link) {
    textpool_link own = *link_at(pool, chain, link);
    link_at(pool, chain, own.before)->after = own.after;
    link_at(pool, chain, own.after)->before = own.before;
}

static uint32_t *bucket_of(const textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES]) {
    uint32_t number;
    memcpy(&number, digest, sizeof number);
    return &pool->memory.rows[number % pool->memory.row_count].bucket_first;
}

uint32_t textpool_find(const textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES]) {
    uint32_t link = pool->memory.row_count == 0 ? 0 : *bucket_of(pool, digest);
    while (link != 0 && memcmp(textpool_row_at(pool, link)->digest, digest, TEXTPOOL_DIGEST_BYTES) != 0) {
        link = textpool_row_at(pool, link)->bucket_after;
    }
    return link;
}

void textpool_enter(textpool *pool, uint32_t link) {
    textpool_row *row = textpool_row_at(pool, link);
    uint32_t *first = bucket_of(pool, row->digest);
    row->bucket_after = *first;
    *first = link;
}

void textpool_forget(textpool *pool, uint32_t link) {
    const textpool_row *row = textpool_row_at(pool, link);
    uint32_t *place = bucket_of(pool, row->digest);
    while (*place != link) place = &textpool_row_at(pool, *place)->bucket_after;
    *place = row->bucket_after;
}
