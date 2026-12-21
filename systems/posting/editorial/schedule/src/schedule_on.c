#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/schedule/src/schedule_internal.h"

static schedule_tick_result *get_scratch(ev_out *out) {
    uint32_t bytes = 0;
    void *room = ev_scratch(out, &bytes);
    if (room == NULL || bytes < sizeof(schedule_tick_result)) return NULL;
    return room;
}

static void emit_bad_rule(ev_out *out, const uint8_t subject[EDITORIAL_ID_BYTES]) {
    editorial_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    memcpy(rejected.subject, subject, EDITORIAL_ID_BYTES);
    rejected.reason = EDITORIAL_REJECTED_BAD_RULE;
    (void)schedule_emit_rejected(out, &rejected);
}

static void fill_schedule_req(schedule_req *request, const editorial_schedule_wanted *event) {
    memset(request, 0, sizeof *request);
    memcpy(request->fact.post_id, event->post_id, EDITORIAL_ID_BYTES);
    request->fact.due_utc = event->due_utc;
    request->fact.revision = event->revision;
    request->fact.channel = event->channel;
    request->actor = event->actor;
}

static void maybe_wake_after_schedule(ev_out *out, const schedule_state *state, const schedule_wake *wake) {
    if (wake->active == 0) return;
    if (wake->after_s > 0) {
        clockwake_need need = {.seconds = wake->after_s, .data_time = true};
        (void)clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, need, state->wake_s);
        return;
    }
    if (state->has_tick == 0) {
        clockwake_need need = {.seconds = 1u, .data_time = false};
        (void)clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, need, state->wake_s);
    }
}

void schedule_state_on_clock_tick(void *state, const ev_head *head, const clock_tick *event) {
    schedule_fold_tick(state, head, event);
}

void schedule_state_on_clock_wake(void *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    schedule_fold_wake(state, event);
}

void schedule_on_schedule_checked(const ev_view *view, const ev_head *head, const editorial_schedule_wanted *event,
                                  ev_out *out) {
    const schedule_state *state = schedule_read_schedule(view);
    schedule_req request;
    schedule_result result;
    (void)head;
    if (state == NULL) return;
    if (!schedule_is_zero(event->reserved, sizeof event->reserved)) {
        emit_bad_rule(out, event->post_id);
        return;
    }
    fill_schedule_req(&request, event);
    if (!schedule_request(state, &request, &result)) {
        (void)schedule_emit_rejected(out, &result.rejected);
        return;
    }
    (void)schedule_emit_post_scheduled(out, &result.scheduled);
    maybe_wake_after_schedule(out, state, &result.wake);
}

static void emit_missed_item(ev_out *out, const schedule_missed_item *item) {
    editorial_post_missed missed;
    memset(&missed, 0, sizeof missed);
    memcpy(missed.post_id, item->post_id, EDITORIAL_ID_BYTES);
    missed.due_utc = item->due_utc;
    missed.revision = item->revision;
    missed.channel = item->channel;
    (void)schedule_emit_post_missed(out, &missed);
}

static void maybe_wake_after_tick(ev_out *out, const schedule_tick_result *result, const clock_tick *event) {
    clockwake_need need = {.seconds = 0, .data_time = true};
    if (result->wake.active == 0) return;
    if (result->ignored) {
        need.seconds = CLOCKWAKE_UNKNOWN_S;
    } else if (result->wake.after_s > 0) {
        need.seconds = result->wake.after_s;
    }
    (void)clockwake_after_tick(out, EDITORIAL_CLOCK_WAKE, need, event);
}

static bool due_post_held(const ev_view *view, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    week_batch_query query = {.posts = schedule_read_posts(view), .rules = schedule_read_rules(view),
                              .batch = schedule_read_week_batch(view), .post_id = post_id};
    return week_batch_post_held(&query, NULL);
}

static void emit_unheld_due(const ev_view *view, ev_out *out, const schedule_tick_result *room) {
    for (uint32_t index = 0; index < room->due_count && index < SCHEDULE_DUE_BATCH_MAX; index++) {
        if (due_post_held(view, room->due[index].post_id)) continue;
        (void)schedule_emit_pub_due(out, &room->due[index]);
    }
}

static void emit_unheld_missed(const ev_view *view, ev_out *out, const schedule_tick_result *room) {
    for (uint32_t index = 0; index < room->missed_count && index < SCHEDULE_DUE_BATCH_MAX; index++) {
        if (due_post_held(view, room->missed[index].post_id)) continue;
        emit_missed_item(out, &room->missed[index]);
    }
}

void schedule_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const schedule_state *state = schedule_read_schedule(view);
    schedule_tick_result *room = get_scratch(out);
    if (state == NULL || room == NULL) return;
    if (!schedule_on_tick(state, head, event, room)) return;
    emit_unheld_due(view, out, room);
    emit_unheld_missed(view, out, room);
    maybe_wake_after_tick(out, room, event);
}
