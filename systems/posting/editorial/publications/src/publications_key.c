#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "systems/posting/editorial/publications/src/publications_glue.h"

_Static_assert(POSTING_PUB_DERIVE_CAP == PUBLICATIONS_CAP && POSTING_PUB_DERIVE_INDEX_SLOTS == PUBLICATIONS_INDEX_SLOTS &&
               POSTING_PUB_DERIVE_NO_CLASS == PUBLICATIONS_NO_CLASS && POSTING_PUB_DERIVE_NO_SLOT == PUBLICATIONS_NO_SLOT,
               "shared publication derive capacities match the module");
uint32_t publications_safe_count(const publications_book *book) {
    return book == NULL ? 0u : posting_pub_safe_count(book->count, PUBLICATIONS_CAP);
}
bool publications_slot_valid(const publications_book *book, size_t slot) {
    return book != NULL && posting_pub_slot_valid(book->records, publications_safe_count(book), slot);
}
uint32_t publications_find_slot(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    if (book == NULL || pub_id == NULL) return PUBLICATIONS_NO_SLOT;
    return posting_pub_find_slot(book->records, book->index, publications_safe_count(book), pub_id);
}
bool publications_index_insert(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t slot) {
    if (book == NULL || pub_id == NULL || slot >= PUBLICATIONS_CAP) return false;
    return posting_pub_index_insert(book->index, pub_id, slot);
}
