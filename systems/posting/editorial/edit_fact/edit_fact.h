#ifndef SYSTEMS_POSTING_EDITORIAL_EDIT_FACT_EDIT_FACT_H
#define SYSTEMS_POSTING_EDITORIAL_EDIT_FACT_EDIT_FACT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct edit_fact_sources {
    const drafting_state *drafting;
    const posting_content_state *content;
} edit_fact_sources;

void edit_fact_copy_identity(editorial_post_drafted *dst, const posts_entry *entry);
void edit_fact_again(editorial_post_drafted *draft, const posts_entry *entry, uint32_t person);
void edit_fact_pack(editorial_draft_wanted *wanted, const editorial_post_drafted *fact);
__attribute__((warn_unused_result)) bool edit_fact_text_matches(const unsigned char *blob, uint32_t blob_bytes,
                                                                const editorial_posting_edit_blob *event, uint8_t *out_reason);
void edit_fact_approval(editorial_approve_wanted *wanted, const editorial_post_approved *fact);
__attribute__((warn_unused_result)) uint16_t edit_fact_used_fields(const edit_fact_sources *facts, const posts_entry *entry, uint8_t *has_used);
void edit_fact_note_today(const edit_fact_sources *facts, const posts_entry *entry, editorial_post_drafted *fact);
void edit_fact_of_edit(editorial_post_drafted *fact, const editorial_posting_edit_blob *event, const posts_entry *entry);
__attribute__((warn_unused_result)) editorial_post_stale edit_fact_stale(const posts_entry *entry, uint64_t seq);

#endif
