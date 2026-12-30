#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

static uint32_t posts_counted(const week_batch_walk *walk) {
    const posts_state *posts = walk->plan.scan->posts;
    return posts->count > POSTS_CAP ? POSTS_CAP : posts->count;
}

static bool is_own(const week_batch_override *override, const posts_entry *entry) {
    return override != NULL && override->has_post != 0u && override->revision == entry->revision &&
           memcmp(override->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool is_listed(const week_batch_override *override, const posts_entry *entry) {
    for (uint32_t index = 0u; override != NULL && index < override->approved_count; index++) {
        if (memcmp(override->approved_ids[index], entry->post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool is_asked(const week_batch_override *override, const posts_entry *entry) {
    return override != NULL && override->asked_id != NULL && memcmp(override->asked_id, entry->post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool is_new(const week_batch_walk *walk, const posts_entry *entry) {
    const week_batch_override *override = walk->plan.scan->override;
    if (is_own(override, entry)) return override->post_state == EDITORIAL_POST_APPROVED_STATE;
    return is_listed(override, entry) || is_asked(override, entry) ||
           (walk->now_us != INT64_MIN && entry->state == EDITORIAL_POST_APPROVED_STATE && entry->updated_us == walk->now_us);
}

static bool week_counts(const week_batch_walk *walk, const posts_entry *entry, int32_t *week_day) {
    const week_batch_scan_ctx *scan = walk->plan.scan;
    if (entry->channel != walk->channel || !week_batch_rule_on(scan->rules, scan->override, entry->channel) ||
        !rules_week_day(scan->rules, entry->event_start_utc, week_day)) {
        return false;
    }
    if (week_batch_is_released(walk->batch, entry->channel, *week_day)) return is_new(walk, entry);
    return entry->event_start_utc > walk->plan.now_utc - WEEK_BATCH_LOOK_BACK_S || is_new(walk, entry);
}

static bool lowest_week(const week_batch_walk *walk, int32_t *out_week_day) {
    const posts_state *posts = walk->plan.scan->posts;
    const uint32_t count = posts_counted(walk);
    bool found = false;
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &posts->entries[index];
        int32_t week_day = 0;
        if (!week_counts(walk, entry, &week_day) || week_day <= walk->week_day || (found && week_day >= *out_week_day)) continue;
        if (week_batch_effective_state(walk->plan.scan, entry) != EDITORIAL_POST_APPROVED_STATE) continue;
        *out_week_day = week_day;
        found = true;
    }
    return found;
}

static bool week_is_ready(week_batch_walk *walk, const week_batch_group *group) {
    int64_t deadline_utc = 0;
    const week_batch_override *override = walk->plan.scan->override;
    walk->plan.at_deadline = 0u;
    if (walk->is_released != 0u) return true;
    if (!week_batch_deadline(walk->plan.scan->rules, group->channel, group->earliest_start, &deadline_utc)) return false;
    if (group->blocking > 0u && walk->plan.now_utc < deadline_utc) {
        week_batch_note_wake(walk->need, week_batch_wait_seconds(walk->plan.now_utc, deadline_utc), true);
        return false;
    }
    walk->plan.at_deadline = group->blocking > 0u && (override == NULL || override->has_rule == 0u) ? 1u : 0u;
    walk->plan.deadline_utc = deadline_utc;
    return true;
}

void week_batch_walk_open(week_batch_walk *walk, uint8_t channel) {
    walk->channel = channel;
    walk->week_day = INT32_MIN;
    walk->plan.channel = 0u;
}

bool week_batch_walk_next(week_batch_walk *walk, week_batch_group *group) {
    int32_t week_day = 0;
    while (lowest_week(walk, &week_day)) {
        walk->week_day = week_day;
        walk->is_released = week_batch_is_released(walk->batch, walk->channel, week_day) ? 1u : 0u;
        if (!week_batch_group_scan(walk->plan.scan, walk->channel, week_day, group) || !week_is_ready(walk, group)) {
            continue;
        }
        if (walk->plan.channel != walk->channel) week_batch_plan_room(&walk->plan, walk->channel);
        week_batch_plan_week(&walk->plan, week_day);
        return true;
    }
    return false;
}

static void book_one(week_batch_walk *walk, const posts_entry *entry, week_batch_seen_fn seen, void *context) {
    int64_t due_utc = 0;
    if (!week_batch_plan_due(&walk->plan, entry, &due_utc)) due_utc = 0;
    if (seen != NULL) seen(context, entry, due_utc);
}

static const posts_entry *approved_next(const week_batch_walk *walk, const week_batch_group *group, uint64_t after_seq) {
    const posts_state *posts = walk->plan.scan->posts;
    const uint32_t count = posts_counted(walk);
    const posts_entry *next = NULL;
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &posts->entries[index];
        if (entry->state != EDITORIAL_POST_APPROVED_STATE || entry->updated_us != walk->now_us || entry->updated_seq <= after_seq) {
            continue;
        }
        if (is_own(walk->plan.scan->override, entry) || !week_batch_in_group(walk->plan.scan, group, entry)) continue;
        if (next == NULL || entry->updated_seq < next->updated_seq) next = entry;
    }
    return next;
}

static void book_listed(week_batch_walk *walk, const week_batch_group *group, week_batch_seen_fn seen, void *context) {
    const week_batch_override *override = walk->plan.scan->override;
    for (uint32_t index = 0u; index < override->approved_count; index++) {
        const posts_entry *entry = posts_find(walk->plan.scan->posts, override->approved_ids[index]);
        if (entry != NULL && week_batch_in_group(walk->plan.scan, group, entry)) book_one(walk, entry, seen, context);
    }
    if (override->asked_id == NULL) return;
    const posts_entry *asked = posts_find(walk->plan.scan->posts, override->asked_id);
    if (asked != NULL && !is_listed(override, asked) && week_batch_in_group(walk->plan.scan, group, asked)) {
        book_one(walk, asked, seen, context);
    }
}

static void book_late(week_batch_walk *walk, const week_batch_group *group, week_batch_seen_fn seen, void *context) {
    const week_batch_override *override = walk->plan.scan->override;
    const posts_entry *entry = NULL;
    if (override != NULL && override->asked_id != NULL) {
        book_listed(walk, group, seen, context);
        return;
    }
    for (entry = approved_next(walk, group, 0u); entry != NULL; entry = approved_next(walk, group, entry->updated_seq)) {
        book_one(walk, entry, seen, context);
    }
    if (override == NULL || override->has_post == 0u) return;
    entry = posts_find(walk->plan.scan->posts, override->post_id);
    if (entry != NULL && is_new(walk, entry) && week_batch_in_group(walk->plan.scan, group, entry)) {
        book_one(walk, entry, seen, context);
    }
}

void week_batch_walk_book(week_batch_walk *walk, const week_batch_group *group, week_batch_seen_fn seen, void *context) {
    const posts_state *posts = walk->plan.scan->posts;
    const uint32_t count = posts_counted(walk);
    if (walk->is_released != 0u) {
        book_late(walk, group, seen, context);
        return;
    }
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &posts->entries[index];
        if (week_batch_in_group(walk->plan.scan, group, entry)) book_one(walk, entry, seen, context);
    }
}
