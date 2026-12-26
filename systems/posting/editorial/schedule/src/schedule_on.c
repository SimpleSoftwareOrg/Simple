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

static void wake_after_schedule(ev_out *out, const schedule_state *state) {
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, need, state->wake_s);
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
    wake_after_schedule(out, state);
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

void schedule_on_pub_failed(const ev_view *view, const ev_head *head, const editorial_pub_failed *event, ev_out *out) {
    const schedule_entry *entry;
    schedule_missed_item item;
    if (!ev_time_known(head)) return;
    entry = schedule_find_refused_late(schedule_read_schedule(view), schedule_read_posts(view), event,
                                       schedule_time_us_to_utc(head->time_us));
    if (entry == NULL) return;
    schedule_fill_missed(entry, &item);
    emit_missed_item(out, &item);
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

static void emit_due(ev_out *out, const schedule_tick_result *room) {
    for (uint32_t index = 0; index < room->due_count && index < SCHEDULE_DUE_BATCH_MAX; index++) {
        (void)schedule_emit_pub_due(out, &room->due[index]);
    }
}

static void emit_missed(ev_out *out, const schedule_tick_result *room) {
    for (uint32_t index = 0; index < room->missed_count && index < SCHEDULE_DUE_BATCH_MAX; index++) {
        emit_missed_item(out, &room->missed[index]);
    }
}

void schedule_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const schedule_state *state = schedule_read_schedule(view);
    schedule_tick_result *room = get_scratch(out);
    if (state == NULL || room == NULL) return;
    const schedule_sources sources = {.state = state, .content = schedule_read_content(view), .posts = schedule_read_posts(view),
                                      .rules = schedule_read_rules(view)};
    if (!schedule_tick_with(&sources, head, event, room)) return;
    const schedule_others others = {.publications = schedule_read_publications(view), .posts = sources.posts};
    if (others.publications != NULL && ev_time_known(head)) {
        schedule_collect_begun(state, &others, schedule_time_us_to_utc(head->time_us), room);
    }
    emit_due(out, room);
    emit_missed(out, room);
    maybe_wake_after_tick(out, room, event);
}
