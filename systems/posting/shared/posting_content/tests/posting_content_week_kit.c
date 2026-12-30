#include "systems/posting/shared/posting_content/tests/posting_content_week_kit.h"

#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"

static const char *const posting_content_week_names[POSTING_CONTENT_WEEK_KIT_NAME_COUNT] = {
    "Gala", "Jazz"};

static uint32_t posting_content_week_random_state;
static int64_t posting_content_week_start[POSTING_CONTENT_WEEK_KIT_MAX_EVENTS];
static int64_t posting_content_week_end[POSTING_CONTENT_WEEK_KIT_MAX_EVENTS];
static uint8_t posting_content_week_status[POSTING_CONTENT_WEEK_KIT_MAX_EVENTS];
static uint32_t posting_content_week_name[POSTING_CONTENT_WEEK_KIT_MAX_EVENTS];
static uint32_t posting_content_week_target[POSTING_CONTENT_WEEK_KIT_MAX_FACTS];
static uint32_t posting_content_week_count[POSTING_CONTENT_WEEK_KIT_MAX_FACTS + 1];

uint32_t posting_content_week_below(uint32_t *random_state, uint32_t bound) {
    uint32_t value;
    if (bound == 0) return 0;
    *random_state = *random_state * UINT32_C(1664525) + UINT32_C(1013904223);
    value = *random_state >> 16;
    return value % bound;
}

void posting_content_week_event_id(uint32_t number, uint8_t out[CALENDAR_ID_BYTES]) {
    uint32_t shifted = number >> 8;
    uint8_t low = 0;
    uint8_t high = 0;
    memset(out, 0, CALENDAR_ID_BYTES);
    out[0] = 0xE1u;
    memcpy(&low, &number, 1);
    memcpy(&high, &shifted, 1);
    out[14] = high;
    out[15] = low;
}

static void posting_content_week_append_core(posting_content_week_calendar *calendar, uint32_t event_number,
                                                 uint8_t action, uint8_t status) {
    const uint32_t place = calendar->fact_count;
    posting_content_week_fact fact = {0};
    fact.source_seq = (uint64_t)place + 1u;
    fact.time_utc = POSTING_CONTENT_WEEK_KIT_FIRST_UTC + (int64_t)place * POSTING_CONTENT_WEEK_KIT_STEP_SECONDS;
    fact.start_utc = posting_content_week_start[event_number];
    fact.end_utc = posting_content_week_end[event_number];
    fact.event_number = event_number;
    fact.action = action;
    fact.status = status;
    calendar->facts[place] = fact;
    calendar->fact_count = place + 1u;
}

static void posting_content_week_append_named(posting_content_week_calendar *calendar, uint32_t event_number) {
    const uint32_t place = calendar->fact_count;
    const char *name = posting_content_week_names[posting_content_week_name[event_number]];
    const size_t length = strlen(name);
    posting_content_week_fact fact = {0};
    fact.source_seq = (uint64_t)place + 1u;
    fact.time_utc = POSTING_CONTENT_WEEK_KIT_FIRST_UTC + (int64_t)place * POSTING_CONTENT_WEEK_KIT_STEP_SECONDS;
    fact.event_number = event_number;
    fact.action = POSTING_CONTENT_WEEK_KIT_RENAMED;
    if (length > POSTING_CONTENT_WEEK_KIT_NAME_BYTES) return;
    memcpy(&fact.name_len, &length, 1);
    memcpy(fact.name, name, length);
    calendar->facts[place] = fact;
    calendar->fact_count = place + 1u;
}

static void posting_content_week_append_removed(posting_content_week_calendar *calendar, uint32_t event_number) {
    const uint32_t place = calendar->fact_count;
    posting_content_week_fact fact = {0};
    fact.source_seq = (uint64_t)place + 1u;
    fact.time_utc = POSTING_CONTENT_WEEK_KIT_FIRST_UTC + (int64_t)place * POSTING_CONTENT_WEEK_KIT_STEP_SECONDS;
    fact.event_number = event_number;
    fact.action = POSTING_CONTENT_WEEK_KIT_REMOVED;
    calendar->facts[place] = fact;
    calendar->fact_count = place + 1u;
}

static void posting_content_week_initial(posting_content_week_calendar *calendar, uint32_t event_number) {
    const uint32_t day_choice = posting_content_week_below(&posting_content_week_random_state, 9);
    const uint32_t hour_choice = posting_content_week_below(&posting_content_week_random_state, 10);
    const uint32_t quarter = posting_content_week_below(&posting_content_week_random_state, 4);
    const uint32_t span = posting_content_week_below(&posting_content_week_random_state, 5);
    const int64_t start = POSTING_CONTENT_WEEK_KIT_START_UTC + (int64_t)day_choice * POSTING_CONTENT_WEEK_KIT_DAY_SECONDS +
                          (int64_t)(hour_choice + 8u) * POSTING_CONTENT_WEEK_KIT_HOUR_SECONDS + (int64_t)quarter * 900;
    posting_content_week_start[event_number] = start;
    posting_content_week_end[event_number] = start + 7200 + (int64_t)span * POSTING_CONTENT_WEEK_KIT_STEP_SECONDS;
    posting_content_week_status[event_number] = 1u;
    posting_content_week_name[event_number] = posting_content_week_below(&posting_content_week_random_state,
                                                                                 POSTING_CONTENT_WEEK_KIT_NAME_COUNT);
    posting_content_week_append_core(calendar, event_number, POSTING_CONTENT_WEEK_KIT_NEW_EVENT, 1u);
}

static void posting_content_week_moved(posting_content_week_calendar *calendar, uint32_t event_number) {
    const int64_t span = posting_content_week_end[event_number] - posting_content_week_start[event_number];
    const int64_t shift = ((int64_t)posting_content_week_below(&posting_content_week_random_state, 16) - 7) * 1800;
    posting_content_week_start[event_number] += shift;
    posting_content_week_end[event_number] = posting_content_week_start[event_number] + span;
    posting_content_week_append_core(calendar, event_number, POSTING_CONTENT_WEEK_KIT_MOVED,
                                         posting_content_week_status[event_number]);
}

static void posting_content_week_longer(posting_content_week_calendar *calendar, uint32_t event_number) {
    const uint32_t extra = posting_content_week_below(&posting_content_week_random_state, 6);
    posting_content_week_end[event_number] += (int64_t)(extra + 1u) * POSTING_CONTENT_WEEK_KIT_STEP_SECONDS;
    posting_content_week_append_core(calendar, event_number, POSTING_CONTENT_WEEK_KIT_LONGER,
                                         posting_content_week_status[event_number]);
}

static void posting_content_week_rename(posting_content_week_calendar *calendar, uint32_t event_number) {
    const uint32_t next = (posting_content_week_name[event_number] + 1u +
                           posting_content_week_below(&posting_content_week_random_state,
                                                          POSTING_CONTENT_WEEK_KIT_NAME_COUNT - 1u)) %
                          POSTING_CONTENT_WEEK_KIT_NAME_COUNT;
    posting_content_week_name[event_number] = next;
    posting_content_week_append_named(calendar, event_number);
}

static void posting_content_week_status_change(posting_content_week_calendar *calendar, uint32_t event_number,
                                                   uint8_t action, uint8_t status) {
    posting_content_week_status[event_number] = status;
    posting_content_week_append_core(calendar, event_number, action, status);
}

static void posting_content_week_perform_action(posting_content_week_calendar *calendar, uint32_t event_number) {
    const uint32_t choice = posting_content_week_below(&posting_content_week_random_state, 7);
    if (choice == 0u) posting_content_week_moved(calendar, event_number);
    else if (choice == 1u) posting_content_week_longer(calendar, event_number);
    else if (choice == 2u) posting_content_week_rename(calendar, event_number);
    else if (choice == 3u) posting_content_week_status_change(calendar, event_number, POSTING_CONTENT_WEEK_KIT_CANCELLED, 3u);
    else if (choice == 4u) posting_content_week_status_change(calendar, event_number, POSTING_CONTENT_WEEK_KIT_ON_AGAIN, 1u);
    else if (choice == 5u) posting_content_week_status_change(calendar, event_number, POSTING_CONTENT_WEEK_KIT_HIDDEN, 4u);
    else posting_content_week_append_removed(calendar, event_number);
}

static void posting_content_week_generate_initial(posting_content_week_calendar *calendar) {
    uint32_t event_number;
    for (event_number = 0; event_number < calendar->event_count; event_number++) {
        posting_content_week_initial(calendar, event_number);
    }
}

static void posting_content_week_generate_actions(posting_content_week_calendar *calendar) {
    uint32_t round;
    uint32_t event_number;
    for (round = 0; round < POSTING_CONTENT_WEEK_KIT_ACTIONS; round++) {
        for (event_number = 0; event_number < calendar->event_count; event_number++) {
            posting_content_week_perform_action(calendar, event_number);
        }
    }
}

static void posting_content_week_choose_targets(posting_content_week_calendar *calendar, bool late) {
    uint32_t source;
    for (source = 0; source < calendar->fact_count; source++) {
        uint32_t target = source;
        if (late && posting_content_week_below(&posting_content_week_random_state, 4) == 0) {
            const uint32_t delay = 1u + posting_content_week_below(&posting_content_week_random_state,
                                                                       POSTING_CONTENT_WEEK_KIT_LATE_PLACES);
            target = source + delay;
            if (target >= calendar->fact_count) target = calendar->fact_count - 1u;
        }
        posting_content_week_target[source] = target;
        posting_content_week_count[target] += 1u;
    }
}

static void posting_content_week_order_delivery(posting_content_week_calendar *calendar) {
    uint32_t source;
    uint32_t running = 0;
    for (source = 0; source < calendar->fact_count; source++) {
        const uint32_t count = posting_content_week_count[source];
        posting_content_week_count[source] = running;
        running += count;
    }
    for (source = 0; source < calendar->fact_count; source++) {
        const uint32_t target = posting_content_week_target[source];
        const uint32_t place = posting_content_week_count[target];
        calendar->delivery[place] = source;
        posting_content_week_count[target] = place + 1u;
    }
}

static void posting_content_week_schedule(posting_content_week_calendar *calendar, bool late) {
    memset(posting_content_week_count, 0, sizeof posting_content_week_count);
    posting_content_week_choose_targets(calendar, late);
    posting_content_week_order_delivery(calendar);
}

void posting_content_week_build(posting_content_week_calendar *calendar, uint32_t events, bool late,
                                    uint32_t seed) {
    memset(calendar, 0, sizeof *calendar);
    if (events == 0 || events > POSTING_CONTENT_WEEK_KIT_MAX_EVENTS) return;
    calendar->event_count = events;
    posting_content_week_random_state = seed * UINT32_C(2654435761) + UINT32_C(1013904223);
    posting_content_week_generate_initial(calendar);
    posting_content_week_generate_actions(calendar);
    posting_content_week_schedule(calendar, late);
}

static void posting_content_week_call_fold(posting_content_state *state, const ev_head *head, const void *payload) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    uint16_t index;
    for (index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != head->kind) continue;
        selector->folds[index].fold(state, head, payload);
        return;
    }
}

void posting_content_week_tick(posting_content_state *state, int64_t time_utc) {
    const clock_tick tick = {0};
    const ev_head head = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof tick, .seq = 1,
                          .time_us = time_utc * 1000000};
    posting_content_week_call_fold(state, &head, &tick);
}

static void posting_content_week_tell_core(posting_content_state *state, const posting_content_week_fact *fact) {
    calendar_event_set event = {.start_utc = fact->start_utc, .end_utc = fact->end_utc, .brand = 1u,
                                .status = fact->status};
    const ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .len = sizeof event, .seq = 1,
                          .cause = fact->source_seq, .time_us = fact->time_utc * 1000000};
    posting_content_week_event_id(fact->event_number, event.event_id);
    posting_content_week_call_fold(state, &head, &event);
}

static void posting_content_week_tell_named(posting_content_state *state, const posting_content_week_fact *fact) {
    unsigned char room[sizeof(calendar_put_name) + POSTING_CONTENT_WEEK_KIT_NAME_BYTES];
    calendar_put_name name = {.text_bytes = fact->name_len};
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED, .len = 0, .seq = 1,
                    .cause = fact->source_seq, .time_us = fact->time_utc * 1000000};
    if (fact->name_len > POSTING_CONTENT_WEEK_KIT_NAME_BYTES) return;
    posting_content_week_event_id(fact->event_number, name.event_id);
    memcpy(room, &name, sizeof name);
    memcpy(room + sizeof name, fact->name, fact->name_len);
    head.len = CALENDAR_TEXT_BYTES + (uint32_t)fact->name_len;
    posting_content_week_call_fold(state, &head, room);
}

static void posting_content_week_tell_removed(posting_content_state *state,
                                                  const posting_content_week_fact *fact) {
    calendar_drop_event event = {0};
    const ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, .len = sizeof event, .seq = 1,
                          .cause = fact->source_seq, .time_us = fact->time_utc * 1000000};
    posting_content_week_event_id(fact->event_number, event.event_id);
    posting_content_week_call_fold(state, &head, &event);
}

void posting_content_week_tell(posting_content_state *state, const posting_content_week_fact *fact) {
    if (fact->action == POSTING_CONTENT_WEEK_KIT_RENAMED) posting_content_week_tell_named(state, fact);
    else if (fact->action == POSTING_CONTENT_WEEK_KIT_REMOVED) posting_content_week_tell_removed(state, fact);
    else posting_content_week_tell_core(state, fact);
}

void posting_content_week_leave_seats(posting_content_state *state) {
    posting_book_post *holder = &state->posts[POSTING_BOOK_POSTS - 1];
    posting_content_week_fact fact = {.source_seq = 1u, .time_utc = POSTING_CONTENT_WEEK_KIT_INITIAL_UTC, .status = 1u,
                                      .action = POSTING_CONTENT_WEEK_KIT_NEW_EVENT};
    fact.start_utc = POSTING_CONTENT_WEEK_KIT_START_UTC +
                     (int64_t)POSTING_CONTENT_WEEK_KIT_FILLER_DAYS * POSTING_CONTENT_WEEK_KIT_DAY_SECONDS;
    fact.end_utc = fact.start_utc + POSTING_CONTENT_WEEK_KIT_HOUR_SECONDS;
    memset(holder, 0, sizeof *holder);
    memset(holder->post_id, UINT8_MAX, sizeof holder->post_id);
    posting_approval_mark_no_event(holder->event_id);
    holder->used = 1u;
    for (uint32_t seat = 0; seat + POSTING_CONTENT_WEEK_KIT_SEATS_LEFT < POSTING_EVENT_BOOK_ROWS; seat++) {
        fact.event_number = POSTING_CONTENT_WEEK_KIT_FILLER + seat;
        posting_content_week_tell(state, &fact);
        posting_book_seats_put(&holder->week_events, seat, true);
    }
}

void posting_content_week_night_tell_names(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                     const uint8_t event_ids[EDITORIAL_POST_NAMES_ID_BYTES], uint8_t count) {
    editorial_post_names_set names = {.count = count};
    const ev_head head = {.kind = EDITORIAL_POST_NAMES_SET, .len = sizeof names, .seq = 1,
                          .time_us = INT64_C(1000000) * POSTING_CONTENT_WEEK_KIT_FIRST_UTC};
    if (state == NULL || post_id == NULL || event_ids == NULL || count > EDITORIAL_POST_NAMES_MOST) return;
    memcpy(names.post_id, post_id, EDITORIAL_ID_BYTES);
    memcpy(names.event_ids, event_ids, EDITORIAL_POST_NAMES_ID_BYTES);
    posting_content_week_call_fold(state, &head, &names);
}

void posting_content_week_model_open(posting_content_week_model *model, uint32_t events, int64_t now_utc) {
    memset(model, 0, sizeof *model);
    if (events > POSTING_CONTENT_WEEK_KIT_MAX_EVENTS) events = POSTING_CONTENT_WEEK_KIT_MAX_EVENTS;
    model->event_count = events;
    model->now_utc = now_utc;
}

static void posting_content_week_model_core(posting_content_week_model_event *event,
                                                const posting_content_week_fact *fact) {
    if (fact->source_seq <= event->core_seq) return;
    event->core_seq = fact->source_seq;
    event->start_utc = fact->start_utc;
    event->end_utc = fact->end_utc;
    event->status = fact->status;
}

static void posting_content_week_model_named(posting_content_week_model_event *event,
                                                 const posting_content_week_fact *fact) {
    if (fact->source_seq <= event->name_seq || fact->name_len > POSTING_CONTENT_WEEK_KIT_NAME_BYTES) return;
    event->name_seq = fact->source_seq;
    event->name_len = fact->name_len;
    memset(event->name, 0, sizeof event->name);
    memcpy(event->name, fact->name, fact->name_len);
}

static void posting_content_week_model_removed(posting_content_week_model_event *event,
                                                   const posting_content_week_fact *fact) {
    if (fact->source_seq > event->removal_seq) event->removal_seq = fact->source_seq;
}

void posting_content_week_model_apply(posting_content_week_model *model,
                                          const posting_content_week_fact *fact) {
    posting_content_week_model_event *event;
    if (fact->event_number >= model->event_count) return;
    if (fact->time_utc > model->now_utc) model->now_utc = fact->time_utc;
    event = &model->events[fact->event_number];
    if (fact->action == POSTING_CONTENT_WEEK_KIT_REMOVED) posting_content_week_model_removed(event, fact);
    else if (fact->action == POSTING_CONTENT_WEEK_KIT_RENAMED) posting_content_week_model_named(event, fact);
    else posting_content_week_model_core(event, fact);
}

static void posting_content_week_view_of(const posting_content_week_model_event *event,
                                             posting_content_week_view *out) {
    memset(out, 0, sizeof *out);
    if (event->core_seq > event->removal_seq) {
        out->there = 1u;
        out->start_utc = event->start_utc;
        out->end_utc = event->end_utc;
        out->status = event->status;
    }
    if (event->name_seq > event->removal_seq) {
        out->name_len = event->name_len;
        memcpy(out->name, event->name, sizeof out->name);
    }
}

bool posting_content_week_views_same(const posting_content_week_view *left,
                                         const posting_content_week_view *right) {
    if (left->there != right->there || left->name_len != right->name_len) return false;
    if (memcmp(left->name, right->name, left->name_len) != 0) return false;
    if (left->there == 0) return true;
    return left->start_utc == right->start_utc && left->end_utc == right->end_utc && left->status == right->status;
}

void posting_content_week_model_view_at(const posting_content_week_model *model, uint32_t event_number,
                                            posting_content_week_view *out) {
    if (event_number >= model->event_count) {
        memset(out, 0, sizeof *out);
        return;
    }
    posting_content_week_view_of(&model->events[event_number], out);
}

static bool posting_content_week_view_public(const posting_content_week_view *view) {
    return view->there != 0 && view->status >= 1u && view->status <= 3u;
}

static int64_t posting_content_week_day(int64_t utc) {
    int64_t day = utc / POSTING_CONTENT_WEEK_KIT_DAY_SECONDS;
    if (utc < 0 && utc % POSTING_CONTENT_WEEK_KIT_DAY_SECONDS != 0) day -= 1;
    return day;
}

static bool posting_content_week_in_week(const posting_content_week_view *view, int64_t first_day, int64_t now_utc) {
    const int64_t day = posting_content_week_day(view->start_utc);
    return posting_content_week_view_public(view) && view->end_utc >= now_utc && day >= first_day && day < first_day + 7;
}

void posting_content_week_model_remember(posting_content_week_model *model, int64_t post_start_utc) {
    const int64_t first_day = posting_content_week_day(post_start_utc);
    uint32_t event_number;
    memset(model->remembered, 0, sizeof model->remembered);
    model->remembered_count = 0;
    for (event_number = 0; event_number < model->event_count; event_number++) {
        posting_content_week_view view;
        posting_content_week_view_of(&model->events[event_number], &view);
        if (!posting_content_week_in_week(&view, first_day, model->now_utc)) continue;
        model->remembered[event_number].used = 1u;
        model->remembered[event_number].seen = view;
        model->remembered_count += 1u;
    }
}

static bool posting_content_week_named_contains(const uint32_t *named, uint32_t named_count, uint32_t event_number) {
    for (uint32_t index = 0; index < named_count && index < EDITORIAL_POST_NAMES_MOST; index++) {
        if (named[index] == event_number) return true;
    }
    return false;
}

void posting_content_week_night_remember(posting_content_week_model *model, int64_t post_start_utc,
                                               const uint32_t *named, uint32_t named_count) {
    const int64_t first_day = posting_content_week_day(post_start_utc);
    memset(model->remembered, 0, sizeof model->remembered);
    model->remembered_count = 0;
    for (uint32_t event_number = 0; event_number < model->event_count; event_number++) {
        posting_content_week_view view;
        bool in_week;
        bool named_here;
        posting_content_week_view_of(&model->events[event_number], &view);
        in_week = posting_content_week_in_week(&view, first_day, model->now_utc);
        named_here = named != NULL && posting_content_week_named_contains(named, named_count, event_number) &&
                     posting_content_week_view_public(&view) && view.end_utc >= model->now_utc;
        if (!in_week && !named_here) continue;
        model->remembered[event_number].used = 1u;
        model->remembered[event_number].seen = view;
        model->remembered_count += 1u;
    }
}

bool posting_content_week_model_event_needs_hold(const posting_content_week_model *model, uint32_t event_number) {
    const posting_content_week_memory *memory;
    posting_content_week_view view;
    bool before_over;
    bool after_over;
    if (event_number >= model->event_count) return false;
    memory = &model->remembered[event_number];
    if (memory->used == 0) return false;
    posting_content_week_view_of(&model->events[event_number], &view);
    if (posting_content_week_views_same(&memory->seen, &view)) return false;
    before_over = memory->seen.end_utc < model->now_utc;
    after_over = view.there != 0 ? view.end_utc < model->now_utc : true;
    return !(before_over && after_over);
}

bool posting_content_week_model_accepts_a_late_removal_of_a_lost_name(const posting_content_week_model *model,
                                                                          const posting_content_week_fact *fact,
                                                                          uint32_t event_number, bool book_lost_name) {
    const posting_content_week_memory *memory;
    if (!book_lost_name || event_number >= model->event_count) return false;
    if (fact->event_number != event_number || fact->action != POSTING_CONTENT_WEEK_KIT_REMOVED) return false;
    if (fact->time_utc >= model->now_utc) return false;
    memory = &model->remembered[event_number];
    return memory->used != 0 && memory->seen.there != 0 && memory->seen.name_len > 0;
}

uint64_t posting_content_week_miss_code(uint32_t seed, uint32_t position, uint32_t event_number) {
    return (uint64_t)seed * 1000000u + (uint64_t)position * 1000u + (uint64_t)event_number;
}
