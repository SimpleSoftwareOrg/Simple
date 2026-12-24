#include <string.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

static week_batch_query held_query(const posting_view_facts *facts, const posts_entry *entry) {
    return (week_batch_query){.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch, .content = facts->content,
                              .post_id = entry->post_id};
}

bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                  week_batch_counts *counts) {
    week_batch_query query;
    if (facts == NULL || entry == NULL || counts == NULL) {
        return false;
    }
    query = held_query(facts, entry);
    return week_batch_post_held(&query, counts);
}

posting_facts_missing posting_facts_missing_beside(const posting_view_facts *facts, const posts_entry *held) {
    const week_batch_query query = held_query(facts, held);
    const posts_entry *missing = week_batch_missing_beside(&query);
    if (missing == NULL) return (posting_facts_missing){.post_id = held->post_id, .step = {.action = "show"}};
    return (posting_facts_missing){.post_id = missing->post_id, .step = posting_facts_wait_step(facts, missing)};
}

bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]) {
    if (entry == NULL || out == NULL) {
        return false;
    }
    return publications_key(entry->post_id, entry->revision, entry->channel, out);
}
