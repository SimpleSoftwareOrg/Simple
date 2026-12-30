#ifndef LIB_DRV_OUTSTORE_SRC_OUTSTORE_PARTS_H
#define LIB_DRV_OUTSTORE_SRC_OUTSTORE_PARTS_H

#include "lib/drv/outstore/outstore.h"

enum {
    OUTSTORE_FILE_MODE = 0600,
    OUTSTORE_DIGEST_HEX = 64
};

__attribute__((warn_unused_result)) outstore_rc outstore_said(outindex_rc said);
__attribute__((warn_unused_result)) core_str_t outstore_hex(char text[OUTSTORE_NAME_BYTES], const outindex_digest *digest);
__attribute__((warn_unused_result)) bool outstore_parse_hex(const char *name, size_t len, outindex_digest *digest);
__attribute__((warn_unused_result)) outbook_digest outstore_book_digest(const outindex_digest *digest);
__attribute__((warn_unused_result)) bool outstore_hash_matches(const void *bytes, size_t len, const outindex_digest *digest);
__attribute__((warn_unused_result)) bool outstore_has_file(const outstore *store, outbook_place place, core_str_t name, size_t size);
__attribute__((warn_unused_result)) bool outstore_has_any(const outstore *store, core_str_t name, size_t size);

__attribute__((warn_unused_result)) outstore_rc outstore_list(outstore *store, outstore_report *report);
__attribute__((warn_unused_result)) outstore_entry *outstore_entry_find(outstore *store, const outindex_digest *digest);

__attribute__((warn_unused_result)) outstore_rc outstore_resolve_twice(outstore *store);
void outstore_count_rows(outstore *store);
__attribute__((warn_unused_result)) uint32_t outstore_tight_wanted(const outstore *store);
__attribute__((warn_unused_result)) outstore_rc outstore_fill_book(outstore *store, const outstore_round *round);

__attribute__((warn_unused_result)) outstore_rc outstore_carry_orders(outstore *store, const outstore_round *round, outstore_report *report, bool *more);
__attribute__((warn_unused_result)) outstore_rc outstore_drop_rows(outstore *store, outstore_report *report);

#endif
