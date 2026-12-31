#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/trade/mix/mix_free/mix_free.h"

enum {
    AREA_BYTES = 262144,
    TRADE_SYSTEM = 5,
    SAMPLE_NIGHT = 20462,
    SAMPLE_PEOPLE = 12,
    OTHER_PEOPLE = 5,
    TIED_PEOPLE = 7,
    ZERO_TIME_NEW = 50,
    ZERO_TIME_OLD = 20,
    FULL_CHECK_OFFSET = 1,
    LONG_TAIL = MIX_FREE_SET_BYTES + MIX_FREE_REASON_MAX + 1
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static mix_free_state free_state;
static mix_free_book saved_book;
static evtest bench;

static const ev_instance free_instances[] = {
    {.module = &mix_free_module, .state = &free_state, .state_bytes = sizeof free_state},
};

static const ev_subsystem free_subsystems[] = {
    {.name = "mix", .catalog = &mix_catalog, .instances = free_instances, .instance_count = 1},
};

static bool reset_bench(void) {
    evwire_report report;
    evtest_config config = {.system_name = "trade", .subsystem = &free_subsystems[0], .module = "mix.free",
                            .area = area, .area_bytes = sizeof area, .system_number = TRADE_SYSTEM};
    memset(&free_state, 0, sizeof free_state);
    memset(&bench, 0, sizeof bench);
    return evtest_open(&bench, &config, &report) == EVTEST_OK;
}

static bool fold_raw(const void *payload, uint32_t bytes, int64_t time_us) {
    evtest_event event = {.kind = MIX_FREE_SET, .len = bytes, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_fold(&bench, &event) == EVTEST_OK;
}

static bool fold_free(const mix_free_set *event, const char *reason, int64_t time_us) {
    unsigned char payload[LONG_TAIL] = {0};
    memcpy(payload, event, sizeof *event);
    if (reason != NULL && event->reason_bytes > 0u) memcpy(payload + sizeof *event, reason, event->reason_bytes);
    return fold_raw(payload, testfit_u32(sizeof *event + event->reason_bytes), time_us);
}

static bool tail_is_zero(const char *reason, size_t used) {
    for (size_t index = used; index < MIX_FREE_REASON_ROOM; index++) {
        if (reason[index] != '\0') return false;
    }
    return true;
}

static void t_the_book_layout_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mix_free_night), 224);
    CHECK_EQ_U64(test, sizeof(mix_free_book), 229392);
    CHECK_EQ_U64(test, offsetof(mix_free_night, set_us), 0);
    CHECK_EQ_U64(test, offsetof(mix_free_night, night), 8);
    CHECK_EQ_U64(test, offsetof(mix_free_night, people), 12);
    CHECK_EQ_U64(test, offsetof(mix_free_night, reason), 16);
}

static void t_a_night_is_set_and_replaced(ctest_t *test) {
    const char note[] = "band guests";
    const char short_note[] = "ok";
    mix_free_set first = {.night = SAMPLE_NIGHT, .people = SAMPLE_PEOPLE, .reason_bytes = testfit_u8(sizeof note - 1u)};
    mix_free_set shorter = {.night = SAMPLE_NIGHT, .people = OTHER_PEOPLE, .reason_bytes = testfit_u8(sizeof short_note - 1u)};
    const mix_free_night *found = NULL;
    CHECK(test, reset_bench() && fold_free(&first, note, 100));
    found = mix_free_night_of(&free_state.book, SAMPLE_NIGHT);
    CHECK(test, found != NULL && found->people == SAMPLE_PEOPLE && strcmp(found->reason, note) == 0);
    CHECK(test, fold_free(&shorter, short_note, 150));
    CHECK(test, found != NULL && strcmp(found->reason, short_note) == 0 && tail_is_zero(found->reason, sizeof short_note - 1u));
}

static void t_a_night_taken_back_stays_so_for_an_older_entry(ctest_t *test) {
    mix_free_set first = {.night = SAMPLE_NIGHT, .people = SAMPLE_PEOPLE};
    mix_free_set zero = {.night = SAMPLE_NIGHT, .people = 0};
    CHECK(test, reset_bench() && fold_free(&first, NULL, 100) && fold_free(&first, NULL, 150));
    CHECK(test, fold_free(&zero, NULL, 200) && fold_free(&first, NULL, 199));
    CHECK_EQ_U64(test, mix_free_people_on(&free_state.book, SAMPLE_NIGHT), 0);
    CHECK_EQ_U64(test, free_state.book.count, 1);
    CHECK_EQ_U64(test, free_state.book.sets, 3);
}

static void t_the_newest_origin_time_wins_and_ties_take_the_later(ctest_t *test) {
    mix_free_set older = {.night = SAMPLE_NIGHT, .people = OTHER_PEOPLE};
    mix_free_set newer = {.night = SAMPLE_NIGHT, .people = SAMPLE_PEOPLE};
    mix_free_set tied = {.night = SAMPLE_NIGHT, .people = TIED_PEOPLE};
    CHECK(test, reset_bench() && fold_free(&newer, NULL, 20));
    CHECK(test, fold_free(&older, NULL, 10));
    CHECK_EQ_U64(test, mix_free_people_on(&free_state.book, SAMPLE_NIGHT), SAMPLE_PEOPLE);
    CHECK(test, fold_free(&tied, NULL, 20));
    CHECK_EQ_U64(test, mix_free_people_on(&free_state.book, SAMPLE_NIGHT), TIED_PEOPLE);
    CHECK(test, fold_free(&older, NULL, INT64_MIN));
    CHECK_EQ_U64(test, mix_free_people_on(&free_state.book, SAMPLE_NIGHT), TIED_PEOPLE);
    CHECK_EQ_U64(test, free_state.book.sets, 2);
}

static void t_an_untimed_first_entry_is_kept_and_is_the_oldest(ctest_t *test) {
    mix_free_set first = {.night = SAMPLE_NIGHT, .people = OTHER_PEOPLE};
    mix_free_set second = {.night = SAMPLE_NIGHT, .people = SAMPLE_PEOPLE};
    CHECK(test, reset_bench() && fold_free(&first, NULL, INT64_MIN));
    CHECK_EQ_U64(test, mix_free_people_on(&free_state.book, SAMPLE_NIGHT), OTHER_PEOPLE);
    CHECK(test, fold_free(&second, NULL, 1));
    CHECK_EQ_U64(test, mix_free_people_on(&free_state.book, SAMPLE_NIGHT), SAMPLE_PEOPLE);
}

static void t_boundary_nights_and_people_are_kept(ctest_t *test) {
    mix_free_set low = {.night = MIX_NIGHT_MIN, .people = 0};
    mix_free_set high = {.night = MIX_NIGHT_MAX, .people = MIX_FREE_PEOPLE_MAX};
    CHECK(test, reset_bench() && fold_free(&low, NULL, 10) && fold_free(&high, NULL, 20));
    CHECK(test, mix_free_night_of(&free_state.book, MIX_NIGHT_MIN) != NULL);
    CHECK_EQ_U64(test, mix_free_people_on(&free_state.book, MIX_NIGHT_MAX), MIX_FREE_PEOPLE_MAX);
    CHECK_EQ_U64(test, free_state.book.count, 2);
    CHECK_EQ_U64(test, free_state.book.sets, 2);
}

static void t_malformed_events_are_left_out_of_the_fold(ctest_t *test) {
    static const mix_free_set bad_values[] = {
        {.night = MIX_NIGHT_MIN - 1, .people = 1}, {.night = MIX_NIGHT_MAX + 1, .people = 1},
        {.night = SAMPLE_NIGHT, .people = MIX_FREE_PEOPLE_MAX + 1},
    };
    static const mix_free_set bad_layout[] = {
        {.night = SAMPLE_NIGHT, .people = 1, .reason_bytes = MIX_FREE_REASON_MAX + 1},
        {.night = SAMPLE_NIGHT, .people = 1, .reserved = 1},
    };
    mix_free_set mismatch = {.night = SAMPLE_NIGHT, .people = 1, .reason_bytes = 2};
    static const char note[MIX_FREE_REASON_MAX + 1] = "x";
    unsigned char bytes[MIX_FREE_SET_BYTES + 1] = {0};
    CHECK(test, reset_bench());
    for (uint32_t index = 0; index < sizeof bad_values / sizeof bad_values[0]; index++) CHECK(test, fold_free(&bad_values[index], note, 50));
    for (uint32_t index = 0; index < sizeof bad_layout / sizeof bad_layout[0]; index++) CHECK(test, !fold_free(&bad_layout[index], note, 50));
    memcpy(bytes, &mismatch, sizeof mismatch);
    CHECK(test, !fold_raw(bytes, MIX_FREE_SET_BYTES + 1u, 50) && !fold_raw(bytes, MIX_FREE_SET_BYTES - 1u, 50));
    CHECK_EQ_U64(test, free_state.book.count, 0);
    CHECK_EQ_U64(test, free_state.book.sets, 0);
}

static void t_a_two_hundred_byte_reason_and_utf8_fit(ctest_t *test) {
    char long_note[MIX_FREE_REASON_MAX + 1];
    const char utf8_note[] = "guest \xc3\xa9";
    mix_free_set full = {.night = SAMPLE_NIGHT, .people = 3, .reason_bytes = MIX_FREE_REASON_MAX};
    mix_free_set utf8 = {.night = SAMPLE_NIGHT + FULL_CHECK_OFFSET, .people = 2, .reason_bytes = testfit_u8(sizeof utf8_note - 1u)};
    const mix_free_night *found = NULL;
    CHECK(test, reset_bench());
    memset(long_note, 'a', MIX_FREE_REASON_MAX);
    long_note[MIX_FREE_REASON_MAX] = '\0';
    CHECK(test, fold_free(&full, long_note, 10) && fold_free(&utf8, utf8_note, 10));
    found = mix_free_night_of(&free_state.book, SAMPLE_NIGHT);
    CHECK(test, found != NULL && strlen(found->reason) == MIX_FREE_REASON_MAX);
    found = mix_free_night_of(&free_state.book, SAMPLE_NIGHT + FULL_CHECK_OFFSET);
    CHECK_EQ_STR(test, found == NULL ? "" : found->reason, utf8_note);
}

static bool fill_table(void) {
    for (int32_t offset = 0; offset < MIX_FREE_NIGHTS; offset++) {
        mix_free_set entry = {.night = SAMPLE_NIGHT + offset, .people = 1};
        if (!fold_free(&entry, NULL, 10)) return false;
    }
    return true;
}

static void t_the_full_table_refuses_a_new_night_and_counts_it(ctest_t *test) {
    mix_free_set extra = {.night = SAMPLE_NIGHT - FULL_CHECK_OFFSET, .people = 4};
    mix_free_set existing = {.night = SAMPLE_NIGHT, .people = 9};
    uint32_t sets_before = 0;
    CHECK(test, reset_bench() && fill_table());
    sets_before = free_state.book.sets;
    CHECK(test, !mix_free_has_room(&free_state.book, SAMPLE_NIGHT - FULL_CHECK_OFFSET));
    CHECK(test, mix_free_has_room(&free_state.book, SAMPLE_NIGHT));
    CHECK(test, fold_free(&extra, NULL, 20));
    CHECK_EQ_U64(test, free_state.book.dropped, 1);
    CHECK_EQ_U64(test, free_state.book.sets, sets_before);
    CHECK_EQ_U64(test, free_state.book.count, MIX_FREE_NIGHTS);
    CHECK(test, fold_free(&existing, NULL, 20));
    CHECK_EQ_U64(test, mix_free_people_on(&free_state.book, SAMPLE_NIGHT), 9);
}

static bool run_eviction_sequence(void) {
    mix_free_set newer_zero = {.night = SAMPLE_NIGHT + FULL_CHECK_OFFSET, .people = 0};
    mix_free_set older_zero = {.night = SAMPLE_NIGHT + 2 * FULL_CHECK_OFFSET, .people = 0};
    mix_free_set newcomer = {.night = SAMPLE_NIGHT - FULL_CHECK_OFFSET, .people = SAMPLE_PEOPLE, .reason_bytes = 2};
    return reset_bench() && fill_table() && fold_free(&newer_zero, NULL, ZERO_TIME_NEW) &&
           fold_free(&older_zero, NULL, ZERO_TIME_OLD) && mix_free_has_room(&free_state.book, newcomer.night) &&
           fold_free(&newcomer, "hi", 100);
}

static void t_a_full_table_evicts_the_oldest_zero(ctest_t *test) {
    const mix_free_night *found = NULL;
    CHECK(test, run_eviction_sequence());
    CHECK_EQ_U64(test, free_state.book.count, MIX_FREE_NIGHTS);
    CHECK_EQ_U64(test, free_state.book.dropped, 0);
    CHECK(test, mix_free_night_of(&free_state.book, SAMPLE_NIGHT + 2 * FULL_CHECK_OFFSET) == NULL);
    CHECK(test, mix_free_night_of(&free_state.book, SAMPLE_NIGHT + FULL_CHECK_OFFSET) != NULL);
    found = mix_free_night_of(&free_state.book, SAMPLE_NIGHT - FULL_CHECK_OFFSET);
    CHECK(test, found != NULL && found->people == SAMPLE_PEOPLE && strcmp(found->reason, "hi") == 0);
    CHECK(test, found != NULL && tail_is_zero(found->reason, 2));
}

static void t_an_eviction_replays_identically(ctest_t *test) {
    CHECK(test, run_eviction_sequence());
    saved_book = free_state.book;
    CHECK(test, run_eviction_sequence());
    CHECK(test, memcmp(&saved_book, &free_state.book, sizeof saved_book) == 0);
}

CTEST_SUITE("mix_free_book",
            {"the_book_layout_is_pinned", t_the_book_layout_is_pinned},
            {"a_night_is_set_and_replaced", t_a_night_is_set_and_replaced},
            {"a_night_taken_back_stays_so_for_an_older_entry", t_a_night_taken_back_stays_so_for_an_older_entry},
            {"the_newest_origin_time_wins_and_ties_take_the_later", t_the_newest_origin_time_wins_and_ties_take_the_later},
            {"an_untimed_first_entry_is_kept_and_is_the_oldest", t_an_untimed_first_entry_is_kept_and_is_the_oldest},
            {"boundary_nights_and_people_are_kept", t_boundary_nights_and_people_are_kept},
            {"malformed_events_are_left_out_of_the_fold", t_malformed_events_are_left_out_of_the_fold},
            {"a_two_hundred_byte_reason_and_utf8_fit", t_a_two_hundred_byte_reason_and_utf8_fit},
            {"the_full_table_refuses_a_new_night_and_counts_it", t_the_full_table_refuses_a_new_night_and_counts_it},
            {"a_full_table_evicts_the_oldest_zero", t_a_full_table_evicts_the_oldest_zero},
            {"an_eviction_replays_identically", t_an_eviction_replays_identically})
