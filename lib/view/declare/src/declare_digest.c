#include <string.h>

#include "lib/view/declare/src/declare_internal.h"

static const char *digest_of(const declare_table *table, declare_ref ref) {
    if (table == NULL || ref.row_kind != DECLARE_TOOL || ref.row >= declare_row_count(table, DECLARE_TOOL)) return NULL;
    return table->tools[ref.row].digest;
}

bool declare_digest_is(const declare_table *table, declare_ref ref, const unsigned char *hash) {
    const char *digest = digest_of(table, ref);
    return digest != NULL && hash != NULL && memcmp(digest, hash, DECLARE_HASH_BYTES) == 0;
}
