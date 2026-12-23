#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

bool week_batch_deadline(const rules_state *rules, uint8_t channel, int64_t earliest_start, int64_t *out_deadline) {
    int64_t lead_s = 0;
    if (rules == NULL || out_deadline == NULL || channel < 1u || channel > EDITORIAL_CHANNELS_MAX) {
        return false;
    }
    lead_s = (int64_t)rules_channel_lead_s(rules, channel);
    if (earliest_start < INT64_MIN + lead_s) {
        *out_deadline = INT64_MIN;
        return true;
    }
    *out_deadline = earliest_start - lead_s;
    return true;
}

uint32_t week_batch_wait_seconds(int64_t now_utc, int64_t target_utc) {
    int64_t difference = 0;
    uint32_t narrowed = UINT32_MAX;
    uint64_t raw = 0u;
    if (target_utc <= now_utc) {
        return 0u;
    }
    if (now_utc < 0 && target_utc > INT64_MAX + now_utc) {
        return UINT32_MAX;
    }
    difference = target_utc - now_utc;
    if (difference > (int64_t)UINT32_MAX) {
        return UINT32_MAX;
    }
    raw = (uint64_t)difference;
    memcpy(&narrowed, &raw, sizeof narrowed);
    return narrowed;
}

void week_batch_note_wake(week_batch_wake_need *need, uint32_t seconds, bool data_time) {
    if (need == NULL || seconds == 0u) {
        return;
    }
    if (need->active == 0u || seconds < need->seconds) {
        need->seconds = seconds;
        need->data_time = data_time ? 1u : 0u;
        need->active = 1u;
        return;
    }
    if (seconds == need->seconds && !data_time) {
        need->data_time = 0u;
    }
}

void week_batch_emit_wake(ev_out *out, const clock_tick *tick, const week_batch_state *state,
                          const week_batch_wake_need *need) {
    clockwake_need clock_need;
    uint32_t longest_s = 0u;
    if (out == NULL || need == NULL || need->active == 0u || need->seconds == 0u) {
        return;
    }
    clock_need.seconds = need->seconds;
    clock_need.data_time = need->data_time != 0u;
    longest_s = need->seconds > EDITORIAL_SOON_S ? CLOCKWAKE_DATA_MAX_S : EDITORIAL_SOON_WAIT_MAX_S;
    if (clock_need.data_time && clock_need.seconds > longest_s) {
        clock_need.seconds = longest_s;
    }
    if (tick != NULL) {
        (void)clockwake_after_tick(out, EDITORIAL_CLOCK_WAKE, clock_need, tick);
    } else {
        (void)clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, clock_need, state != NULL ? state->wake_s : 0u);
    }
}

static bool is_new_approval(const week_batch_eval *eval, const posts_entry *entry) {
    const week_batch_override *override = eval->scan.override;
    return override != NULL && override->has_post != 0u && override->post_state == EDITORIAL_POST_APPROVED_STATE &&
           override->revision == entry->revision && memcmp(override->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0;
}

static week_batch_plan plan_for(const week_batch_eval *eval, const week_batch_group *group, int64_t deadline_utc) {
    const week_batch_override *override = eval->scan.override;
    week_batch_plan plan = {.scan = &eval->scan, .room = eval->room, .now_utc = eval->now_utc,
                            .deadline_utc = deadline_utc};
    if (group->blocking > 0u && (override == NULL || override->has_rule == 0u)) {
        plan.at_deadline = 1u;
    }
    return plan;
}

static void note_due_wake(week_batch_eval *eval, int64_t due_utc) {
    uint32_t seconds = week_batch_wait_seconds(eval->now_utc, due_utc);
    week_batch_note_wake(&eval->need, seconds == 0u ? 1u : seconds, seconds != 0u);
}

static bool emit_planned(week_batch_eval *eval, const posts_entry *entry, int64_t due_utc) {
    editorial_post_scheduled event = {.due_utc = due_utc, .revision = entry->revision, .channel = entry->channel};
    memcpy(event.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    if (!week_batch_emit_post_scheduled(eval->out, &event)) {
        return false;
    }
    note_due_wake(eval, due_utc);
    return true;
}

static void count_group(week_batch_eval *eval, const week_batch_group *group, week_batch_plan plan) {
    uint32_t count = eval->scan.posts->count > POSTS_CAP ? POSTS_CAP : eval->scan.posts->count;
    eval->planned = 0u;
    eval->left_out = group->blocking;
    week_batch_plan_open(&plan, group);
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &eval->scan.posts->entries[index];
        int64_t due_utc = 0;
        if (!week_batch_in_group(&eval->scan, group, entry)) {
            continue;
        }
        if (week_batch_plan_due(&plan, entry, &due_utc)) {
            eval->planned += 1u;
        } else if (!is_new_approval(eval, entry)) {
            eval->left_out += 1u;
        }
    }
}

static void emit_group(week_batch_eval *eval, const week_batch_group *group, week_batch_plan plan) {
    uint32_t count = eval->scan.posts->count > POSTS_CAP ? POSTS_CAP : eval->scan.posts->count;
    uint32_t emitted = 0u;
    week_batch_plan_open(&plan, group);
    for (uint32_t index = 0u; index < count && emitted < WEEK_BATCH_EMIT_MAX; index++) {
        const posts_entry *entry = &eval->scan.posts->entries[index];
        int64_t due_utc = 0;
        if (week_batch_in_group(&eval->scan, group, entry) && week_batch_plan_due(&plan, entry, &due_utc)) {
            if (!emit_planned(eval, entry, due_utc)) {
                return;
            }
            emitted += 1u;
        }
    }
}

static bool emit_release_event(const week_batch_eval *eval, const week_batch_group *group) {
    editorial_week_batch_released event = {.week_day = group->week_day, .total = group->total,
                                           .left_out = eval->left_out, .channel = group->channel};
    return week_batch_emit_released(eval->out, &event);
}

static void release_group(week_batch_eval *eval, const week_batch_group *group, int64_t deadline_utc) {
    week_batch_plan plan = plan_for(eval, group, deadline_utc);
    count_group(eval, group, plan);
    if (eval->planned > WEEK_BATCH_EMIT_MAX) {
        week_batch_note_wake(&eval->need, 1u, false);
    } else if (!emit_release_event(eval, group)) {
        return;
    }
    emit_group(eval, group, plan);
}

static bool waits_for_batch(const week_batch_eval *eval, const posts_entry *entry) {
    int32_t week_day = 0;
    if (!week_batch_rule_on(eval->scan.rules, eval->scan.override, entry->channel)) {
        return false;
    }
    if (entry->event_start_utc <= eval->now_utc - WEEK_BATCH_LOOK_BACK_S && !is_new_approval(eval, entry)) {
        return false;
    }
    return rules_week_day(eval->scan.rules, entry->event_start_utc, &week_day) &&
           !week_batch_is_released(eval->batch, entry->channel, week_day) &&
           week_batch_effective_state(&eval->scan, entry) == EDITORIAL_POST_APPROVED_STATE;
}

static bool group_is_ready(week_batch_eval *eval, const week_batch_group *group, int64_t *out_deadline) {
    if (!week_batch_deadline(eval->scan.rules, group->channel, group->earliest_start, out_deadline)) {
        return false;
    }
    if (group->blocking == 0u || eval->now_utc >= *out_deadline) {
        return true;
    }
    week_batch_note_wake(&eval->need, week_batch_wait_seconds(eval->now_utc, *out_deadline), true);
    return false;
}

static bool seen_before(week_batch_weeks *weeks, uint8_t channel, int32_t week_day) {
    for (uint32_t index = 0u; index < weeks->count; index++) {
        if (weeks->seen[index].channel == channel && weeks->seen[index].week_day == week_day) {
            return true;
        }
    }
    if (weeks->count < WEEK_BATCH_SEEN_MAX) {
        weeks->seen[weeks->count] = (week_batch_week){.week_day = week_day, .channel = channel};
        weeks->count += 1u;
    }
    return false;
}

static bool next_week(const week_batch_eval *eval, week_batch_weeks *weeks, const posts_entry *entry,
                      week_batch_group *group) {
    int32_t week_day = 0;
    return waits_for_batch(eval, entry) && rules_week_day(eval->scan.rules, entry->event_start_utc, &week_day) &&
           !seen_before(weeks, entry->channel, week_day) && week_batch_entry_group(&eval->scan, entry, group);
}

static bool is_group(const week_batch_group *left, const week_batch_group *right) {
    return left->channel == right->channel && left->week_day == right->week_day;
}

static bool pick_ready_group(week_batch_eval *eval, week_batch_group *chosen, int64_t *out_deadline) {
    uint32_t count = eval->scan.posts->count > POSTS_CAP ? POSTS_CAP : eval->scan.posts->count;
    week_batch_weeks weeks = {.count = 0u};
    memset(chosen, 0, sizeof *chosen);
    for (uint32_t index = 0u; index < count; index++) {
        week_batch_group group;
        int64_t deadline_utc = 0;
        if (!next_week(eval, &weeks, &eval->scan.posts->entries[index], &group) ||
            is_group(&group, chosen) || !group_is_ready(eval, &group, &deadline_utc)) {
            continue;
        }
        if (chosen->has_any != 0u) {
            week_batch_note_wake(&eval->need, 1u, false);
            break;
        }
        *chosen = group;
        *out_deadline = deadline_utc;
    }
    return chosen->has_any != 0u;
}

static const posts_entry *approved_next(const week_batch_eval *eval, const week_batch_group *group, uint64_t after_seq) {
    uint32_t count = eval->scan.posts->count > POSTS_CAP ? POSTS_CAP : eval->scan.posts->count;
    const posts_entry *next = NULL;
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &eval->scan.posts->entries[index];
        if (entry->state != EDITORIAL_POST_APPROVED_STATE || entry->updated_us != eval->now_us || entry->updated_seq <= after_seq) {
            continue;
        }
        if (week_batch_in_group(&eval->scan, group, entry) && (next == NULL || entry->updated_seq < next->updated_seq)) {
            next = entry;
        }
    }
    return next;
}

static void book_approved_together(const week_batch_eval *eval, const week_batch_group *group, week_batch_plan *plan) {
    const posts_entry *entry = approved_next(eval, group, 0u);
    while (entry != NULL) {
        int64_t due_utc = 0;
        (void)week_batch_plan_due(plan, entry, &due_utc);
        entry = approved_next(eval, group, entry->updated_seq);
    }
}

static void plan_late_approval(week_batch_eval *eval) {
    const week_batch_override *override = eval->scan.override;
    week_batch_plan plan = {.scan = &eval->scan, .room = eval->room, .now_utc = eval->now_utc};
    const posts_entry *entry = NULL;
    week_batch_group group;
    int64_t due_utc = 0;
    if (override == NULL || override->has_post == 0u) {
        return;
    }
    entry = posts_find(eval->scan.posts, override->post_id);
    if (entry == NULL || !is_new_approval(eval, entry) || !week_batch_entry_group(&eval->scan, entry, &group) ||
        !week_batch_in_group(&eval->scan, &group, entry) || !week_batch_is_released(eval->batch, group.channel, group.week_day)) {
        return;
    }
    week_batch_plan_open(&plan, &group);
    book_approved_together(eval, &group, &plan);
    if (week_batch_plan_due(&plan, entry, &due_utc)) {
        (void)emit_planned(eval, entry, due_utc);
    }
}

static bool any_waits(const week_batch_eval *eval) {
    uint32_t count = eval->scan.posts->count > POSTS_CAP ? POSTS_CAP : eval->scan.posts->count;
    for (uint32_t index = 0u; index < count; index++) {
        if (waits_for_batch(eval, &eval->scan.posts->entries[index])) {
            return true;
        }
    }
    return false;
}

void week_batch_run(week_batch_eval *eval) {
    week_batch_group group;
    int64_t deadline_utc = 0;
    if (eval == NULL || eval->scan.posts == NULL || eval->scan.rules == NULL || eval->batch == NULL ||
        eval->out == NULL) {
        return;
    }
    memset(&eval->need, 0, sizeof eval->need);
    if (eval->now_known == 0u) {
        if (any_waits(eval)) {
            week_batch_note_wake(&eval->need, CLOCKWAKE_UNKNOWN_S, false);
        }
    } else {
        plan_late_approval(eval);
        if (pick_ready_group(eval, &group, &deadline_utc)) {
            release_group(eval, &group, deadline_utc);
        }
    }
    week_batch_emit_wake(eval->out, eval->tick, eval->batch, &eval->need);
}
