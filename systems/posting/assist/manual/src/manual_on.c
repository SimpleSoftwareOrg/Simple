#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/manual/src/manual_internal.h"

void manual_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out) {
    const manual_state *state = manual_read_state(view);
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)head;
    if (state == NULL || event->mode != EDITORIAL_MODE_MANUAL) return;
    (void)clockwake_after_step(out, ASSIST_CLOCK_WAKE, need, state->wake_s);
}

static uint32_t find_pending_due(const manual_state *state) {
    for (uint32_t idx = 0; idx < MANUAL_PENDING_CAP; idx++) {
        if (state->pending_used[idx] != 0) return idx;
    }
    return MANUAL_PENDING_CAP;
}

static void emit_manual_outcome(ev_out *out, const manual_outcome *outcome) {
    for (uint8_t idx = 0; idx < outcome->emit_count && idx < MANUAL_EMIT_MAX; idx++) {
        if (outcome->emits[idx].kind == ASSIST_MANUAL_OPENED && outcome->emits[idx].len == sizeof(assist_manual_opened)) {
            assist_manual_opened opened;
            memcpy(&opened, outcome->emits[idx].payload, sizeof opened);
            (void)manual_emit_opened(out, &opened);
        } else if (outcome->emits[idx].kind == ASSIST_MANUAL_ALERTED && outcome->emits[idx].len == sizeof(assist_manual_alerted)) {
            assist_manual_alerted alerted;
            memcpy(&alerted, outcome->emits[idx].payload, sizeof alerted);
            (void)manual_emit_alerted(out, &alerted);
        } else if (outcome->emits[idx].kind == ASSIST_REJECTED && outcome->emits[idx].len == sizeof(assist_rejected)) {
            assist_rejected rejected;
            memcpy(&rejected, outcome->emits[idx].payload, sizeof rejected);
            (void)manual_emit_rejected(out, &rejected);
        }
    }
}

static void reject_manual_pending_due(ev_out *out, const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t reason) {
    assist_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    memcpy(rejected.subject, pub_id, ASSIST_ID_BYTES);
    rejected.reason = reason;
    (void)manual_emit_rejected(out, &rejected);
}

static bool open_pending_due(const posting_content_state *content, const manual_state *state, uint32_t idx,
                             ev_out *out) {
    uint32_t room_bytes = 0;
    manual_outcome *outcome = ev_scratch(out, &room_bytes);
    manual_open_req req;
    if (outcome == NULL || room_bytes < sizeof *outcome) return false;
    memset(&req, 0, sizeof req);
    req.due = state->pending_due[idx];
    if (!posting_content_post_hash(content, req.due.post_id, req.due.revision, req.approval_hash)) {
        reject_manual_pending_due(out, req.due.pub_id, ASSIST_REJECTED_NOT_FOUND);
        return false;
    }
    (void)manual_open(state, &req, outcome);
    if (outcome->emit_count == 0) {
        reject_manual_pending_due(out, req.due.pub_id, ASSIST_REJECTED_BAD_STATE);
        return false;
    }
    emit_manual_outcome(out, outcome);
    return true;
}

typedef struct withdrawn_pub {
    const uint8_t *pub_id;
    int64_t now_utc;
    uint32_t person;
    uint8_t channel;
    uint8_t reserved[3];
} withdrawn_pub;

static void close_withdrawn(ev_out *out, const withdrawn_pub *pub) {
    assist_manual_closed closed = {.closed_utc = pub->now_utc, .person = pub->person, .channel = pub->channel,
                                   .reason = ASSIST_MANUAL_CLOSE_CANCELLED};
    memcpy(closed.pub_id, pub->pub_id, ASSIST_ID_BYTES);
    (void)manual_emit_closed(out, &closed);
}

static bool ends_unopened(const manual_open_pack *pack) {
    return pack->state == MANUAL_PACK_OPEN && pack->shown == 0 && pack->withdrawn_by != 0;
}

static bool close_first_withdrawn(const manual_state *state, int64_t now_utc, ev_out *out) {
    const manual_open_pack *first = NULL;
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        const manual_open_pack *pack = &state->open_packs[slot];
        if (!ends_unopened(pack)) continue;
        if (first != NULL) return true;
        first = pack;
    }
    if (first == NULL) return false;
    close_withdrawn(out, &(withdrawn_pub){.pub_id = first->pub_id, .now_utc = now_utc, .person = first->withdrawn_by, .channel = first->channel});
    return false;
}

void manual_on_post_withdrawn(const ev_view *view, const ev_head *head, const editorial_post_withdrawn *event, ev_out *out) {
    const manual_state *state = manual_read_state(view);
    const clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)head;
    if (state == NULL || event->person == 0) return;
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        const manual_open_pack *pack = &state->open_packs[slot];
        if (pack->state != MANUAL_PACK_OPEN || memcmp(pack->post_id, event->post_id, ASSIST_ID_BYTES) != 0) continue;
        (void)clockwake_after_step(out, ASSIST_CLOCK_WAKE, need, state->wake_s);
        return;
    }
}

static void take_pending(const ev_view *view, uint32_t idx, int64_t now_utc, ev_out *out) {
    const manual_state *state = manual_read_state(view);
    const editorial_pub_due *due = &state->pending_due[idx];
    const withdrawn_pub pub = {.pub_id = due->pub_id, .now_utc = now_utc, .person = state->pending_withdrawn_by[idx], .channel = due->channel};
    if (open_pending_due(manual_read_content(view), state, idx, out) && pub.person != 0) close_withdrawn(out, &pub);
}

void manual_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const posting_content_state *content = manual_read_content(view);
    const manual_state *state = manual_read_state(view);
    uint32_t idx = state != NULL ? find_pending_due(state) : MANUAL_PENDING_CAP;
    clockwake_need need = {.seconds = 0, .data_time = false};
    if (content == NULL || state == NULL) return;
    if (close_first_withdrawn(state, head->time_us / 1000000, out)) need.seconds = 1u;
    if (idx < MANUAL_PENDING_CAP) {
        take_pending(view, idx, head->time_us / 1000000, out);
        if (state->pending_count > 1u) need.seconds = 1u;
    }
    (void)clockwake_after_tick(out, ASSIST_CLOCK_WAKE, need, event);
}
