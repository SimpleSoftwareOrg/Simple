#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

bool posting_view_held_counts(const posting_view_ctx *ctx, const posts_entry *entry, week_batch_counts *counts) {
    week_batch_query query;
    if (ctx == NULL || entry == NULL || counts == NULL) {
        return false;
    }
    query = (week_batch_query){.posts = ctx->facts.posts, .rules = ctx->facts.rules,
                               .batch = ctx->facts.week_batch, .post_id = entry->post_id};
    return week_batch_post_held(&query, counts);
}

bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                  week_batch_counts *counts) {
    week_batch_query query;
    if (facts == NULL || entry == NULL || counts == NULL) {
        return false;
    }
    query = (week_batch_query){.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch,
                               .post_id = entry->post_id};
    return week_batch_post_held(&query, counts);
}

bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]) {
    if (entry == NULL || out == NULL) {
        return false;
    }
    return publications_key(entry->post_id, entry->revision, entry->channel, out);
}

void posting_view_append_held_reason(posting_view_buf *buf, const week_batch_counts *counts) {
    posting_view_buf_cstr(buf, "reason=held for the week's batch: ");
    posting_view_buf_u64(buf, counts->approved);
    posting_view_buf_cstr(buf, " of ");
    posting_view_buf_u64(buf, counts->total);
    posting_view_buf_cstr(buf, " approved");
}
