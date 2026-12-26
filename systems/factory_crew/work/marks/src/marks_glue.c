#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/marks/src/marks_glue.h"

static void marks_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_asked event;
    memcpy(&event, payload, sizeof event);
    marks_on_asked(view, head, &event, out);
}

static void marks_thunk_work_judged(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    crew_work_judged event;
    memcpy(&event, payload, sizeof event);
    marks_on_work_judged(view, head, &event, out);
}

static void marks_thunk_seat_cost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    crew_seat_cost event;
    memcpy(&event, payload, sizeof event);
    marks_on_seat_cost(view, head, &event, out);
}

static void marks_book_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    crew_asked event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    marks_book_on_asked(state, head, &event, tail);
}

static void marks_book_thunk_seat_given(void *state, const ev_head *head, const unsigned char *payload) {
    crew_seat_given event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    marks_book_on_seat_given(state, head, &event, tail);
}

static void marks_book_thunk_seat_ended(void *state, const ev_head *head, const unsigned char *payload) {
    crew_seat_ended event;
    memcpy(&event, payload, sizeof event);
    marks_book_on_seat_ended(state, head, &event);
}

static void marks_book_thunk_seat_cost(void *state, const ev_head *head, const unsigned char *payload) {
    crew_seat_cost event;
    memcpy(&event, payload, sizeof event);
    marks_book_on_seat_cost(state, head, &event);
}

static void marks_book_thunk_work_judged(void *state, const ev_head *head, const unsigned char *payload) {
    crew_work_judged event;
    memcpy(&event, payload, sizeof event);
    marks_book_on_work_judged(state, head, &event);
}

static void marks_book_thunk_exam_done(void *state, const ev_head *head, const unsigned char *payload) {
    crew_exam_done event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    marks_book_on_exam_done(state, head, &event, tail);
}

static void marks_book_thunk_role_set(void *state, const ev_head *head, const unsigned char *payload) {
    crew_role_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    marks_book_on_role_set(state, head, &event, tail);
}

static const ev_emit marks_asked_emits[] = {
    {.kind = CREW_KIND_EXAM_DONE, .most = 1, .entry = &crew_exam_done_entry},
    {.kind = CREW_KIND_ROLE_SET, .most = 1, .entry = &crew_role_set_entry},
    {.kind = CREW_KIND_ANSWERED, .most = 1, .entry = &crew_answered_entry},
};

static const ev_handler marks_handlers[] = {
    {.kind = CREW_KIND_ASKED, .least = sizeof(crew_asked), .entry = &crew_asked_entry, .handle = marks_thunk_asked,
     .emits = marks_asked_emits, .emit_count = sizeof marks_asked_emits / sizeof marks_asked_emits[0]},
    {.kind = CREW_KIND_WORK_JUDGED, .least = sizeof(crew_work_judged), .entry = &crew_work_judged_entry,
     .handle = marks_thunk_work_judged},
    {.kind = CREW_KIND_SEAT_COST, .least = sizeof(crew_seat_cost), .entry = &crew_seat_cost_entry,
     .handle = marks_thunk_seat_cost},
};

static const ev_fold marks_book_folds[] = {
    {.kind = CREW_KIND_ASKED, .least = sizeof(crew_asked), .entry = &crew_asked_entry, .fold = marks_book_thunk_asked},
    {.kind = CREW_KIND_SEAT_GIVEN, .least = sizeof(crew_seat_given), .entry = &crew_seat_given_entry,
     .fold = marks_book_thunk_seat_given},
    {.kind = CREW_KIND_SEAT_ENDED, .least = sizeof(crew_seat_ended), .entry = &crew_seat_ended_entry,
     .fold = marks_book_thunk_seat_ended},
    {.kind = CREW_KIND_SEAT_COST, .least = sizeof(crew_seat_cost), .entry = &crew_seat_cost_entry,
     .fold = marks_book_thunk_seat_cost},
    {.kind = CREW_KIND_WORK_JUDGED, .least = sizeof(crew_work_judged), .entry = &crew_work_judged_entry,
     .fold = marks_book_thunk_work_judged},
    {.kind = CREW_KIND_EXAM_DONE, .least = sizeof(crew_exam_done), .entry = &crew_exam_done_entry,
     .fold = marks_book_thunk_exam_done},
    {.kind = CREW_KIND_ROLE_SET, .least = sizeof(crew_role_set), .entry = &crew_role_set_entry,
     .fold = marks_book_thunk_role_set},
};

static const ev_selector marks_selectors[] = {
    {.name = "work.marks", .offset = offsetof(marks_state, book), .bytes = sizeof(marks_book),
     .folds = marks_book_folds, .fold_count = sizeof marks_book_folds / sizeof marks_book_folds[0]},
};

static const ev_read marks_reads[] = {
    {.selector = "work.marks", .bytes = sizeof(marks_book)},
};

const ev_module marks_module = {
    .name = "work.marks",
    .handlers = marks_handlers,
    .handler_count = sizeof marks_handlers / sizeof marks_handlers[0],
    .reads = marks_reads,
    .read_count = sizeof marks_reads / sizeof marks_reads[0],
    .selectors = marks_selectors,
    .selector_count = sizeof marks_selectors / sizeof marks_selectors[0],
    .state_bytes = sizeof(marks_state),
};

const marks_book *marks_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(marks_book));
}

unsigned char *marks_emit_exam_done(ev_out *out, const crew_exam_done *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_EXAM_DONE, MARKS_EXAM_DONE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *marks_emit_role_set(ev_out *out, const crew_role_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ROLE_SET, MARKS_ROLE_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool marks_emit_answered(ev_out *out, const crew_answered *event) {
    unsigned char *payload = ev_reserve(out, CREW_KIND_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
