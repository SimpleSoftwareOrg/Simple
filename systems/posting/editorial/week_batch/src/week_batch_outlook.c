#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

static bool plan_time_of(week_batch_plan *plan, const posts_entry *entry, const posts_entry *own,
                         week_batch_outlook *answer) {
    int64_t due_utc = 0;
    if (week_batch_plan_due(plan, entry, &due_utc) && entry == own) {
        answer->kind = WEEK_BATCH_OUTLOOK_PLANNED;
        answer->due_utc = due_utc;
    }
    return entry == own;
}

static void look_at_plan(week_batch_plan *plan, const week_batch_group *group, const posts_entry *own,
                         week_batch_outlook *answer) {
    const posts_state *posts = plan->scan->posts;
    uint32_t count = posts->count > POSTS_CAP ? POSTS_CAP : posts->count;
    answer->kind = WEEK_BATCH_OUTLOOK_NO_TIME;
    week_batch_plan_open(plan, group);
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &posts->entries[index];
        if (week_batch_in_group(plan->scan, group, entry) && plan_time_of(plan, entry, own, answer)) {
            return;
        }
    }
}

static void look_at_late(week_batch_plan *plan, const week_batch_group *group, const posts_entry *own,
                         week_batch_outlook *answer) {
    const week_batch_override *override = plan->scan->override;
    answer->kind = WEEK_BATCH_OUTLOOK_NO_TIME;
    week_batch_plan_open(plan, group);
    for (uint32_t index = 0u; index < override->approved_count; index++) {
        const posts_entry *entry = posts_find(plan->scan->posts, override->approved_ids[index]);
        if (entry != NULL && entry != own && week_batch_in_group(plan->scan, group, entry)) {
            (void)plan_time_of(plan, entry, own, answer);
        } else if (entry == own) {
            break;
        }
    }
    (void)plan_time_of(plan, own, own, answer);
}

static bool query_complete(const week_batch_query *query, const week_batch_approvals *approvals) {
    return query != NULL && approvals != NULL && query->posts != NULL && query->rules != NULL && query->batch != NULL &&
           query->post_id != NULL && (approvals->count == 0u || approvals->post_ids != NULL);
}

static void look_at_group(week_batch_plan *plan, const week_batch_group *group, const posts_entry *own,
                          week_batch_outlook *answer) {
    answer->counts = (week_batch_counts){.approved = group->approved, .total = group->total, .blocking = group->blocking};
    (void)week_batch_deadline(plan->scan->rules, group->channel, group->earliest_start, &answer->latest_utc);
    if (group->blocking > 0u && plan->now_utc < answer->latest_utc) {
        answer->kind = WEEK_BATCH_OUTLOOK_HELD;
        return;
    }
    plan->at_deadline = group->blocking > 0u ? 1u : 0u;
    plan->deadline_utc = answer->latest_utc;
    look_at_plan(plan, group, own, answer);
}

static void look_at_post(week_batch_plan *plan, const week_batch_query *query, week_batch_outlook *answer) {
    const posts_entry *own = posts_find(query->posts, query->post_id);
    week_batch_group group;
    if (own == NULL || !week_batch_entry_group(plan->scan, own, &group) || !week_batch_in_group(plan->scan, &group, own)) {
        return;
    }
    if (week_batch_is_released(query->batch, group.channel, group.week_day)) {
        look_at_late(plan, &group, own, answer);
    } else {
        look_at_group(plan, &group, own, answer);
    }
}

static void look_with(const week_batch_query *query, const week_batch_approvals *approvals, uint8_t is_whole_week, week_batch_outlook *answer) {
    week_batch_override override = {.is_whole_week = is_whole_week};
    week_batch_scan_ctx scan = {.override = &override};
    week_batch_plan plan = {.scan = &scan};
    memset(answer, 0, sizeof *answer);
    if (!query_complete(query, approvals) || !week_batch_time_utc(approvals->now_us, &plan.now_utc)) return;
    scan.posts = query->posts;
    scan.rules = query->rules;
    scan.content = query->content;
    override.approved_ids = approvals->post_ids;
    override.approved_count = approvals->count;
    override.approved_us = approvals->now_us;
    plan.room = approvals->room;
    look_at_post(&plan, query, answer);
}

bool week_batch_waits(const week_batch_query *query, int64_t now_us, int64_t *out_latest_utc) {
    week_batch_approvals approvals = {.now_us = now_us};
    week_batch_outlook outlook;
    week_batch_outlook_of(query, &approvals, &outlook);
    *out_latest_utc = outlook.latest_utc;
    return outlook.kind == WEEK_BATCH_OUTLOOK_HELD;
}

void week_batch_outlook_of(const week_batch_query *query, const week_batch_approvals *approvals,
                           week_batch_outlook *answer) {
    week_batch_outlook whole;
    if (answer == NULL) return;
    look_with(query, approvals, 0u, answer);
    if (answer->kind != WEEK_BATCH_OUTLOOK_HELD) return;
    look_with(query, approvals, 1u, &whole);
    answer->whole_utc = whole.due_utc;
}
