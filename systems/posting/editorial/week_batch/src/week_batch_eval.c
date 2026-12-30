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
        clockwake_after_tick(out, EDITORIAL_CLOCK_WAKE, clock_need, tick);
    } else {
        clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, clock_need, state != NULL ? state->wake_s : 0u);
    }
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

typedef struct week_batch_release {
    week_batch_eval *eval;
    const posts_entry *own;
    uint32_t room;
    uint32_t planned;
    uint32_t released;
    uint16_t left_out;
    uint8_t is_late;
    uint8_t is_stopped;
    const posts_entry *entries[WEEK_BATCH_EMIT_MAX];
    int64_t dues[WEEK_BATCH_EMIT_MAX];
} week_batch_release;

static bool is_own_post(const week_batch_release *release, const posts_entry *entry) {
    return release->own != NULL && memcmp(release->own->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0;
}

static void see_post(void *context, const posts_entry *entry, int64_t due_utc) {
    week_batch_release *release = context;
    if (due_utc == 0) {
        if (!is_own_post(release, entry)) release->left_out += 1u;
        return;
    }
    if (release->is_late != 0u) {
        if (is_own_post(release, entry) && !emit_planned(release->eval, entry, due_utc)) release->is_stopped = 1u;
        return;
    }
    if (release->planned < release->room) {
        release->entries[release->planned] = entry;
        release->dues[release->planned] = due_utc;
    }
    release->planned += 1u;
}

static void emit_kept(week_batch_release *release, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        if (!emit_planned(release->eval, release->entries[index], release->dues[index])) return;
    }
}

static void end_week(week_batch_release *release, const week_batch_group *group) {
    editorial_week_batch_released event = {.week_day = group->week_day, .total = group->total,
                                           .left_out = release->left_out, .channel = group->channel};
    if (release->is_stopped != 0u || release->planned > release->room) {
        emit_kept(release, release->planned < release->room ? release->planned : release->room);
        release->is_stopped = 1u;
        release->room = 0u;
        return;
    }
    if (!week_batch_emit_released(release->eval->out, &event)) return;
    emit_kept(release, release->planned);
    release->room -= release->planned;
    release->released += 1u;
    release->is_stopped = release->released >= WEEK_BATCH_RELEASED_MAX ? 1u : 0u;
}

static void release_week(week_batch_release *release, week_batch_walk *walk, const week_batch_group *group) {
    release->is_late = walk->is_released;
    release->planned = 0u;
    release->left_out = group->blocking;
    week_batch_walk_book(walk, group, see_post, release);
    if (release->is_late == 0u) end_week(release, group);
}

static void release_channel(week_batch_release *release, uint8_t channel) {
    week_batch_eval *eval = release->eval;
    week_batch_walk walk = {.plan = {.scan = &eval->scan, .room = eval->room, .now_utc = eval->now_utc},
                            .batch = eval->batch, .need = &eval->need, .now_us = eval->now_us};
    week_batch_group group;
    week_batch_walk_open(&walk, channel);
    while (week_batch_walk_next(&walk, &group)) {
        release_week(release, &walk, &group);
    }
}

static const posts_entry *new_approval(const week_batch_eval *eval) {
    const week_batch_override *override = eval->scan.override;
    if (override == NULL || override->has_post == 0u || override->post_state != EDITORIAL_POST_APPROVED_STATE) return NULL;
    return posts_find(eval->scan.posts, override->post_id);
}

static uint32_t emit_room(const week_batch_eval *eval, const posts_entry *own) {
    int32_t week_day = 0;
    if (own == NULL || !rules_week_day(eval->scan.rules, own->event_start_utc, &week_day) ||
        !week_batch_is_released(eval->batch, own->channel, week_day)) {
        return WEEK_BATCH_EMIT_MAX;
    }
    return WEEK_BATCH_EMIT_MAX - 1u;
}

__attribute__((noinline)) static void release_all(week_batch_eval *eval) {
    week_batch_release release = {.eval = eval, .own = new_approval(eval)};
    release.room = emit_room(eval, release.own);
    for (uint8_t channel = 1u; channel <= EDITORIAL_CHANNELS_MAX; channel++) {
        release_channel(&release, channel);
    }
    if (release.is_stopped != 0u) week_batch_note_wake(&eval->need, 1u, false);
}

static bool any_waits(const week_batch_eval *eval) {
    const uint32_t count = eval->scan.posts->count > POSTS_CAP ? POSTS_CAP : eval->scan.posts->count;
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &eval->scan.posts->entries[index];
        int32_t week_day = 0;
        if (week_batch_rule_on(eval->scan.rules, eval->scan.override, entry->channel) &&
            rules_week_day(eval->scan.rules, entry->event_start_utc, &week_day) &&
            !week_batch_is_released(eval->batch, entry->channel, week_day) &&
            week_batch_effective_state(&eval->scan, entry) == EDITORIAL_POST_APPROVED_STATE) {
            return true;
        }
    }
    return false;
}

void week_batch_run(week_batch_eval *eval) {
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
        release_all(eval);
    }
    week_batch_emit_wake(eval->out, eval->tick, eval->batch, &eval->need);
}
