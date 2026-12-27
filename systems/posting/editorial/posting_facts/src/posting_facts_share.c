#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/week_batch/week_batch_leaves.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

static bool facts_first_present(const posting_view_facts *facts) {
    return facts->posts != NULL && facts->pubs != NULL && facts->drafting != NULL &&
           facts->alerts != NULL && facts->marks != NULL && facts->content != NULL;
}

static bool facts_second_present(const posting_view_facts *facts) {
    return facts->follow != NULL && facts->rules != NULL && facts->week_batch != NULL &&
           facts->schedule != NULL && facts->messages != NULL && facts->owners != NULL;
}

bool posting_facts_all_present(const posting_view_facts *facts) {
    return facts_first_present(facts) && facts_second_present(facts);
}

posting_when_plan posting_facts_proposal_of(const posting_view_facts *facts, rules_state *plan_room, int64_t now_us, const posts_entry *entry) {
    posting_view_plan_facts asked = {.rules = facts->rules, .posts = facts->posts, .pubs = facts->pubs, .content = facts->content,
                                     .schedule = facts->schedule, .week_batch = facts->week_batch, .room = plan_room, .now_us = now_us};
    return posting_view_plan_for(&asked, entry);
}

bool posting_facts_is_near(const posting_view_facts *facts, rules_state *plan_room, int64_t now_us, const posts_entry *entry) {
    posting_when_plan plan = posting_facts_proposal_of(facts, plan_room, now_us, entry);
    int64_t leaves_utc = plan.kind == POSTING_WHEN_PLAN_NONE ? entry->event_start_utc : plan.leaves.utc;
    if (plan.has_whole_week != 0) leaves_utc = plan.whole_week.utc;
    return plan.kind == POSTING_WHEN_PLAN_NO_TIME ||
           leaves_utc - facts->now_utc <= (int64_t)posting_missed_limit(facts->alerts->missed_limit_s);
}

void posting_facts_put_follow(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item) {
    const char *word = pub_follow_word(facts->follow, item->pub_id, item->channel);
    if (word == NULL) return;
    posting_view_buf_cstr(buf, " ");
    posting_view_buf_cstr(buf, word);
}
