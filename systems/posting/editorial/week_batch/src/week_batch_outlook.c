#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

typedef struct week_batch_look {
    const posts_entry *own;
    week_batch_outlook *answer;
} week_batch_look;

static void see_own(void *context, const posts_entry *entry, int64_t due_utc) {
    week_batch_look *look = context;
    if (entry != look->own || due_utc == 0) return;
    look->answer->kind = WEEK_BATCH_OUTLOOK_PLANNED;
    look->answer->due_utc = due_utc;
}

static void look_at_walk(week_batch_walk *walk, int32_t own_week, week_batch_look *look) {
    week_batch_group group;
    look->answer->kind = WEEK_BATCH_OUTLOOK_NO_TIME;
    week_batch_walk_open(walk, look->own->channel);
    while (week_batch_walk_next(walk, &group) && group.week_day <= own_week) {
        week_batch_walk_book(walk, &group, see_own, look);
    }
}

static bool query_complete(const week_batch_query *query, const week_batch_approvals *approvals) {
    return query != NULL && approvals != NULL && query->posts != NULL && query->rules != NULL && query->batch != NULL &&
           query->post_id != NULL && (approvals->count == 0u || approvals->post_ids != NULL);
}

static bool is_held(const week_batch_plan *plan, const week_batch_group *group, week_batch_outlook *answer) {
    answer->counts = (week_batch_counts){.approved = group->approved, .total = group->total, .blocking = group->blocking};
    if (!week_batch_deadline(plan->scan->rules, group->channel, group->earliest_start, &answer->latest_utc)) return false;
    if (group->blocking == 0u || plan->now_utc >= answer->latest_utc) return false;
    answer->kind = WEEK_BATCH_OUTLOOK_HELD;
    return true;
}

static void look_at_post(week_batch_walk *walk, const week_batch_query *query, week_batch_outlook *answer) {
    week_batch_look look = {.own = posts_find(query->posts, query->post_id), .answer = answer};
    week_batch_group group;
    if (look.own == NULL || !week_batch_entry_group(walk->plan.scan, look.own, &group) ||
        !week_batch_in_group(walk->plan.scan, &group, look.own)) {
        return;
    }
    if (!week_batch_is_released(query->batch, group.channel, group.week_day) && is_held(&walk->plan, &group, answer)) return;
    look_at_walk(walk, group.week_day, &look);
}

static void whole_week_of(const week_batch_query *query, week_batch_override *override) {
    const posts_entry *own = posts_find(query->posts, query->post_id);
    int32_t week_day = 0;
    if (own == NULL || !rules_week_day(query->rules, own->event_start_utc, &week_day)) return;
    override->is_whole_week = 1u;
    override->whole_channel = own->channel;
    override->whole_week_day = week_day;
    override->whole_rules = query->rules;
}

static void look_with(const week_batch_query *query, const week_batch_approvals *approvals, bool is_whole_week, week_batch_outlook *answer) {
    week_batch_override override = {0};
    week_batch_scan_ctx scan = {.override = &override};
    week_batch_walk walk = {.plan = {.scan = &scan}, .now_us = INT64_MIN};
    memset(answer, 0, sizeof *answer);
    if (!query_complete(query, approvals) || !week_batch_time_utc(approvals->now_us, &walk.plan.now_utc)) return;
    if (is_whole_week) whole_week_of(query, &override);
    scan.posts = query->posts;
    scan.rules = query->rules;
    scan.content = query->content;
    override.approved_ids = approvals->post_ids;
    override.approved_count = approvals->count;
    override.approved_us = approvals->now_us;
    override.asked_id = query->post_id;
    walk.plan.room = approvals->room;
    walk.batch = query->batch;
    look_at_post(&walk, query, answer);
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
    look_with(query, approvals, false, answer);
    if (answer->kind != WEEK_BATCH_OUTLOOK_HELD) return;
    look_with(query, approvals, true, &whole);
    answer->whole_utc = whole.due_utc;
}
