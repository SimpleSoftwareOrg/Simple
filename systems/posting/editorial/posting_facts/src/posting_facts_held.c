#include <string.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"

bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                  week_batch_counts *counts) {
    week_batch_query query;
    if (facts == NULL || entry == NULL || counts == NULL) {
        return false;
    }
    query = (week_batch_query){.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch,
                               .content = facts->content, .post_id = entry->post_id};
    return week_batch_post_held(&query, counts);
}

bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]) {
    if (entry == NULL || out == NULL) {
        return false;
    }
    return publications_key(entry->post_id, entry->revision, entry->channel, out);
}
