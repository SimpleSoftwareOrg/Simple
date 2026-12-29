#ifndef LIB_MOD_DOCS_CATALOG_DOCS_READ_H
#define LIB_MOD_DOCS_CATALOG_DOCS_READ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/docs/catalog/docs_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { DOCS_FIRST_TEXT = 0, DOCS_SECOND_TEXT = 1 };

__attribute__((warn_unused_result)) bool docs_event_fits(const ev_entry *entry, const void *event, uint32_t bytes);
__attribute__((warn_unused_result)) ev_bytes docs_event_text(const ev_entry *entry, const void *event, uint32_t which);
__attribute__((warn_unused_result)) bool docs_folder_next(ev_bytes *list, ev_bytes *folder);
void docs_paper_that_waits(const docs_paper_waits *event, docs_paper_agreed *paper);
__attribute__((warn_unused_result)) bool docs_item_is_there(const docs_item *item);
__attribute__((warn_unused_result)) bool docs_digest_is_there(const uint8_t digest[DOCS_DIGEST_BYTES]);

_Static_assert(offsetof(docs_paper_waits, why) - offsetof(docs_paper_waits, item) == offsetof(docs_paper_agreed, spare),
               "a paper that waits holds all fields of the agreed one");
_Static_assert(offsetof(docs_paper_waits, digest) - offsetof(docs_paper_waits, item) == offsetof(docs_paper_agreed, digest),
               "and in the same order");

#endif
