#ifndef SYSTEMS_POSTING_EDITORIAL_EDIT_FACT_EDIT_FACT_H
#define SYSTEMS_POSTING_EDITORIAL_EDIT_FACT_EDIT_FACT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts_book/posts_book.h"

void edit_fact_copy_identity(editorial_post_drafted *dst, const posts_entry *entry);
void edit_fact_pack(editorial_draft_wanted *wanted, const editorial_post_drafted *fact);
bool edit_fact_text_matches(const unsigned char *blob, uint32_t blob_bytes,
                            const editorial_posting_edit_blob *event, uint8_t *out_reason);

#endif
