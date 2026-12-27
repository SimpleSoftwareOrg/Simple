#include "systems/posting/editorial/week_batch/week_batch_leaves.h"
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

int64_t posting_view_latest_for(const posting_view_plan_facts *facts, const posts_entry *entry) {
    const week_batch_query query = {.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch,
                                    .content = facts->content, .post_id = entry->post_id};
    const week_batch_approvals approvals = {.room = facts->room, .now_us = facts->now_us};
    week_batch_outlook outlook;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE) return 0;
    week_batch_outlook_of(&query, &approvals, &outlook);
    return outlook.kind == WEEK_BATCH_OUTLOOK_HELD ? outlook.latest_utc : 0;
}

posting_when_plan posting_view_plan_for(const posting_view_plan_facts *facts, const posts_entry *entry) {
    week_batch_query query = {.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch,
                              .content = facts->content, .post_id = entry->post_id};
    week_batch_approvals approvals = {.post_ids = &entry->post_id, .room = facts->room, .now_us = facts->now_us, .count = 1u};
    posting_when_plan plan = {.kind = POSTING_WHEN_PLAN_NONE};
    week_batch_outlook outlook;
    if (entry->state != EDITORIAL_POST_DRAFT || posting_content_is_beside_live(facts->content, entry->post_id)) return plan;
    week_batch_outlook_of(&query, &approvals, &outlook);
    if (outlook.kind == WEEK_BATCH_OUTLOOK_NONE) return rhythm_plan(facts, entry);
    plan = posting_view_plan_of(facts->rules, &outlook);
    if (outlook.whole_utc != 0) {
        plan.whole_week = schedule_choice_moment(facts->rules, outlook.whole_utc);
        plan.has_whole_week = 1u;
    }
    return plan;
}
