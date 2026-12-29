#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_week_kit.h"

typedef struct posting_content_week_case {
    uint32_t events;
    uint32_t seeds;
    uint32_t first_seed;
    uint8_t late;
    uint8_t reserved[3];
} posting_content_week_case;

typedef struct posting_content_week_counters {
    uint32_t calendars;
    uint32_t yeses;
    uint32_t holds;
    uint32_t refusals;
    uint32_t changed_misses;
    uint32_t accepted_misses;
    uint32_t held_without_change;
    uint32_t reserved;
} posting_content_week_counters;

typedef struct posting_content_week_book_view {
    int64_t start_utc;
    int64_t end_utc;
    uint8_t used;
    uint8_t has_core;
    uint8_t has_name;
    uint8_t name_len;
    uint8_t status;
    uint8_t reserved[3];
    char name[POSTING_EVENT_BOOK_NAME_MAX];
} posting_content_week_book_view;

static posting_content_state posting_content_week_state;
static posting_content_week_calendar posting_content_week_calendar_data;
static posting_content_week_model posting_content_week_model_data;
static posting_content_approval posting_content_week_found;
static posting_content_week_book_view posting_content_week_book_before;
static posting_content_week_book_view posting_content_week_book_after;
static posting_content_week_view posting_content_week_model_after;
static uint32_t posting_content_week_random;

static const uint8_t POSTING_CONTENT_WEEK_POST_ID[EDITORIAL_ID_BYTES] = {0xA1u};

static bool posting_content_week_held(void) {
    return (posting_content_week_state.posts[0].setup.marks & POSTING_ROUTE_WEEK_CHANGED) != 0;
}

static bool posting_content_week_refused(void) {
    return posting_content_approval_of(&posting_content_week_state, POSTING_CONTENT_WEEK_POST_ID,
                                       &posting_content_week_found) &&
           posting_content_week_found.event_why == POSTING_APPROVAL_EVENT_NO_ROOM;
}

static bool posting_content_week_open_post(void) {
    editorial_post_drafted draft = {.event_start_utc = POSTING_CONTENT_WEEK_KIT_POST_START, .revision = 1,
                                    .text_bytes = 4, .channel = 1, .brand = 1, .lang = {'e', 'n'}};
    memcpy(draft.post_id, POSTING_CONTENT_WEEK_POST_ID, sizeof draft.post_id);
    posting_approval_mark_no_event(draft.event_id);
    return posting_content_kit_post(&posting_content_week_state, &draft, "Text");
}

static bool posting_content_week_prepare(const posting_content_week_case *config, uint32_t seed) {
    memset(&posting_content_week_state, 0, sizeof posting_content_week_state);
    posting_content_week_build(&posting_content_week_calendar_data, config->events, config->late != 0, seed);
    posting_content_week_tick(&posting_content_week_state, POSTING_CONTENT_WEEK_KIT_INITIAL_UTC);
    posting_content_week_model_open(&posting_content_week_model_data, config->events, POSTING_CONTENT_WEEK_KIT_INITIAL_UTC);
    posting_content_week_random = seed * UINT32_C(2246822519) + UINT32_C(3266489917);
    if (config->events > POSTING_CONTENT_WEEK_KIT_SEATS_LEFT) posting_content_week_leave_seats(&posting_content_week_state);
    return posting_content_week_open_post();
}

static void posting_content_week_approve(posting_content_week_counters *counts) {
    if (!posting_content_kit_approve(&posting_content_week_state, POSTING_CONTENT_WEEK_POST_ID)) return;
    posting_content_week_model_remember(&posting_content_week_model_data, POSTING_CONTENT_WEEK_KIT_POST_START);
    counts->yeses++;
}

static void posting_content_week_book_view_at(uint32_t event_number, posting_content_week_book_view *out) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint32_t slot;
    const posting_event_book_event *event;
    memset(out, 0, sizeof *out);
    posting_content_week_event_id(event_number, event_id);
    slot = posting_event_book_find(posting_content_week_state.events, event_id);
    if (slot >= POSTING_EVENT_BOOK_ROWS) return;
    event = &posting_content_week_state.events[slot];
    out->start_utc = event->start_utc;
    out->end_utc = event->end_utc;
    out->used = event->used;
    out->has_core = event->has_core;
    out->has_name = event->has_name;
    out->name_len = event->name_len;
    out->status = event->status;
    memcpy(out->name, event->name, sizeof out->name);
}

static bool posting_content_week_book_same(const posting_content_week_book_view *left,
                                           const posting_content_week_book_view *right) {
    if (left->start_utc != right->start_utc || left->end_utc != right->end_utc) return false;
    if (left->used != right->used || left->has_core != right->has_core || left->has_name != right->has_name) return false;
    if (left->name_len != right->name_len || left->status != right->status) return false;
    return memcmp(left->name, right->name, left->name_len) == 0;
}

static bool posting_content_week_book_lost_name(const posting_content_week_book_view *view) {
    return view->has_core == 0 && view->has_name == 0;
}

static void posting_content_week_note_reverse(const posting_content_week_fact *fact,
                                              posting_content_week_counters *counts) {
    const uint32_t event_number = fact->event_number;
    if (!posting_content_week_held()) return;
    posting_content_week_book_view_at(event_number, &posting_content_week_book_after);
    if (posting_content_week_book_same(&posting_content_week_book_before, &posting_content_week_book_after)) return;
    if (posting_content_week_model_data.remembered[event_number].used == 0) return;
    posting_content_week_model_view_at(&posting_content_week_model_data, event_number, &posting_content_week_model_after);
    if (!posting_content_week_views_same(&posting_content_week_model_data.remembered[event_number].seen,
                                             &posting_content_week_model_after)) return;
    counts->held_without_change++;
}

static void posting_content_week_check_misses(ctest_t *test, uint32_t seed, uint32_t position,
                                              posting_content_week_counters *counts) {
    const posting_content_week_fact *fact = &posting_content_week_calendar_data.facts[posting_content_week_calendar_data.delivery[position]];
    if (posting_content_week_held() || posting_content_week_refused()) return;
    if (!posting_content_week_model_event_needs_hold(&posting_content_week_model_data, fact->event_number)) return;
    if (posting_content_week_model_accepts_a_late_removal_of_a_lost_name(
            &posting_content_week_model_data, fact, fact->event_number,
            posting_content_week_book_lost_name(&posting_content_week_book_before))) {
        counts->accepted_misses++;
        return;
    }
    counts->changed_misses++;
    CHECK_EQ_U64(test, posting_content_week_miss_code(seed, position, fact->event_number), 0);
}

static void posting_content_week_inspect(ctest_t *test, uint32_t seed, uint32_t position,
                                         posting_content_week_counters *counts) {
    if (posting_content_week_held()) counts->holds++;
    if (posting_content_week_refused()) counts->refusals++;
    posting_content_week_note_reverse(&posting_content_week_calendar_data.facts[posting_content_week_calendar_data.delivery[position]],
                                      counts);
    posting_content_week_check_misses(test, seed, position, counts);
}

static void posting_content_week_run_calendar(ctest_t *test, const posting_content_week_case *config, uint32_t seed,
                                              posting_content_week_counters *counts) {
    uint32_t position;
    if (!posting_content_week_prepare(config, seed)) {
        CHECK(test, false);
        return;
    }
    counts->calendars++;
    for (position = 0; position < posting_content_week_calendar_data.fact_count; position++) {
        const uint32_t source = posting_content_week_calendar_data.delivery[position];
        const posting_content_week_fact *fact = &posting_content_week_calendar_data.facts[source];
        if (position == 1u || posting_content_week_below(&posting_content_week_random, 100u) < 5u) {
            posting_content_week_approve(counts);
        }
        posting_content_week_book_view_at(fact->event_number, &posting_content_week_book_before);
        posting_content_week_tell(&posting_content_week_state, fact);
        posting_content_week_model_apply(&posting_content_week_model_data, fact);
        posting_content_week_inspect(test, seed, position, counts);
    }
}

static void posting_content_week_run_case(ctest_t *test, const posting_content_week_case *config,
                                          posting_content_week_counters *counts) {
    uint32_t index;
    memset(counts, 0, sizeof *counts);
    for (index = 0; index < config->seeds; index++) {
        posting_content_week_run_calendar(test, config, config->first_seed + index, counts);
    }
}

static void posting_content_week_hand_core(uint32_t event_number, uint64_t source_seq, int64_t time_utc,
                                           int64_t start_utc) {
    const posting_content_week_fact fact = {.source_seq = source_seq, .time_utc = time_utc, .start_utc = start_utc,
                                                .end_utc = start_utc + 7200, .event_number = event_number,
                                                .action = POSTING_CONTENT_WEEK_KIT_NEW_EVENT, .status = 1u};
    posting_content_week_tell(&posting_content_week_state, &fact);
}

static void posting_content_week_hand_remove(uint32_t event_number, uint64_t source_seq, int64_t time_utc) {
    const posting_content_week_fact fact = {.source_seq = source_seq, .time_utc = time_utc, .event_number = event_number,
                                                .action = POSTING_CONTENT_WEEK_KIT_REMOVED};
    posting_content_week_tell(&posting_content_week_state, &fact);
}

static void posting_content_week_hand_rename(uint32_t event_number, uint64_t source_seq, int64_t time_utc) {
    posting_content_week_fact fact = {.source_seq = source_seq, .time_utc = time_utc, .event_number = event_number,
                                          .action = POSTING_CONTENT_WEEK_KIT_RENAMED, .name_len = 4u};
    memcpy(fact.name, "Gala", 4);
    posting_content_week_tell(&posting_content_week_state, &fact);
}

static void posting_content_week_seat_fill(void) {
    uint32_t number;
    for (number = 0; number < POSTING_EVENT_BOOK_ROWS; number++) {
        const int64_t start = POSTING_CONTENT_WEEK_KIT_START_UTC + 30 * POSTING_CONTENT_WEEK_KIT_DAY_SECONDS +
                              (int64_t)number * POSTING_CONTENT_WEEK_KIT_HOUR_SECONDS;
        posting_content_week_hand_core(number, (uint64_t)number + 1u, POSTING_CONTENT_WEEK_KIT_START_UTC, start);
    }
}

static bool posting_content_week_book_has_coreless(uint32_t number) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint32_t slot;
    posting_content_week_event_id(number, event_id);
    for (slot = 0; slot < POSTING_EVENT_BOOK_ROWS; slot++) {
        const posting_event_book_event *event = &posting_content_week_state.events[slot];
        if (event->used != 0 && memcmp(event->event_id, event_id, CALENDAR_ID_BYTES) == 0) return event->has_core == 0;
    }
    return false;
}

static void posting_content_week_twenty_in_order(ctest_t *test) {
    const posting_content_week_case config = {.events = 20, .seeds = 16, .first_seed = 251, .late = 0u};
    posting_content_week_counters counts;
    posting_content_week_run_case(test, &config, &counts);
    CHECK_EQ_U64(test, counts.calendars, 16);
    CHECK_EQ_U64(test, counts.yeses, 103);
    CHECK_EQ_U64(test, counts.holds, 1201);
    CHECK_EQ_U64(test, counts.refusals, 0);
    CHECK_EQ_U64(test, counts.changed_misses, 0);
    CHECK_EQ_U64(test, counts.accepted_misses, 0);
    CHECK_EQ_U64(test, counts.held_without_change, 6);
}

static void posting_content_week_twenty_late(ctest_t *test) {
    const posting_content_week_case config = {.events = 20, .seeds = 16, .first_seed = 251, .late = 1u};
    posting_content_week_counters counts;
    posting_content_week_run_case(test, &config, &counts);
    CHECK_EQ_U64(test, counts.calendars, 16);
    CHECK_EQ_U64(test, counts.yeses, 103);
    CHECK_EQ_U64(test, counts.holds, 1192);
    CHECK_EQ_U64(test, counts.refusals, 0);
    CHECK_EQ_U64(test, counts.changed_misses, 0);
    CHECK_EQ_U64(test, counts.accepted_misses, 0);
    CHECK_EQ_U64(test, counts.held_without_change, 6);
}

static void posting_content_week_sixty_in_order(ctest_t *test) {
    const posting_content_week_case config = {.events = 60, .seeds = 16, .first_seed = 251, .late = 0u};
    posting_content_week_counters counts;
    posting_content_week_run_case(test, &config, &counts);
    CHECK_EQ_U64(test, counts.calendars, 16);
    CHECK_EQ_U64(test, counts.yeses, 258);
    CHECK_EQ_U64(test, counts.holds, 3565);
    CHECK_EQ_U64(test, counts.refusals, 0);
    CHECK_EQ_U64(test, counts.changed_misses, 0);
    CHECK_EQ_U64(test, counts.accepted_misses, 0);
    CHECK_EQ_U64(test, counts.held_without_change, 9);
}

static void posting_content_week_sixty_late(ctest_t *test) {
    const posting_content_week_case config = {.events = 60, .seeds = 16, .first_seed = 251, .late = 1u};
    posting_content_week_counters counts;
    posting_content_week_run_case(test, &config, &counts);
    CHECK_EQ_U64(test, counts.calendars, 16);
    CHECK_EQ_U64(test, counts.yeses, 258);
    CHECK_EQ_U64(test, counts.holds, 3544);
    CHECK_EQ_U64(test, counts.refusals, 0);
    CHECK_EQ_U64(test, counts.changed_misses, 0);
    CHECK_EQ_U64(test, counts.accepted_misses, 0);
    CHECK_EQ_U64(test, counts.held_without_change, 9);
}

static void posting_content_week_sixty_eight_in_order(ctest_t *test) {
    const posting_content_week_case config = {.events = 68, .seeds = 16, .first_seed = 251, .late = 0u};
    posting_content_week_counters counts;
    posting_content_week_run_case(test, &config, &counts);
    CHECK_EQ_U64(test, counts.calendars, 16);
    CHECK_EQ_U64(test, counts.yeses, 284);
    CHECK_EQ_U64(test, counts.holds, 3976);
    CHECK_EQ_U64(test, counts.refusals, 1495);
    CHECK_EQ_U64(test, counts.changed_misses, 0);
    CHECK_EQ_U64(test, counts.accepted_misses, 0);
    CHECK_EQ_U64(test, counts.held_without_change, 12);
}

static void posting_content_week_sixty_eight_late(ctest_t *test) {
    const posting_content_week_case config = {.events = 68, .seeds = 16, .first_seed = 251, .late = 1u};
    posting_content_week_counters counts;
    posting_content_week_run_case(test, &config, &counts);
    CHECK_EQ_U64(test, counts.calendars, 16);
    CHECK_EQ_U64(test, counts.yeses, 284);
    CHECK_EQ_U64(test, counts.holds, 4006);
    CHECK_EQ_U64(test, counts.refusals, 1458);
    CHECK_EQ_U64(test, counts.changed_misses, 0);
    CHECK_EQ_U64(test, counts.accepted_misses, 0);
    CHECK_EQ_U64(test, counts.held_without_change, 12);
}

static void posting_content_week_ninety_in_order(ctest_t *test) {
    const posting_content_week_case config = {.events = 90, .seeds = 16, .first_seed = 251, .late = 0u};
    posting_content_week_counters counts;
    posting_content_week_run_case(test, &config, &counts);
    CHECK_EQ_U64(test, counts.calendars, 16);
    CHECK_EQ_U64(test, counts.yeses, 376);
    CHECK_EQ_U64(test, counts.holds, 5117);
    CHECK_EQ_U64(test, counts.refusals, 4066);
    CHECK_EQ_U64(test, counts.changed_misses, 0);
    CHECK_EQ_U64(test, counts.accepted_misses, 0);
    CHECK_EQ_U64(test, counts.held_without_change, 16);
}

static void posting_content_week_ninety_late(ctest_t *test) {
    const posting_content_week_case config = {.events = 90, .seeds = 16, .first_seed = 251, .late = 1u};
    posting_content_week_counters counts;
    posting_content_week_run_case(test, &config, &counts);
    CHECK_EQ_U64(test, counts.calendars, 16);
    CHECK_EQ_U64(test, counts.yeses, 376);
    CHECK_EQ_U64(test, counts.holds, 5151);
    CHECK_EQ_U64(test, counts.refusals, 4130);
    CHECK_EQ_U64(test, counts.changed_misses, 0);
    CHECK_EQ_U64(test, counts.accepted_misses, 1);
    CHECK_EQ_U64(test, counts.held_without_change, 24);
}

static void posting_content_week_a_seat_without_a_start_is_not_followed(ctest_t *test) {
    memset(&posting_content_week_state, 0, sizeof posting_content_week_state);
    posting_content_week_tick(&posting_content_week_state, POSTING_CONTENT_WEEK_KIT_INITIAL_UTC);
    posting_content_week_seat_fill();
    CHECK(test, posting_content_week_open_post());
    CHECK(test, posting_content_kit_approve(&posting_content_week_state, POSTING_CONTENT_WEEK_POST_ID));
    posting_content_week_hand_core(POSTING_EVENT_BOOK_ROWS, POSTING_EVENT_BOOK_ROWS + 1, POSTING_CONTENT_WEEK_KIT_START_UTC - 3600,
                                  POSTING_CONTENT_WEEK_KIT_START_UTC + 2 * POSTING_CONTENT_WEEK_KIT_DAY_SECONDS + 36000);
    CHECK(test, posting_content_week_refused());
    posting_content_week_hand_remove(0, POSTING_EVENT_BOOK_ROWS + 2, POSTING_CONTENT_WEEK_KIT_START_UTC + 3600);
    CHECK(test, posting_content_week_refused());
    posting_content_week_hand_rename(POSTING_EVENT_BOOK_ROWS, POSTING_EVENT_BOOK_ROWS + 3, POSTING_CONTENT_WEEK_KIT_START_UTC + 7200);
    CHECK(test, posting_content_week_book_has_coreless(POSTING_EVENT_BOOK_ROWS));
    CHECK(test, posting_content_week_refused());
}

static void posting_content_week_a_moved_event_holds(ctest_t *test) {
    posting_content_week_fact moved;
    memset(&posting_content_week_state, 0, sizeof posting_content_week_state);
    posting_content_week_tick(&posting_content_week_state, POSTING_CONTENT_WEEK_KIT_INITIAL_UTC);
    posting_content_week_hand_core(0, 1, POSTING_CONTENT_WEEK_KIT_FIRST_UTC,
                                  POSTING_CONTENT_WEEK_KIT_START_UTC + POSTING_CONTENT_WEEK_KIT_DAY_SECONDS + 43200);
    CHECK(test, posting_content_week_open_post());
    CHECK(test, posting_content_kit_approve(&posting_content_week_state, POSTING_CONTENT_WEEK_POST_ID));
    CHECK_EQ_U64(test, posting_content_week_state.posts[0].setup.marks, 0);
    moved = (posting_content_week_fact){.source_seq = 2, .time_utc = POSTING_CONTENT_WEEK_KIT_FIRST_UTC + 900,
        .start_utc = POSTING_CONTENT_WEEK_KIT_START_UTC + POSTING_CONTENT_WEEK_KIT_DAY_SECONDS + 46800,
        .end_utc = POSTING_CONTENT_WEEK_KIT_START_UTC + POSTING_CONTENT_WEEK_KIT_DAY_SECONDS + 54000,
        .event_number = 0, .action = POSTING_CONTENT_WEEK_KIT_MOVED, .status = 1u};
    posting_content_week_tell(&posting_content_week_state, &moved);
    CHECK_EQ_U64(test, posting_content_week_state.posts[0].setup.marks, POSTING_ROUTE_WEEK_CHANGED);
}

CTEST_SUITE("posting_content_week",
            {"twenty_in_order", posting_content_week_twenty_in_order},
            {"twenty_late", posting_content_week_twenty_late},
            {"sixty_in_order", posting_content_week_sixty_in_order},
            {"sixty_late", posting_content_week_sixty_late},
            {"sixty_eight_in_order", posting_content_week_sixty_eight_in_order},
            {"sixty_eight_late", posting_content_week_sixty_eight_late},
            {"ninety_in_order", posting_content_week_ninety_in_order},
            {"ninety_late", posting_content_week_ninety_late},
            {"a_seat_without_a_start_is_not_followed", posting_content_week_a_seat_without_a_start_is_not_followed},
            {"a_moved_event_holds", posting_content_week_a_moved_event_holds})
