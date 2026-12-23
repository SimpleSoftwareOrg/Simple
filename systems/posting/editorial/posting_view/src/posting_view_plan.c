#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_plan.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"

_Static_assert((int)POSTING_WHEN_PLAN_HELD == (int)WEEK_BATCH_OUTLOOK_HELD && (int)POSTING_WHEN_PLAN_TIME == (int)WEEK_BATCH_OUTLOOK_PLANNED &&
               (int)POSTING_WHEN_PLAN_NO_TIME == (int)WEEK_BATCH_OUTLOOK_NO_TIME, "the words know the outlook by its number");

posting_when_plan posting_view_plan_of(const rules_state *rules, const week_batch_outlook *outlook) {
    int64_t utc = outlook->kind == WEEK_BATCH_OUTLOOK_HELD ? outlook->latest_utc : outlook->due_utc;
    return (posting_when_plan){.leaves = schedule_choice_moment(rules, utc), .approved = outlook->counts.approved,
                               .total = outlook->counts.total, .kind = outlook->kind};
}

static posting_when_plan rhythm_plan(const posting_view_plan_facts *facts, const posts_entry *entry) {
    schedule_choice_facts days = {.rules = facts->rules, .posts = facts->posts, .pubs = facts->pubs,
                                   .schedule = facts->schedule, .room = facts->room};
    schedule_choice_wish wish = {.entry = entry, .now_us = facts->now_us, .form = POSTING_WHEN_FORM_RHYTHM};
    posting_when_plan plan = {.kind = POSTING_WHEN_PLAN_NONE};
    posting_when_answer answer;
    schedule_choice_make(&days, &wish, &answer);
    if (answer.outcome == POSTING_WHEN_NO_TIME_LEFT) plan.kind = POSTING_WHEN_PLAN_NO_TIME;
    if (answer.outcome != POSTING_WHEN_OK) return plan;
    plan.leaves = answer.due;
    plan.kind = POSTING_WHEN_PLAN_RHYTHM;
    return plan;
}

static bool waits_with(const posting_view_plan_facts *facts, const posts_entry *entry, const posts_entry *other) {
    int32_t own_week = 0;
    int32_t other_week = 0;
    if (other->channel != entry->channel) return false;
    if (other->state != EDITORIAL_POST_DRAFT && other->state != EDITORIAL_POST_STALE_STATE) return false;
    return rules_week_day(facts->rules, entry->event_start_utc, &own_week) &&
           rules_week_day(facts->rules, other->event_start_utc, &other_week) && own_week == other_week;
}

static uint32_t collect_week(const posting_view_plan_facts *facts, const posts_entry *entry) {
    uint32_t count = facts->posts->count > POSTS_CAP ? POSTS_CAP : facts->posts->count;
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const posts_entry *other = &facts->posts->entries[index];
        if (!waits_with(facts, entry, other)) continue;
        if (found == POSTING_APPROVE_PERIOD_MAX) return 0;
        memcpy(facts->week_ids[found], other->post_id, EDITORIAL_ID_BYTES);
        found += 1u;
    }
    return found;
}

static void add_whole_week(const posting_view_plan_facts *facts, const week_batch_query *query, const posts_entry *entry,
                           posting_when_plan *plan) {
    week_batch_approvals approvals = {.post_ids = facts->week_ids, .room = facts->room, .now_us = facts->now_us,
                                      .count = collect_week(facts, entry)};
    week_batch_outlook outlook;
    if (approvals.count == 0u) return;
    week_batch_outlook_of(query, &approvals, &outlook);
    if (outlook.kind != WEEK_BATCH_OUTLOOK_PLANNED) return;
    plan->whole_week = schedule_choice_moment(facts->rules, outlook.due_utc);
    plan->has_whole_week = 1u;
}

posting_when_plan posting_view_plan_for(const posting_view_plan_facts *facts, const posts_entry *entry) {
    week_batch_query query = {.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch,
                              .content = facts->content, .pubs = facts->pubs, .schedule = facts->schedule,
                              .post_id = entry->post_id};
    week_batch_approvals approvals = {.post_ids = &entry->post_id, .room = facts->room, .now_us = facts->now_us, .count = 1u};
    posting_when_plan plan = {.kind = POSTING_WHEN_PLAN_NONE};
    week_batch_outlook outlook;
    if (entry->state != EDITORIAL_POST_DRAFT || posting_content_is_beside_live(facts->content, entry->post_id)) return plan;
    week_batch_outlook_of(&query, &approvals, &outlook);
    if (outlook.kind == WEEK_BATCH_OUTLOOK_NONE) return rhythm_plan(facts, entry);
    plan = posting_view_plan_of(facts->rules, &outlook);
    if (plan.kind == POSTING_WHEN_PLAN_HELD) add_whole_week(facts, &query, entry, &plan);
    return plan;
}
