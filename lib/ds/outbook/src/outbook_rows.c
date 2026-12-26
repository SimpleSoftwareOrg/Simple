#include <stdint.h>
#include <string.h>

#include "lib/ds/outbook/outbook.h"
#include "lib/ds/outbook/src/outbook_internal.h"

outbook_row *outbook_row_at(const outbook *book, uint32_t link) {
    return &book->memory.rows[link - 1u];
}

static uint32_t *bucket_of(const outbook *book, const outbook_digest *digest) {
    uint32_t number;
    memcpy(&number, digest->bytes, sizeof number);
    return &book->memory.rows[number % book->memory.row_count].bucket_first;
}

uint32_t outbook_link_of(const outbook *book, const outbook_digest *digest) {
    uint32_t link = book->memory.row_count == 0 ? 0 : *bucket_of(book, digest);
    while (link != 0 && memcmp(outbook_row_at(book, link)->digest.bytes, digest->bytes, OUTBOOK_DIGEST_BYTES) != 0) {
        link = outbook_row_at(book, link)->bucket_after;
    }
    return link;
}

void outbook_enter_bucket(outbook *book, uint32_t link) {
    outbook_row *row = outbook_row_at(book, link);
    uint32_t *first = bucket_of(book, &row->digest);
    row->bucket_after = *first;
    *first = link;
}

void outbook_leave_bucket(outbook *book, uint32_t link) {
    const outbook_row *row = outbook_row_at(book, link);
    uint32_t *place = bucket_of(book, &row->digest);
    while (*place != link) place = &outbook_row_at(book, *place)->bucket_after;
    *place = row->bucket_after;
}
