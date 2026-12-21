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
    if (out == NULL || need == NULL || need->active == 0u || need->seconds == 0u) {
        return;
    }
    clock_need.seconds = need->seconds;
    clock_need.data_time = need->data_time != 0u;
    if (tick != NULL) {
        (void)clockwake_after_tick(out, EDITORIAL_CLOCK_WAKE, clock_need, tick);
    } else {
        (void)clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, clock_need, state != NULL ? state->wake_s : 0u);
    }
}

static bool prepare_post_group(const week_batch_eval *eval, const week_batch_override *override,
                               week_batch_group *group) {
    const posts_entry *entry = posts_find(eval->scan.posts, override->post_id);
    int32_t week_day = 0;
    if (entry == NULL || !week_batch_rule_on(eval->scan.rules, override, entry->channel)) {
        return false;
    }
    if (!rules_week_day(eval->scan.rules, entry->event_start_utc, &week_day)) {
        return false;
    }
    return week_batch_group_scan(&eval->scan, entry->channel, week_day, group);
}

static bool prepare_group(const week_batch_eval *eval, week_batch_group *group) {
    const week_batch_override *override = eval->scan.override;
    if (override != NULL && override->has_post != 0u) {
        return prepare_post_group(eval, override, group);
    }
    if (override != NULL && override->has_rule != 0u) {
        if (!override->rule_enabled) {
            return false;
        }
        return week_batch_find_group(&eval->scan, true, override->rule_channel, group);
    }
    if (!week_batch_any_enabled(eval->scan.rules, eval->scan.override)) {
        return false;
    }
    return week_batch_find_group(&eval->scan, false, 0u, group);
}

static bool group_has_other(const week_batch_eval *eval, uint8_t channel, int32_t week_day) {
    uint32_t count = eval->scan.posts->count > POSTS_CAP ? POSTS_CAP : eval->scan.posts->count;
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &eval->scan.posts->entries[index];
        int32_t entry_week = 0;
        if (week_batch_effective_state(eval->scan.override, entry) != EDITORIAL_POST_APPROVED_STATE) {
            continue;
        }
        if (!week_batch_rule_on(eval->scan.rules, eval->scan.override, entry->channel)) {
            continue;
        }
        if (!rules_week_day(eval->scan.rules, entry->event_start_utc, &entry_week)) {
            continue;
        }
        if (entry->channel != channel || entry_week != week_day) {
            return true;
        }
    }
    return false;
}

static int64_t fallback_due(const week_batch_eval *eval, const posts_entry *entry) {
    return eval->now_known ? eval->now_utc : entry->event_start_utc;
}

static void fill_schedule_request(const week_batch_eval *eval, const posts_entry *entry,
                                  rules_post_req *request) {
    int64_t approved_us = week_batch_effective_approved_us(eval->scan.override, entry, eval->now_us);
    int64_t approved_utc = 0;
    memset(request, 0, sizeof *request);
    memcpy(request->event_id, entry->event_id, EDITORIAL_ID_BYTES);
    request->event_start_utc = entry->event_start_utc;
    if (!week_batch_time_utc(approved_us, &approved_utc)) {
        approved_utc = eval->now_utc;
    }
    request->approved_utc = approved_utc;
    request->channel = entry->channel;
}

static int64_t schedule_due_for(const week_batch_eval *eval, const posts_entry *entry) {
    rules_post_req request;
    rules_schedule_answer answer;
    if (eval->release_kind == WEEK_BATCH_RELEASE_LIVENESS) {
        return fallback_due(eval, entry);
    }
    fill_schedule_request(eval, entry, &request);
    rules_schedule_post(eval->scan.rules, &request, &answer);
    if (answer.allowed == 1u) {
        return answer.due_utc;
    }
    return fallback_due(eval, entry);
}

static void note_due_wake(week_batch_eval *eval, int64_t due_utc) {
    if (!eval->now_known) {
        week_batch_note_wake(&eval->need, 1u, false);
        return;
    }
    if (due_utc <= eval->now_utc) {
        week_batch_note_wake(&eval->need, 1u, false);
        return;
    }
    week_batch_note_wake(&eval->need, week_batch_wait_seconds(eval->now_utc, due_utc), true);
}

static bool entry_in_group(const week_batch_eval *eval, const week_batch_group *group,
                           const posts_entry *entry) {
    int32_t week_day = 0;
    if (week_batch_effective_state(eval->scan.override, entry) != EDITORIAL_POST_APPROVED_STATE) {
        return false;
    }
    if (entry->channel != group->channel) {
        return false;
    }
    if (!rules_week_day(eval->scan.rules, entry->event_start_utc, &week_day)) {
        return false;
    }
    return week_day == group->week_day;
}

static bool emit_one_scheduled(week_batch_eval *eval, const week_batch_group *group, uint32_t index) {
    const posts_entry *entry = &eval->scan.posts->entries[index];
    editorial_post_scheduled event;
    if (!entry_in_group(eval, group, entry)) {
        return false;
    }
    memset(&event, 0, sizeof event);
    memcpy(event.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    event.revision = entry->revision;
    event.channel = entry->channel;
    event.due_utc = schedule_due_for(eval, entry);
    if (!week_batch_emit_post_scheduled(eval->out, &event)) {
        return false;
    }
    note_due_wake(eval, event.due_utc);
    return true;
}

static void emit_scheduled_group(week_batch_eval *eval, const week_batch_group *group) {
    uint32_t count = eval->scan.posts->count > POSTS_CAP ? POSTS_CAP : eval->scan.posts->count;
    for (uint32_t index = 0u; index < count && eval->emitted < WEEK_BATCH_EMIT_MAX; index++) {
        if (emit_one_scheduled(eval, group, index)) {
            eval->emitted += 1u;
        }
    }
}

static bool emit_release_event(const week_batch_group *group, uint16_t left_out, ev_out *out) {
    editorial_week_batch_released event;
    memset(&event, 0, sizeof event);
    event.week_day = group->week_day;
    event.total = group->total;
    event.left_out = left_out;
    event.channel = group->channel;
    return week_batch_emit_released(out, &event);
}

static bool decide_record_release(week_batch_eval *eval, const week_batch_record *record) {
    if (record == NULL) {
        return false;
    }
    eval->release_kind = record->incomplete != 0u ? WEEK_BATCH_RELEASE_LIVENESS : WEEK_BATCH_RELEASE_COMPLETE;
    return true;
}

static bool decide_deadline_release(week_batch_eval *eval, const week_batch_group *group) {
    int64_t deadline = 0;
    if (group->blocking == 0u) {
        eval->emit_event = 1u;
        return true;
    }
    if (!week_batch_deadline(eval->scan.rules, group->channel, group->earliest_start, &deadline)) {
        return false;
    }
    if (eval->now_known && eval->now_utc >= deadline) {
        eval->release_kind = WEEK_BATCH_RELEASE_LIVENESS;
        eval->emit_event = 1u;
        eval->left_out = group->blocking;
        return true;
    }
    if (eval->now_known && deadline > eval->now_utc) {
        week_batch_note_wake(&eval->need, week_batch_wait_seconds(eval->now_utc, deadline), true);
    }
    return false;
}

static bool decide_release(week_batch_eval *eval, const week_batch_group *group) {
    const week_batch_record *record = week_batch_find_record(eval->batch, group->channel, group->week_day);
    eval->emit_event = 0u;
    eval->left_out = 0u;
    eval->release_kind = WEEK_BATCH_RELEASE_COMPLETE;
    if (decide_record_release(eval, record)) {
        return true;
    }
    return decide_deadline_release(eval, group);
}

static void finish_release(week_batch_eval *eval, const week_batch_group *group) {
    if (eval->emit_event != 0u) {
        if (!emit_release_event(group, eval->left_out, eval->out)) {
            return;
        }
    }
    emit_scheduled_group(eval, group);
    if (group->approved > eval->emitted) {
        week_batch_note_wake(&eval->need, 1u, false);
    }
    if (group_has_other(eval, group->channel, group->week_day)) {
        week_batch_note_wake(&eval->need, 1u, false);
    }
    week_batch_emit_wake(eval->out, eval->tick, eval->batch, &eval->need);
}

void week_batch_run(week_batch_eval *eval) {
    week_batch_group group;
    if (eval == NULL || eval->scan.posts == NULL || eval->scan.rules == NULL || eval->batch == NULL ||
        eval->out == NULL) {
        return;
    }
    memset(&eval->need, 0, sizeof eval->need);
    memset(&group, 0, sizeof group);
    if (!prepare_group(eval, &group)) {
        return;
    }
    if (group.approved == 0u || !week_batch_rule_on(eval->scan.rules, eval->scan.override, group.channel)) {
        return;
    }
    if (!decide_release(eval, &group)) {
        week_batch_emit_wake(eval->out, eval->tick, eval->batch, &eval->need);
        return;
    }
    finish_release(eval, &group);
}
