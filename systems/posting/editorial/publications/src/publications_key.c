#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"

bool publications_index_insert(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t slot) {
    if (book == NULL || pub_id == NULL || slot >= PUBLICATIONS_CAP) return false;
    return posting_pub_index_insert(book->index, pub_id, slot);
}
