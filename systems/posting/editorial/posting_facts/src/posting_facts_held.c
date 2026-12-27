#include <string.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                  week_batch_counts *counts) {
    week_batch_query query;
    if (facts == NULL || entry == NULL || counts == NULL) return false;
    query = (week_batch_query){.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch,
                               .content = facts->content, .post_id = entry->post_id};
    return week_batch_post_held(&query, counts);
}

posting_facts_missing posting_facts_missing_beside(const posting_view_facts *facts, const posts_entry *held) {
    const week_batch_query query = {.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch,
                                    .content = facts->content, .post_id = held->post_id};
    const posts_entry *missing = week_batch_missing_beside(&query);
    lost_words_rule rule;
    lost_words_step step;
    if (missing == NULL) return (posting_facts_missing){.post_id = held->post_id, .step = {.action = "show"}};
    step = posting_facts_wait_step(facts, missing);
    if (missing->state == EDITORIAL_POST_DRAFT && strcmp(step.action, "show") == 0 &&
        posting_facts_may_approve(facts, missing) == POSTING_APPROVE_REFUSES &&
        posting_facts_rule_check(facts, missing, &rule)) {
        step.action = "edit";
    }
    return (posting_facts_missing){.post_id = missing->post_id, .step = step};
}

bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]) {
    if (entry == NULL || out == NULL) return false;
    return publications_key(entry->post_id, entry->revision, entry->channel, out);
}
