#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/costs/src/costs_glue.h"

static void costs_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_asked event;
    memcpy(&event, payload, sizeof event);
    costs_on_asked(view, head, &event, out);
}

static void costs_thunk_seat_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_seat_ended event;
    memcpy(&event, payload, sizeof event);
    costs_on_seat_ended(view, head, &event, out);
}

static void costs_thunk_limit_seen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_limit_seen event;
    memcpy(&event, payload, sizeof event);
    costs_on_limit_seen(view, head, &event, out);
}

static void costs_thunk_purse_used(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_purse_used event;
    memcpy(&event, payload, sizeof event);
    costs_on_purse_used(view, head, &event, out);
}

static void costs_book_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    crew_asked event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_asked(state, head, &event);
}

static void costs_book_thunk_seat_given(void *state, const ev_head *head, const unsigned char *payload) {
    crew_seat_given event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    costs_book_on_seat_given(state, head, &event, tail);
}

static void costs_book_thunk_seat_ended(void *state, const ev_head *head, const unsigned char *payload) {
    crew_seat_ended event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_seat_ended(state, head, &event);
}

static void costs_book_thunk_cost(void *state, const ev_head *head, const unsigned char *payload) {
    crew_seat_cost event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_cost(state, head, &event);
}

static void costs_book_thunk_limit_seen(void *state, const ev_head *head, const unsigned char *payload) {
    crew_limit_seen event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_limit_seen(state, head, &event);
}

static void costs_book_thunk_purse_used(void *state, const ev_head *head, const unsigned char *payload) {
    crew_purse_used event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_purse_used(state, head, &event);
}

static void costs_book_thunk_goal_priced(void *state, const ev_head *head, const unsigned char *payload) {
    crew_goal_priced event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_goal_priced(state, head, &event);
}

static void costs_book_thunk_goal_over(void *state, const ev_head *head, const unsigned char *payload) {
    crew_goal_over event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_goal_over(state, head, &event);
}

static const ev_emit costs_asked_emits[] = {
    {.kind = CREW_KIND_GOAL_PRICED, .most = 1, .entry = &crew_goal_priced_entry},
    {.kind = CREW_KIND_GOAL_OVER, .most = 1, .entry = &crew_goal_over_entry},
    {.kind = CREW_KIND_ANSWERED, .most = 1, .entry = &crew_answered_entry},
};

static const ev_emit costs_seat_ended_emits[] = {
    {.kind = CREW_KIND_SEAT_COST, .most = 1, .entry = &crew_seat_cost_entry},
    {.kind = CREW_KIND_GOAL_OVER, .most = 1, .entry = &crew_goal_over_entry},
};

static const ev_emit costs_limit_seen_emits[] = {
    {.kind = CREW_KIND_SEAT_COST, .most = COSTS_EMIT_MOST, .entry = &crew_seat_cost_entry},
    {.kind = CREW_KIND_GOAL_OVER, .most = COSTS_EMIT_MOST, .entry = &crew_goal_over_entry},
};

static const ev_emit costs_purse_used_emits[] = {
    {.kind = CREW_KIND_SEAT_COST, .most = 1, .entry = &crew_seat_cost_entry},
};

static const ev_handler costs_handlers[] = {
    {.kind = CREW_KIND_ASKED, .least = sizeof(crew_asked), .entry = &crew_asked_entry, .handle = costs_thunk_asked,
     .emits = costs_asked_emits, .emit_count = sizeof costs_asked_emits / sizeof costs_asked_emits[0]},
    {.kind = CREW_KIND_SEAT_ENDED, .least = sizeof(crew_seat_ended), .entry = &crew_seat_ended_entry,
     .handle = costs_thunk_seat_ended, .emits = costs_seat_ended_emits,
     .emit_count = sizeof costs_seat_ended_emits / sizeof costs_seat_ended_emits[0]},
    {.kind = CREW_KIND_LIMIT_SEEN, .least = sizeof(crew_limit_seen), .entry = &crew_limit_seen_entry,
     .handle = costs_thunk_limit_seen, .emits = costs_limit_seen_emits,
     .emit_count = sizeof costs_limit_seen_emits / sizeof costs_limit_seen_emits[0]},
    {.kind = CREW_KIND_PURSE_USED, .least = sizeof(crew_purse_used), .entry = &crew_purse_used_entry,
     .handle = costs_thunk_purse_used, .emits = costs_purse_used_emits,
     .emit_count = sizeof costs_purse_used_emits / sizeof costs_purse_used_emits[0]},
};

static const ev_fold costs_book_folds[] = {
    {.kind = CREW_KIND_ASKED, .least = sizeof(crew_asked), .entry = &crew_asked_entry, .fold = costs_book_thunk_asked},
    {.kind = CREW_KIND_SEAT_GIVEN, .least = sizeof(crew_seat_given), .entry = &crew_seat_given_entry,
     .fold = costs_book_thunk_seat_given},
    {.kind = CREW_KIND_SEAT_ENDED, .least = sizeof(crew_seat_ended), .entry = &crew_seat_ended_entry,
     .fold = costs_book_thunk_seat_ended},
    {.kind = CREW_KIND_SEAT_COST, .least = sizeof(crew_seat_cost), .entry = &crew_seat_cost_entry,
     .fold = costs_book_thunk_cost},
    {.kind = CREW_KIND_LIMIT_SEEN, .least = sizeof(crew_limit_seen), .entry = &crew_limit_seen_entry,
     .fold = costs_book_thunk_limit_seen},
    {.kind = CREW_KIND_PURSE_USED, .least = sizeof(crew_purse_used), .entry = &crew_purse_used_entry,
     .fold = costs_book_thunk_purse_used},
    {.kind = CREW_KIND_GOAL_PRICED, .least = sizeof(crew_goal_priced), .entry = &crew_goal_priced_entry,
     .fold = costs_book_thunk_goal_priced},
    {.kind = CREW_KIND_GOAL_OVER, .least = sizeof(crew_goal_over), .entry = &crew_goal_over_entry,
     .fold = costs_book_thunk_goal_over},
};

static const ev_selector costs_selectors[] = {
    {.name = "work.costs", .offset = offsetof(costs_state, book), .bytes = sizeof(costs_book),
     .folds = costs_book_folds, .fold_count = sizeof costs_book_folds / sizeof costs_book_folds[0]},
};

static const ev_read costs_reads[] = {
    {.selector = "work.costs", .bytes = sizeof(costs_book)},
};

const ev_module costs_module = {
    .name = "work.costs",
    .handlers = costs_handlers,
    .handler_count = sizeof costs_handlers / sizeof costs_handlers[0],
    .reads = costs_reads,
    .read_count = sizeof costs_reads / sizeof costs_reads[0],
    .selectors = costs_selectors,
    .selector_count = sizeof costs_selectors / sizeof costs_selectors[0],
    .state_bytes = sizeof(costs_state),
    .scratch_bytes = sizeof(costs_book),
};

const costs_book *costs_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(costs_book));
}

bool costs_emit_seat_cost(ev_out *out, const crew_seat_cost *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_SEAT_COST, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool costs_emit_goal_priced(ev_out *out, const crew_goal_priced *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_GOAL_PRICED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool costs_emit_goal_over(ev_out *out, const crew_goal_over *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_GOAL_OVER, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool costs_emit_answered(ev_out *out, const crew_answered *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
