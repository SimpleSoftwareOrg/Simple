#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_week_kit.h"

typedef struct posting_content_names_case {
    uint32_t events;
    uint32_t seeds;
    uint32_t first_seed;
    uint8_t late;
    uint8_t reserved[3];
} posting_content_names_case;

typedef struct posting_content_names_counters {
    uint32_t calendars;
    uint32_t yeses;
    uint32_t hold_starts;
    uint32_t named_hold_starts;
    uint32_t outside_hold_starts;
    uint32_t refusals;
    uint32_t changed_misses;
    uint32_t accepted_misses;
    uint32_t held_without_change;
    uint32_t reserved;
} posting_content_names_counters;

typedef struct posting_content_names_book_view {
    int64_t start_utc;
    int64_t end_utc;
    uint8_t used;
    uint8_t has_core;
    uint8_t has_name;
    uint8_t name_len;
    uint8_t status;
    uint8_t reserved[3];
    char name[POSTING_EVENT_BOOK_NAME_MAX];
} posting_content_names_book_view;

static posting_content_state posting_content_names_state;
static posting_content_state posting_content_names_state_other;
static posting_content_week_calendar posting_content_names_calendar_data;
static posting_content_week_model posting_content_names_model_data;
static posting_content_approval posting_content_names_found;
static posting_content_names_book_view posting_content_names_book_before;
static posting_content_names_book_view posting_content_names_book_after;
static posting_content_week_view posting_content_names_model_after;
static uint32_t posting_content_names_random;
static uint32_t posting_content_names_named[EDITORIAL_POST_NAMES_MOST];
static uint32_t posting_content_names_named_count;
static uint8_t posting_content_names_named_ids[EDITORIAL_POST_NAMES_ID_BYTES];
static bool posting_content_names_was_held;

static const uint8_t POSTING_CONTENT_NAMES_POST_ID[EDITORIAL_ID_BYTES] = {0xA1u};

static bool posting_content_names_held(void) {
    return (posting_content_names_state.posts[0].setup.marks & POSTING_ROUTE_WEEK_CHANGED) != 0;
}

static bool posting_content_names_refused(void) {
    return posting_content_approval_of(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID,
                                       &posting_content_names_found) &&
           posting_content_names_found.event_why == POSTING_APPROVAL_EVENT_NO_ROOM;
}

static bool posting_content_names_open_post(void) {
    editorial_post_drafted draft = {.event_start_utc = POSTING_CONTENT_WEEK_KIT_POST_START, .revision = 1,
                                    .text_bytes = 4, .channel = 1, .brand = 1, .lang = {'e', 'n'}};
    memcpy(draft.post_id, POSTING_CONTENT_NAMES_POST_ID, sizeof draft.post_id);
    posting_approval_mark_no_event(draft.event_id);
    return posting_content_kit_post(&posting_content_names_state, &draft, "Text");
}

static int64_t posting_content_names_day(int64_t utc) {
    int64_t day = utc / POSTING_CONTENT_WEEK_KIT_DAY_SECONDS;
    if (utc < 0 && utc % POSTING_CONTENT_WEEK_KIT_DAY_SECONDS != 0) day -= 1;
    return day;
}

static bool posting_content_names_night_outside(const posting_content_week_calendar *calendar, uint32_t event_number) {
    const int64_t day = posting_content_names_day(calendar->facts[event_number].start_utc);
    const int64_t first_day = posting_content_names_day(POSTING_CONTENT_WEEK_KIT_POST_START);
    return day < first_day || day >= first_day + 7;
}

static bool posting_content_names_take_side(const posting_content_week_calendar *calendar, uint32_t *random_state,
                                            bool want_outside, uint8_t *selected) {
    const uint32_t events = calendar->event_count;
    const uint32_t start = posting_content_week_below(random_state, events);
    for (uint32_t step = 0; step < events; step++) {
        const uint32_t event_number = (start + step) % events;
        if (selected[event_number] != 0) continue;
        if (posting_content_names_night_outside(calendar, event_number) != want_outside) continue;
        selected[event_number] = 1u;
        posting_content_names_named[posting_content_names_named_count] = event_number;
        posting_content_names_named_count += 1u;
        return true;
    }
    return false;
}

static void posting_content_names_choose(const posting_content_week_calendar *calendar, uint32_t seed) {
    uint8_t selected[POSTING_CONTENT_WEEK_KIT_MAX_EVENTS] = {0};
    uint32_t random_state = seed * UINT32_C(2246822519) + UINT32_C(3266489917);
    const uint32_t wanted = 1u + posting_content_week_below(&random_state, 8u);
    posting_content_names_named_count = 0;
    for (uint32_t place = 0; place < wanted; place++) {
        const bool want_outside = (place & 1u) == 0u;
        if (posting_content_names_take_side(calendar, &random_state, want_outside, selected)) continue;
        if (!posting_content_names_take_side(calendar, &random_state, !want_outside, selected)) return;
    }
}

static bool posting_content_names_prepare(const posting_content_names_case *config, uint32_t seed) {
    memset(&posting_content_names_state, 0, sizeof posting_content_names_state);
    posting_content_week_build(&posting_content_names_calendar_data, config->events, config->late != 0, seed);
    posting_content_week_tick(&posting_content_names_state, POSTING_CONTENT_WEEK_KIT_INITIAL_UTC);
    posting_content_week_model_open(&posting_content_names_model_data, config->events,
                                    POSTING_CONTENT_WEEK_KIT_INITIAL_UTC);
    posting_content_names_random = seed * UINT32_C(2246822519) + UINT32_C(3266489917);
    if (config->events > POSTING_CONTENT_WEEK_KIT_SEATS_LEFT) posting_content_week_leave_seats(&posting_content_names_state);
    if (!posting_content_names_open_post()) return false;
    posting_content_names_choose(&posting_content_names_calendar_data, seed);
    if (posting_content_names_named_count == 0u || posting_content_names_named_count > POST_NIGHTS_MOST) return false;
    memset(posting_content_names_named_ids, 0, sizeof posting_content_names_named_ids);
    for (uint32_t index = 0; index < posting_content_names_named_count; index++) {
        posting_content_week_event_id(posting_content_names_named[index],
                                      posting_content_names_named_ids + index * CALENDAR_ID_BYTES);
    }
    posting_content_week_night_tell_names(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID,
                                    posting_content_names_named_ids, (uint8_t)posting_content_names_named_count);
    return true;
}

static void posting_content_names_approve(posting_content_names_counters *counts) {
    if (posting_content_names_refused()) return;
    if (!posting_content_kit_approve(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID)) return;
    posting_content_week_night_remember(&posting_content_names_model_data, POSTING_CONTENT_WEEK_KIT_POST_START,
                                              posting_content_names_named, posting_content_names_named_count);
    counts->yeses++;
}

static void posting_content_names_book_view_at(uint32_t event_number, posting_content_names_book_view *out) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint32_t slot;
    const posting_event_book_event *event;
    memset(out, 0, sizeof *out);
    posting_content_week_event_id(event_number, event_id);
    slot = posting_event_book_find(posting_content_names_state.events, event_id);
    if (slot >= POSTING_EVENT_BOOK_ROWS) return;
    event = &posting_content_names_state.events[slot];
    out->start_utc = event->start_utc;
    out->end_utc = event->end_utc;
    out->used = event->used;
    out->has_core = event->has_core;
    out->has_name = event->has_name;
    out->name_len = event->name_len;
    out->status = event->status;
    memcpy(out->name, event->name, sizeof out->name);
}

static bool posting_content_names_book_same(const posting_content_names_book_view *left,
                                            const posting_content_names_book_view *right) {
    if (left->start_utc != right->start_utc || left->end_utc != right->end_utc) return false;
    if (left->used != right->used || left->has_core != right->has_core || left->has_name != right->has_name) return false;
    if (left->name_len != right->name_len || left->status != right->status) return false;
    return memcmp(left->name, right->name, left->name_len) == 0;
}

static bool posting_content_names_book_lost_name(const posting_content_names_book_view *view) {
    return view->has_core == 0 && view->has_name == 0;
}

static void posting_content_names_note_reverse(const posting_content_week_fact *fact,
                                               posting_content_names_counters *counts) {
    const uint32_t event_number = fact->event_number;
    if (!posting_content_names_held()) return;
    posting_content_names_book_view_at(event_number, &posting_content_names_book_after);
    if (posting_content_names_book_same(&posting_content_names_book_before, &posting_content_names_book_after)) return;
    if (posting_content_names_model_data.remembered[event_number].used == 0) return;
    posting_content_week_model_view_at(&posting_content_names_model_data, event_number,
                                       &posting_content_names_model_after);
    if (!posting_content_week_views_same(&posting_content_names_model_data.remembered[event_number].seen,
                                         &posting_content_names_model_after)) return;
    counts->held_without_change++;
}

static void posting_content_names_check_misses(ctest_t *test, uint32_t seed, uint32_t position,
                                               posting_content_names_counters *counts) {
    const posting_content_week_fact *fact =
        &posting_content_names_calendar_data.facts[posting_content_names_calendar_data.delivery[position]];
    if (posting_content_names_held() || posting_content_names_refused()) return;
    if (!posting_content_week_model_event_needs_hold(&posting_content_names_model_data, fact->event_number)) return;
    if (posting_content_week_model_accepts_a_late_removal_of_a_lost_name(
            &posting_content_names_model_data, fact, fact->event_number,
            posting_content_names_book_lost_name(&posting_content_names_book_before))) {
        counts->accepted_misses++;
        return;
    }
    counts->changed_misses++;
    CHECK_EQ_U64(test, posting_content_week_miss_code(seed, position, fact->event_number), 0);
}

static bool posting_content_names_was_named(uint32_t event_number) {
    for (uint32_t index = 0; index < posting_content_names_named_count; index++) {
        if (posting_content_names_named[index] == event_number) return true;
    }
    return false;
}

static bool posting_content_names_outside_remembered(uint32_t event_number) {
    const posting_content_week_memory *memory;
    int64_t day;
    int64_t first_day;
    if (event_number >= posting_content_names_model_data.event_count) return false;
    memory = &posting_content_names_model_data.remembered[event_number];
    if (memory->used == 0) return false;
    day = posting_content_names_day(memory->seen.start_utc);
    first_day = posting_content_names_day(POSTING_CONTENT_WEEK_KIT_POST_START);
    return day < first_day || day >= first_day + 7;
}

static void posting_content_names_count_hold(const posting_content_week_fact *fact, bool was_held,
                                             posting_content_names_counters *counts) {
    if (was_held || !posting_content_names_held()) return;
    counts->hold_starts++;
    if (!posting_content_names_was_named(fact->event_number)) return;
    counts->named_hold_starts++;
    if (posting_content_names_outside_remembered(fact->event_number)) counts->outside_hold_starts++;
}

static void posting_content_names_inspect(ctest_t *test, uint32_t seed, uint32_t position,
                                          posting_content_names_counters *counts) {
    const uint32_t source = posting_content_names_calendar_data.delivery[position];
    const posting_content_week_fact *fact = &posting_content_names_calendar_data.facts[source];
    if (posting_content_names_refused()) counts->refusals++;
    posting_content_names_note_reverse(fact, counts);
    posting_content_names_check_misses(test, seed, position, counts);
    posting_content_names_count_hold(fact, posting_content_names_was_held, counts);
}

static void posting_content_names_run_calendar(ctest_t *test, const posting_content_names_case *config, uint32_t seed,
                                               posting_content_names_counters *counts) {
    uint32_t position;
    if (!posting_content_names_prepare(config, seed)) {
        CHECK(test, false);
        return;
    }
    counts->calendars++;
    for (position = 0; position < posting_content_names_calendar_data.fact_count; position++) {
        const uint32_t source = posting_content_names_calendar_data.delivery[position];
        const posting_content_week_fact *fact = &posting_content_names_calendar_data.facts[source];
        if (position == 1u || posting_content_week_below(&posting_content_names_random, 100u) < 5u) {
            posting_content_names_approve(counts);
        }
        posting_content_names_was_held = posting_content_names_held();
        posting_content_names_book_view_at(fact->event_number, &posting_content_names_book_before);
        posting_content_week_tell(&posting_content_names_state, fact);
        posting_content_week_model_apply(&posting_content_names_model_data, fact);
        posting_content_names_inspect(test, seed, position, counts);
    }
}

static void posting_content_names_run_case(ctest_t *test, const posting_content_names_case *config,
                                           posting_content_names_counters *counts) {
    memset(counts, 0, sizeof *counts);
    for (uint32_t index = 0; index < config->seeds; index++) {
        posting_content_names_run_calendar(test, config, config->first_seed + index, counts);
    }
    CHECK_EQ_U64(test, counts->calendars, config->seeds);
    CHECK_EQ_U64(test, counts->changed_misses, 0);
    CHECK(test, counts->hold_starts > 0u);
    CHECK(test, counts->outside_hold_starts > 0u);
    CHECK(test, counts->outside_hold_starts * 4u >= counts->named_hold_starts);
    if (config->events == 90u) CHECK(test, counts->refusals > 0u);
}

static void posting_content_names_start_state(posting_content_state *target) {
    editorial_post_drafted draft = {.event_start_utc = POSTING_CONTENT_WEEK_KIT_POST_START, .revision = 1,
                                    .text_bytes = 4, .channel = 1, .brand = 1, .lang = {'e', 'n'}};
    memset(target, 0, sizeof *target);
    posting_content_week_tick(target, POSTING_CONTENT_WEEK_KIT_INITIAL_UTC);
    memcpy(draft.post_id, POSTING_CONTENT_NAMES_POST_ID, sizeof draft.post_id);
    posting_approval_mark_no_event(draft.event_id);
    (void)posting_content_kit_post(target, &draft, "Text");
}

static posting_content_week_fact posting_content_names_core_fact(uint64_t source_seq, int64_t start_utc) {
    return (posting_content_week_fact){.source_seq = source_seq,
        .time_utc = POSTING_CONTENT_WEEK_KIT_FIRST_UTC + (int64_t)source_seq * POSTING_CONTENT_WEEK_KIT_STEP_SECONDS,
        .start_utc = start_utc, .end_utc = start_utc + 7200, .event_number = 0,
        .action = POSTING_CONTENT_WEEK_KIT_NEW_EVENT, .status = 1u};
}

static void posting_content_names_plain_state(posting_content_state *target) {
    const int64_t start_utc = POSTING_CONTENT_WEEK_KIT_START_UTC + POSTING_CONTENT_WEEK_KIT_DAY_SECONDS;
    const posting_content_week_fact fact = posting_content_names_core_fact(1, start_utc);
    posting_content_names_start_state(target);
    posting_content_week_tell(target, &fact);
}

static void posting_content_names_an_empty_list_is_as_no_list(ctest_t *test) {
    uint8_t event_ids[EDITORIAL_POST_NAMES_ID_BYTES] = {0};
    posting_content_names_plain_state(&posting_content_names_state);
    posting_content_names_plain_state(&posting_content_names_state_other);
    posting_content_week_event_id(0, event_ids);
    posting_content_week_night_tell_names(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID, event_ids, 1);
    CHECK(test, post_nights_find(&posting_content_names_state.names, POSTING_CONTENT_NAMES_POST_ID) != NULL);
    posting_content_week_night_tell_names(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID, event_ids, 0);
    CHECK(test, post_nights_find(&posting_content_names_state.names, POSTING_CONTENT_NAMES_POST_ID) == NULL);
    CHECK_EQ_I64(test, memcmp(&posting_content_names_state, &posting_content_names_state_other,
                              sizeof posting_content_names_state), 0);
    CHECK_EQ_U64(test, posting_content_names_state.unapplied, 0);
}

static bool posting_content_names_seats_are(const posting_book_seats *seats, uint64_t first, uint64_t last) {
    _Static_assert(POSTING_BOOK_SEAT_WORDS == 2, "every word of the seats is compared");
    return seats->words[0] == first && seats->words[1] == last;
}

static void posting_content_names_a_list_after_the_yes_is_not_agreed_and_still_holds(ctest_t *test) {
    const int64_t far_start = POSTING_CONTENT_WEEK_KIT_START_UTC + 14 * POSTING_CONTENT_WEEK_KIT_DAY_SECONDS;
    posting_content_week_fact fact = posting_content_names_core_fact(1, far_start);
    uint8_t event_ids[EDITORIAL_POST_NAMES_ID_BYTES] = {0};
    posting_content_names_start_state(&posting_content_names_state);
    posting_content_week_tell(&posting_content_names_state, &fact);
    CHECK(test, posting_content_kit_approve(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID));
    CHECK(test, posting_content_names_seats_are(&posting_content_names_state.posts[0].week_events, 0, 0));
    posting_content_week_event_id(0, event_ids);
    posting_content_week_night_tell_names(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID, event_ids, 1);
    CHECK(test, posting_content_names_seats_are(&posting_content_names_state.posts[0].week_events, 0, 0));
    fact.source_seq = 2u;
    fact.time_utc += POSTING_CONTENT_WEEK_KIT_STEP_SECONDS;
    fact.action = POSTING_CONTENT_WEEK_KIT_MOVED;
    fact.start_utc += 3600;
    fact.end_utc += 3600;
    posting_content_week_tell(&posting_content_names_state, &fact);
    CHECK(test, posting_content_names_seats_are(&posting_content_names_state.posts[0].week_events, 0, 0));
    CHECK_EQ_U64(test, posting_content_names_state.posts[0].setup.marks & POSTING_ROUTE_WEEK_CHANGED, POSTING_ROUTE_WEEK_CHANGED);
    CHECK(test, posting_content_kit_approve(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID));
    CHECK(test, posting_content_names_seats_are(&posting_content_names_state.posts[0].week_events, 1, 0));
    CHECK_EQ_U64(test, posting_content_names_state.posts[0].setup.marks, 0);
    fact.source_seq = 3u;
    fact.time_utc += POSTING_CONTENT_WEEK_KIT_STEP_SECONDS;
    fact.start_utc += 3600;
    fact.end_utc += 3600;
    posting_content_week_tell(&posting_content_names_state, &fact);
    CHECK_EQ_U64(test, posting_content_names_state.posts[0].setup.marks & POSTING_ROUTE_WEEK_CHANGED,
                 POSTING_ROUTE_WEEK_CHANGED);
}

static void posting_content_names_run_thirty(ctest_t *test, uint32_t seeds, uint32_t first_seed, bool late) {
    const posting_content_names_case config = {.events = 30, .seeds = seeds, .first_seed = first_seed, .late = late ? 1u : 0u};
    posting_content_names_counters counts;
    posting_content_names_run_case(test, &config, &counts);
}

static void posting_content_names_run_ninety(ctest_t *test, uint32_t seeds, uint32_t first_seed, bool late) {
    const posting_content_names_case config = {.events = 90, .seeds = seeds, .first_seed = first_seed, .late = late ? 1u : 0u};
    posting_content_names_counters counts;
    posting_content_names_run_case(test, &config, &counts);
}

static void posting_content_names_thirty_in_order_first(ctest_t *test) {
    posting_content_names_run_thirty(test, 25, 251, false);
}

static void posting_content_names_thirty_in_order_second(ctest_t *test) {
    posting_content_names_run_thirty(test, 25, 276, false);
}

static void posting_content_names_thirty_in_order_third(ctest_t *test) {
    posting_content_names_run_thirty(test, 25, 301, false);
}

static void posting_content_names_thirty_in_order_fourth(ctest_t *test) {
    posting_content_names_run_thirty(test, 25, 326, false);
}

static void posting_content_names_thirty_late_first(ctest_t *test) {
    posting_content_names_run_thirty(test, 25, 351, true);
}

static void posting_content_names_thirty_late_second(ctest_t *test) {
    posting_content_names_run_thirty(test, 25, 376, true);
}

static void posting_content_names_thirty_late_third(ctest_t *test) {
    posting_content_names_run_thirty(test, 25, 401, true);
}

static void posting_content_names_thirty_late_fourth(ctest_t *test) {
    posting_content_names_run_thirty(test, 25, 426, true);
}

static void posting_content_names_ninety_late_first(ctest_t *test) {
    posting_content_names_run_ninety(test, 10, 251, true);
}

static void posting_content_names_ninety_late_second(ctest_t *test) {
    posting_content_names_run_ninety(test, 10, 261, true);
}

static void posting_content_names_ninety_late_third(ctest_t *test) {
    posting_content_names_run_ninety(test, 10, 271, true);
}

static void posting_content_names_ninety_in_order_first(ctest_t *test) {
    posting_content_names_run_ninety(test, 10, 281, false);
}

static void posting_content_names_ninety_in_order_second(ctest_t *test) {
    posting_content_names_run_ninety(test, 10, 291, false);
}

static void posting_content_names_ninety_in_order_third(ctest_t *test) {
    posting_content_names_run_ninety(test, 10, 301, false);
}

static uint8_t posting_content_names_use(void) {
    const post_nights_row *row = post_nights_find(&posting_content_names_state.names, POSTING_CONTENT_NAMES_POST_ID);
    return row == NULL ? POST_NIGHTS_DRAFT : row->use;
}

__attribute__((noinline)) static void posting_content_names_open_named(ctest_t *test) {
    uint8_t event_ids[EDITORIAL_POST_NAMES_ID_BYTES] = {0};
    memset(&posting_content_names_state, 0, sizeof posting_content_names_state);
    posting_content_week_event_id(1u, event_ids);
    CHECK(test, posting_content_names_open_post());
    posting_content_week_night_tell_names(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID, event_ids, 1);
    CHECK_EQ_U64(test, posting_content_names_use(), POST_NIGHTS_DRAFT);
}

__attribute__((noinline)) static void posting_content_names_say_yes(void) {
    posting_content_approval found;
    editorial_post_approved approved = {.revision = 1u, .person = 1u};
    const ev_head head = {.len = sizeof approved};
    if (!posting_content_approval_of(&posting_content_names_state, POSTING_CONTENT_NAMES_POST_ID, &found)) return;
    memcpy(approved.post_id, POSTING_CONTENT_NAMES_POST_ID, sizeof approved.post_id);
    memcpy(approved.content_hash, found.hash, sizeof approved.content_hash);
    posting_content_book_on_appr(&posting_content_names_state, &head, &approved);
}

__attribute__((noinline)) static void posting_content_names_withdraw(void) {
    editorial_post_withdrawn withdrawn = {.revision = 1u, .reason = EDITORIAL_WITHDRAW_PERSON};
    const ev_head head = {.len = sizeof withdrawn};
    memcpy(withdrawn.post_id, POSTING_CONTENT_NAMES_POST_ID, sizeof withdrawn.post_id);
    posting_content_book_on_wdr(&posting_content_names_state, &head, &withdrawn, (ev_bytes){0});
}

__attribute__((noinline)) static void posting_content_names_reject(void) {
    editorial_post_rejected rejected = {.revision = 1u};
    const ev_head head = {.len = sizeof rejected};
    memcpy(rejected.post_id, POSTING_CONTENT_NAMES_POST_ID, sizeof rejected.post_id);
    posting_content_book_on_rej(&posting_content_names_state, &head, &rejected, (ev_bytes){0});
}

__attribute__((noinline)) static bool posting_content_names_is_written_again(void) {
    editorial_post_drafted draft = {.event_start_utc = POSTING_CONTENT_WEEK_KIT_POST_START, .revision = 1,
                                    .text_bytes = 4, .channel = 1, .brand = 1, .lang = {'e', 'n'}};
    const ev_head head = {.len = sizeof draft};
    memcpy(draft.post_id, POSTING_CONTENT_NAMES_POST_ID, sizeof draft.post_id);
    posting_approval_mark_no_event(draft.event_id);
    posting_content_book_on_draft(&posting_content_names_state, &head, &draft, (ev_bytes){.bytes = (const unsigned char *)"Text", .len = 4u});
    return posting_content_names_use() == POST_NIGHTS_DRAFT;
}

static void posting_content_names_the_row_follows_the_post(ctest_t *test) {
    posting_content_names_open_named(test);
    posting_content_names_say_yes();
    CHECK_EQ_U64(test, posting_content_names_use(), POST_NIGHTS_WAITS);
    CHECK(test, posting_content_names_is_written_again());
    posting_content_names_withdraw();
    CHECK_EQ_U64(test, posting_content_names_use(), POST_NIGHTS_STOPPED);
    CHECK(test, posting_content_names_is_written_again());
    posting_content_names_reject();
    CHECK_EQ_U64(test, posting_content_names_use(), POST_NIGHTS_STOPPED);
}

CTEST_SUITE("posting_content_names",
            {"thirty_in_order_first", posting_content_names_thirty_in_order_first},
            {"thirty_in_order_second", posting_content_names_thirty_in_order_second},
            {"thirty_in_order_third", posting_content_names_thirty_in_order_third},
            {"thirty_in_order_fourth", posting_content_names_thirty_in_order_fourth},
            {"thirty_late_first", posting_content_names_thirty_late_first},
            {"thirty_late_second", posting_content_names_thirty_late_second},
            {"thirty_late_third", posting_content_names_thirty_late_third},
            {"thirty_late_fourth", posting_content_names_thirty_late_fourth},
            {"ninety_late_first", posting_content_names_ninety_late_first},
            {"ninety_late_second", posting_content_names_ninety_late_second},
            {"ninety_late_third", posting_content_names_ninety_late_third},
            {"ninety_in_order_first", posting_content_names_ninety_in_order_first},
            {"ninety_in_order_second", posting_content_names_ninety_in_order_second},
            {"ninety_in_order_third", posting_content_names_ninety_in_order_third},
            {"an_empty_list_is_as_no_list", posting_content_names_an_empty_list_is_as_no_list},
            {"a_list_after_the_yes_is_not_agreed_and_still_holds",
             posting_content_names_a_list_after_the_yes_is_not_agreed_and_still_holds},
            {"the_row_follows_the_post", posting_content_names_the_row_follows_the_post})
