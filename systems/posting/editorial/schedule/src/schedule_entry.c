#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/src/schedule_internal.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

typedef struct schedule_batch {
    uint32_t slots[SCHEDULE_DUE_BATCH_MAX + 1u];
    uint32_t len;
} schedule_batch;

void schedule_init(schedule_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
    state->missed_limit_s = SCHEDULE_MISSED_DEFAULT_S;
}

bool schedule_set_missed_limit(schedule_state *state, uint32_t limit_s) {
    if (state == NULL) return false;
    if (!posting_missed_limit_valid(limit_s)) return false;
    state->missed_limit_s = limit_s;
    return true;
}

uint32_t schedule_missed_limit(const schedule_state *state) {
    if (state == NULL) return SCHEDULE_MISSED_DEFAULT_S;
    return posting_missed_limit(state->missed_limit_s);
}

static bool fold_post_tailed(schedule_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == EDITORIAL_POST_WITHDRAWN && head->len >= EDITORIAL_POST_WITHDRAWN_BYTES) {
        editorial_post_withdrawn event;
        ev_bytes tail = {.bytes = bytes + EDITORIAL_POST_WITHDRAWN_BYTES,
                         .len = head->len - EDITORIAL_POST_WITHDRAWN_BYTES};
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_post_withdrawn(state, head, &event, tail);
        return true;
    }
    if (head->kind == EDITORIAL_POST_REJECTED && head->len >= EDITORIAL_POST_REJECTED_BYTES) {
        editorial_post_rejected event;
        ev_bytes tail = {.bytes = bytes + EDITORIAL_POST_REJECTED_BYTES,
                         .len = head->len - EDITORIAL_POST_REJECTED_BYTES};
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_post_rejected(state, head, &event, tail);
        return true;
    }
    return false;
}

static bool fold_channel_tailed(schedule_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == EDITORIAL_CHANNEL_SET && head->len >= EDITORIAL_CHANNEL_SET_BYTES) {
        editorial_channel_set event;
        ev_bytes tail = {.bytes = bytes + EDITORIAL_CHANNEL_SET_BYTES,
                         .len = head->len - EDITORIAL_CHANNEL_SET_BYTES};
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_channel_set(state, head, &event, tail);
        return true;
    }
    if (head->kind == EDITORIAL_CHANNEL_DESC && head->len >= EDITORIAL_CHANNEL_DESC_BYTES) {
        editorial_channel_desc event;
        ev_bytes tail = {.bytes = bytes + EDITORIAL_CHANNEL_DESC_BYTES,
                         .len = head->len - EDITORIAL_CHANNEL_DESC_BYTES};
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_channel_desc(state, head, &event, tail);
        return true;
    }
    return false;
}

static bool fold_fixed_post(schedule_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == EDITORIAL_POST_APPROVED && head->len == EDITORIAL_POST_APPROVED_BYTES) {
        editorial_post_approved event;
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_post_approved(state, head, &event);
        return true;
    }
    if (head->kind == EDITORIAL_POST_SCHEDULED && head->len == EDITORIAL_POST_SCHEDULED_BYTES) {
        editorial_post_scheduled event;
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_post_scheduled(state, head, &event);
        return true;
    }
    return false;
}

static bool fold_missed(schedule_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == EDITORIAL_POST_MISSED && head->len == EDITORIAL_POST_MISSED_BYTES) {
        editorial_post_missed event;
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_post_missed(state, head, &event);
        return true;
    }
    if (head->kind == EDITORIAL_MISSED_LIMIT_SET && head->len == EDITORIAL_MISSED_LIMIT_SET_BYTES) {
        editorial_missed_limit_set event;
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_missed_limit_set(state, head, &event);
        return true;
    }
    return false;
}

static bool fold_online(schedule_state *state, const ev_head *head, const unsigned char *bytes) {
    editorial_pub_live event;
    if (head->kind != EDITORIAL_PUB_LIVE || head->len < EDITORIAL_PUB_LIVE_BYTES) return false;
    memcpy(&event, bytes, sizeof event);
    schedule_state_on_pub_live(state, head, &event);
    return true;
}

static bool fold_fixed_other(schedule_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == EDITORIAL_POST_STALE && head->len == EDITORIAL_POST_STALE_BYTES) {
        editorial_post_stale event;
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_post_stale(state, head, &event);
        return true;
    }
    if (head->kind == EDITORIAL_PUB_DUE && head->len == EDITORIAL_PUB_DUE_BYTES) {
        editorial_pub_due event;
        memcpy(&event, bytes, sizeof event);
        schedule_state_on_pub_due(state, head, &event);
        return true;
    }
    return fold_online(state, head, bytes) || fold_missed(state, head, bytes);
}

bool schedule_fold(schedule_state *state, const ev_head *head, const void *payload) {
    const unsigned char *bytes = payload;
    uint32_t before;
    bool handled;
    if (state == NULL || head == NULL || (head->len > 0 && payload == NULL)) return false;
    before = state->unapplied;
    handled = fold_fixed_post(state, head, bytes) || fold_fixed_other(state, head, bytes) ||
              fold_post_tailed(state, head, bytes) || fold_channel_tailed(state, head, bytes);
    if (!handled) {
        schedule_bump(&state->unapplied);
        return false;
    }
    return state->unapplied == before;
}

void schedule_fold_tick(schedule_state *state, const ev_head *head, const clock_tick *tick) {
    if (state == NULL || head == NULL || tick == NULL) return;
    state->wake_s = 0u;
    state->wake_s_pending = 0u;
    if (!ev_time_known(head)) return;
    state->last_tick_utc = schedule_time_us_to_utc(head->time_us);
    state->has_tick = 1u;
    schedule_recompute_wake(state, state->last_tick_utc, true, tick->at_s);
}

static bool may_be_missed(const schedule_entry *entry) {
    return entry->state == EDITORIAL_POST_SCHEDULED_STATE && entry->missed == 0;
}

bool schedule_mark_missed(schedule_state *state, const schedule_missed_item *item) {
    uint32_t slot;
    if (state == NULL || item == NULL) return false;
    slot = schedule_find_post_slot(state, item->post_id);
    if (slot == SCHEDULE_NO_SLOT || state->entries[slot].revision != item->revision ||
        state->entries[slot].channel != item->channel || !may_be_missed(&state->entries[slot])) {
        return false;
    }
    state->entries[slot].missed = 1u;
    schedule_bump(&state->missed_count);
    schedule_recompute_wake(state, state->last_tick_utc, state->has_tick != 0, 0u);
    return true;
}

static bool reject_request(const schedule_state *state, const uint8_t subject[EDITORIAL_ID_BYTES], uint8_t reason,
                           schedule_result *result) {
    memset(result, 0, sizeof *result);
    memcpy(result->rejected.subject, subject, EDITORIAL_ID_BYTES);
    result->rejected.reason = reason;
    result->wake = state->wake;
    result->accepted = false;
    return false;
}

static uint8_t check_request_fields(const schedule_req *request) {
    if (request->actor != EDITORIAL_ORIGIN_SYSTEM && request->actor != EDITORIAL_ORIGIN_PERSON) {
        return EDITORIAL_REJECTED_BAD_TRANSITION;
    }
    if (!schedule_is_zero(request->reserved, sizeof request->reserved) ||
        !schedule_is_zero(request->fact.reserved, sizeof request->fact.reserved)) {
        return EDITORIAL_REJECTED_BAD_RULE;
    }
    if (request->fact.channel == 0 || request->fact.channel > EDITORIAL_CHANNELS_MAX) {
        return EDITORIAL_REJECTED_BAD_CHANNEL;
    }
    if (schedule_is_zero(request->fact.post_id, EDITORIAL_ID_BYTES) || request->fact.revision == 0) {
        return EDITORIAL_REJECTED_BAD_RULE;
    }
    return 0;
}

static bool request_allowed_for_entry(const schedule_entry *entry, const schedule_req *request) {
    if (entry->revision != request->fact.revision) return false;
    if (entry->state == EDITORIAL_POST_APPROVED_STATE) return true;
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return request->actor == EDITORIAL_ORIGIN_PERSON && entry->channel == request->fact.channel &&
           (entry->fired != SCHEDULE_FIRED || entry->missed != 0);
}

static void add_preview_time(schedule_slot_scan *scan, int64_t due_utc, int64_t now_utc, bool has_now) {
    if (!scan->has_earliest || due_utc < scan->earliest_utc) {
        scan->earliest_utc = due_utc;
        scan->has_earliest = true;
    }
    if (has_now && due_utc <= now_utc) scan->more_waiting = true;
}

static void preview_request_wake(const schedule_state *state, uint32_t target_slot, int64_t due_utc,
                                 schedule_wake *out) {
    schedule_slot_scan scan;
    uint32_t count = schedule_safe_post_count(state);
    bool has_now = state->has_tick != 0;
    int64_t now_utc = state->last_tick_utc;
    memset(&scan, 0, sizeof scan);
    for (uint32_t slot = 0; slot < count; slot++) {
        if (slot == target_slot || !schedule_entry_waiting(&state->entries[slot])) continue;
        add_preview_time(&scan, state->entries[slot].due_utc, now_utc, has_now);
    }
    add_preview_time(&scan, due_utc, now_utc, has_now);
    schedule_build_wake(&scan, now_utc, has_now, out);
    schedule_mark_replaces(&state->wake, out);
}

static uint8_t missing_slot_reason(const schedule_state *state) {
    return schedule_safe_post_count(state) >= SCHEDULE_POSTS_CAP ? EDITORIAL_REJECTED_FULL
                                                                   : EDITORIAL_REJECTED_BAD_TRANSITION;
}

bool schedule_request(const schedule_state *state, const schedule_req *request, schedule_result *result) {
    uint8_t reason;
    uint32_t slot;
    if (state == NULL || request == NULL || result == NULL) return false;
    reason = check_request_fields(request);
    if (reason != 0) return reject_request(state, request->fact.post_id, reason, result);
    slot = schedule_find_post_slot(state, request->fact.post_id);
    if (slot == SCHEDULE_NO_SLOT) {
        return reject_request(state, request->fact.post_id, missing_slot_reason(state), result);
    }
    if (!request_allowed_for_entry(&state->entries[slot], request)) {
        return reject_request(state, request->fact.post_id, EDITORIAL_REJECTED_BAD_TRANSITION, result);
    }
    memset(result, 0, sizeof *result);
    result->scheduled = request->fact;
    result->accepted = true;
    preview_request_wake(state, slot, request->fact.due_utc, &result->wake);
    return true;
}

static bool entry_before(const schedule_entry *left, const schedule_entry *right) {
    if (left->due_utc != right->due_utc) return left->due_utc < right->due_utc;
    return memcmp(left->post_id, right->post_id, EDITORIAL_ID_BYTES) < 0;
}

static void insert_sorted_slot(schedule_batch *batch, const schedule_state *state, uint32_t candidate) {
    uint32_t cap = SCHEDULE_DUE_BATCH_MAX + 1u;
    uint32_t pos = batch->len;
    while (pos > 0 && entry_before(&state->entries[candidate], &state->entries[batch->slots[pos - 1u]])) {
        if (pos < cap) batch->slots[pos] = batch->slots[pos - 1u];
        pos -= 1u;
    }
    if (pos < cap) batch->slots[pos] = candidate;
    if (batch->len < cap) batch->len += 1u;
}

static bool is_due_candidate(const schedule_state *state, uint32_t slot, int64_t now_utc) {
    const schedule_entry *entry = &state->entries[slot];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!schedule_entry_waiting(entry) || entry->due_utc > now_utc) return false;
    if (entry->channel == 0 || entry->channel > EDITORIAL_CHANNELS_MAX || entry->revision == 0) return false;
    if (!publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) return false;
    return entry->fired != SCHEDULE_NOT_FIRED || schedule_find_fired_slot(state, pub_id) == SCHEDULE_NO_SLOT;
}

static void emit_due_item(const schedule_state *state, const schedule_entry *entry, schedule_tick_result *result) {
    editorial_pub_due item;
    memset(&item, 0, sizeof item);
    if (!publications_key(entry->post_id, entry->revision, entry->channel, item.pub_id)) return;
    memcpy(item.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    item.due_utc = entry->due_utc;
    item.revision = entry->revision;
    item.attempt = 0u;
    item.channel = entry->channel;
    item.mode = schedule_channel_mode(state, entry->channel);
    result->due[result->due_count] = item;
    result->due_count += 1u;
}

static void emit_missed_item(const schedule_entry *entry, schedule_tick_result *result) {
    schedule_fill_missed(entry, &result->missed[result->missed_count]);
    result->missed_count += 1u;
}

static void drain_due_batch(const schedule_state *state, const schedule_batch *batch,
                            schedule_tick_result *result) {
    for (uint32_t index = 0; index < batch->len; index++) {
        if (result->due_count < SCHEDULE_DUE_BATCH_MAX) {
            emit_due_item(state, &state->entries[batch->slots[index]], result);
        } else {
            result->more_waiting = true;
        }
    }
}

static void drain_missed_batch(const schedule_state *state, const schedule_batch *batch,
                               schedule_tick_result *result) {
    for (uint32_t index = 0; index < batch->len; index++) {
        if (result->missed_count < SCHEDULE_DUE_BATCH_MAX) {
            emit_missed_item(&state->entries[batch->slots[index]], result);
        } else {
            result->more_waiting = true;
        }
    }
}

typedef enum due_fate { DUE_IS_SENT, DUE_IS_MISSED, DUE_IS_HELD } due_fate;

static bool schedule_text_refused(const schedule_sources *sources, const schedule_entry *entry) {
    core_str_t text;
    rules_post_text_req request;
    rules_text_answer answer;
    if (sources->rules == NULL || sources->posts == NULL) return false;
    text = posts_text_of(sources->posts, entry->post_id);
    if (text.ptr == NULL) return true;
    request = (rules_post_text_req){.bytes = (const uint8_t *)text.ptr, .length = text.len, .channel = entry->channel};
    rules_check_post_text(sources->rules, &request, &answer);
    return answer.allowed != 1u;
}

static bool is_held_back(const schedule_sources *sources, const schedule_entry *entry, int64_t now_utc) {
    return posting_content_goes_nowhere(sources->content, entry->post_id) ||
           schedule_day_turned_quiet(sources->state, sources->rules, entry, entry->due_utc) ||
           schedule_day_turned_quiet(sources->state, sources->rules, entry, now_utc) ||
           schedule_text_refused(sources, entry);
}

static due_fate fate_of(const schedule_sources *sources, const schedule_entry *entry, int64_t now_utc) {
    if (entry->fired == SCHEDULE_KEPT_BACK) return DUE_IS_MISSED;
    if (posting_missed_is_late(entry->due_utc, now_utc, schedule_missed_limit(sources->state))) return DUE_IS_MISSED;
    if (!posting_out_way_is_free(sources->content, entry->post_id)) return DUE_IS_MISSED;
    if (!is_held_back(sources, entry, now_utc)) return DUE_IS_SENT;
    return schedule_start_has_begun(sources->posts, entry, now_utc) ? DUE_IS_MISSED : DUE_IS_HELD;
}

static bool collect_due_batches(const schedule_sources *sources, int64_t now_utc, schedule_batch *due_batch,
                                schedule_batch *missed_batch) {
    const schedule_state *state = sources->state;
    const uint32_t count = schedule_safe_post_count(state);
    bool is_held = false;
    memset(due_batch, 0, sizeof *due_batch);
    memset(missed_batch, 0, sizeof *missed_batch);
    for (uint32_t slot = 0; slot < count; slot++) {
        if (!is_due_candidate(state, slot, now_utc)) continue;
        const due_fate fate = fate_of(sources, &state->entries[slot], now_utc);
        if (fate == DUE_IS_HELD) is_held = true;
        else insert_sorted_slot(fate == DUE_IS_MISSED ? missed_batch : due_batch, state, slot);
    }
    return is_held;
}

static void build_tick_wake(const schedule_state *state, int64_t now_utc, const clock_tick *tick,
                            schedule_tick_result *result) {
    schedule_slot_scan scan;
    uint32_t count = schedule_safe_post_count(state);
    memset(&scan, 0, sizeof scan);
    scan.more_waiting = result->more_waiting;
    for (uint32_t slot = 0; slot < count; slot++) {
        const schedule_entry *entry = &state->entries[slot];
        if (!schedule_entry_waiting(entry) || entry->due_utc <= now_utc) continue;
        add_preview_time(&scan, entry->due_utc, now_utc, false);
    }
    if (result->is_held) add_preview_time(&scan, now_utc + CLOCKWAKE_UNKNOWN_S, now_utc, false);
    if (result->more_waiting && !scan.has_earliest) {
        add_preview_time(&scan, now_utc, now_utc, false);
    }
    schedule_build_wake(&scan, now_utc, true, &result->wake);
    result->wake.from_s = result->wake.active != 0 ? tick->at_s : 0u;
    schedule_mark_replaces(&state->wake, &result->wake);
}

bool schedule_on_tick(const schedule_state *state, const ev_head *head, const clock_tick *tick,
                      schedule_tick_result *result) {
    const schedule_sources sources = {.state = state};
    return schedule_tick_with(&sources, head, tick, result);
}

bool schedule_tick_with(const schedule_sources *sources, const ev_head *head, const clock_tick *tick, schedule_tick_result *result) {
    const schedule_state *state = sources->state;
    schedule_batch due_batch;
    schedule_batch missed_batch;
    int64_t now_utc;
    if (state == NULL || head == NULL || tick == NULL || result == NULL) return false;
    memset(result, 0, sizeof *result);
    if (!ev_time_known(head)) {
        result->ignored = true;
        result->wake = state->wake;
        return true;
    }
    now_utc = schedule_time_us_to_utc(head->time_us);
    result->is_held = collect_due_batches(sources, now_utc, &due_batch, &missed_batch);
    drain_due_batch(state, &due_batch, result);
    drain_missed_batch(state, &missed_batch, result);
    build_tick_wake(state, now_utc, tick, result);
    return true;
}

const schedule_entry *schedule_find(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = schedule_find_post_slot(state, post_id);
    if (slot == SCHEDULE_NO_SLOT) return NULL;
    return &state->entries[slot];
}

bool schedule_due_utc(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], int64_t *out_due_utc) {
    const schedule_entry *entry = schedule_find(state, post_id);
    if (out_due_utc == NULL || !schedule_entry_waiting(entry)) return false;
    *out_due_utc = entry->due_utc;
    return true;
}

bool schedule_earliest_due(const schedule_state *state, int64_t *out_due_utc) {
    if (state == NULL || out_due_utc == NULL || state->has_due == 0) return false;
    *out_due_utc = state->earliest_due_utc;
    return true;
}

bool schedule_want_wake(const schedule_state *state, schedule_wake *out_wake) {
    if (state == NULL || out_wake == NULL || state->wake.active == 0) return false;
    *out_wake = state->wake;
    return true;
}

bool schedule_more_waiting(const schedule_state *state) {
    return state != NULL && state->more_waiting != 0;
}

uint32_t schedule_scheduled_count(const schedule_state *state) {
    return state == NULL ? 0u : state->scheduled_count;
}

uint32_t schedule_fired_count(const schedule_state *state) {
    return schedule_safe_fired_count(state);
}

uint32_t schedule_missed_count(const schedule_state *state) {
    return state == NULL ? 0u : state->missed_count;
}

uint32_t schedule_unapplied_count(const schedule_state *state) {
    return state == NULL ? 0u : state->unapplied;
}

bool schedule_has_fired(const schedule_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    return schedule_find_fired_slot(state, pub_id) != SCHEDULE_NO_SLOT;
}

uint8_t schedule_channel_mode(const schedule_state *state, uint8_t channel) {
    uint8_t mode;
    if (state == NULL || channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return EDITORIAL_MODE_API;
    mode = posting_channel_mode_of(state->channels[channel - 1u].mode_said);
    return mode == 0 ? EDITORIAL_MODE_API : mode;
}
