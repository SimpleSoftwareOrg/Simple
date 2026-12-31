#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_free/mix_free.h"

enum { SAMPLE_NIGHT = 20462, SAMPLE_PEOPLE = 12, OTHER_PEOPLE = 5, FULL_CHECK_OFFSET = 1 };

static mix_free_state state;

static void fold_free(mix_free_book *book, const mix_free_set *event, const char *reason, int64_t time_us) {
    unsigned char payload[MIX_FREE_SET_BYTES + MIX_FREE_REASON_MAX + 1] = {0};
    ev_head head = {.len = (uint32_t)(sizeof *event + event->reason_bytes), .kind = MIX_FREE_SET, .seq = 1, .time_us = time_us};
    memcpy(payload, event, sizeof *event);
    if (reason != NULL && event->reason_bytes > 0u) memcpy(payload + sizeof *event, reason, event->reason_bytes);
    mix_free_module.selectors[0].folds[0].fold(book, &head, payload);
}

static void t_the_book_layout_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mix_free_night), 224);
    CHECK_EQ_U64(test, sizeof(mix_free_book), 114704);
    CHECK_EQ_U64(test, offsetof(mix_free_night, set_us), 0);
    CHECK_EQ_U64(test, offsetof(mix_free_night, night), 8);
    CHECK_EQ_U64(test, offsetof(mix_free_night, people), 12);
    CHECK_EQ_U64(test, offsetof(mix_free_night, reason), 16);
}

static void t_a_night_is_set_replaced_and_taken_back(ctest_t *test) {
    const char note[] = "band guests";
    mix_free_set first = {.night = SAMPLE_NIGHT, .people = SAMPLE_PEOPLE, .reason_bytes = (uint8_t)(sizeof note - 1u)};
    mix_free_set zero = {.night = SAMPLE_NIGHT, .people = 0, .reason_bytes = 0};
    const mix_free_night *found = NULL;
    memset(&state, 0, sizeof state);
    fold_free(&state.book, &first, note, 100);
    CHECK_EQ_U64(test, mix_free_people_on(&state.book, SAMPLE_NIGHT), SAMPLE_PEOPLE);
    found = mix_free_night_of(&state.book, SAMPLE_NIGHT);
    CHECK(test, found != NULL);
    CHECK_EQ_STR(test, found == NULL ? "" : found->reason, note);
    fold_free(&state.book, &zero, NULL, 200);
    CHECK_EQ_U64(test, mix_free_people_on(&state.book, SAMPLE_NIGHT), 0);
    CHECK_EQ_U64(test, state.book.count, 1);
    CHECK_EQ_U64(test, state.book.sets, 2);
}

static void t_the_newest_origin_time_wins_and_ties_take_the_later(ctest_t *test) {
    mix_free_set older = {.night = SAMPLE_NIGHT, .people = OTHER_PEOPLE};
    mix_free_set newer = {.night = SAMPLE_NIGHT, .people = SAMPLE_PEOPLE};
    mix_free_set tied = {.night = SAMPLE_NIGHT, .people = 7};
    memset(&state, 0, sizeof state);
    fold_free(&state.book, &newer, NULL, 20);
    fold_free(&state.book, &older, NULL, 10);
    CHECK_EQ_U64(test, mix_free_people_on(&state.book, SAMPLE_NIGHT), SAMPLE_PEOPLE);
    fold_free(&state.book, &tied, NULL, 20);
    CHECK_EQ_U64(test, mix_free_people_on(&state.book, SAMPLE_NIGHT), 7);
    fold_free(&state.book, &older, NULL, INT64_MIN);
    CHECK_EQ_U64(test, mix_free_people_on(&state.book, SAMPLE_NIGHT), 7);
    fold_free(&state.book, &older, NULL, INT64_MIN);
    CHECK_EQ_U64(test, state.book.sets, 2);
}

static void t_an_untimed_first_entry_is_kept_and_is_the_oldest(ctest_t *test) {
    mix_free_set first = {.night = SAMPLE_NIGHT, .people = OTHER_PEOPLE};
    mix_free_set second = {.night = SAMPLE_NIGHT, .people = SAMPLE_PEOPLE};
    memset(&state, 0, sizeof state);
    fold_free(&state.book, &first, NULL, INT64_MIN);
    CHECK_EQ_U64(test, mix_free_people_on(&state.book, SAMPLE_NIGHT), OTHER_PEOPLE);
    fold_free(&state.book, &second, NULL, 1);
    CHECK_EQ_U64(test, mix_free_people_on(&state.book, SAMPLE_NIGHT), SAMPLE_PEOPLE);
}

static void t_malformed_events_are_left_out_of_the_fold(ctest_t *test) {
    mix_free_set bad[] = {
        {.night = MIX_NIGHT_MIN - 1, .people = 1},
        {.night = MIX_NIGHT_MAX + 1, .people = 1},
        {.night = SAMPLE_NIGHT, .people = MIX_FREE_PEOPLE_MAX + 1},
        {.night = SAMPLE_NIGHT, .people = 1, .reason_bytes = MIX_FREE_REASON_MAX + 1},
        {.night = SAMPLE_NIGHT, .people = 1, .reserved = 1},
    };
    ev_head short_head = {.len = MIX_FREE_SET_BYTES - 1u, .kind = MIX_FREE_SET, .seq = 1, .time_us = 1};
    unsigned char bytes[MIX_FREE_SET_BYTES] = {0};
    memset(&state, 0, sizeof state);
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) fold_free(&state.book, &bad[index], "x", 50);
    mix_free_module.selectors[0].folds[0].fold(&state.book, &short_head, bytes);
    CHECK_EQ_U64(test, state.book.count, 0);
    CHECK_EQ_U64(test, state.book.sets, 0);
}

static void t_a_two_hundred_byte_reason_and_utf8_fit(ctest_t *test) {
    char long_note[MIX_FREE_REASON_MAX + 1];
    const char utf8_note[] = "guest \xc3\xa9";
    mix_free_set full = {.night = SAMPLE_NIGHT, .people = 3, .reason_bytes = MIX_FREE_REASON_MAX};
    mix_free_set utf8 = {.night = SAMPLE_NIGHT + FULL_CHECK_OFFSET, .people = 2, .reason_bytes = (uint8_t)(sizeof utf8_note - 1u)};
    const mix_free_night *found = NULL;
    memset(&state, 0, sizeof state);
    memset(long_note, 'a', MIX_FREE_REASON_MAX);
    long_note[MIX_FREE_REASON_MAX] = '\0';
    fold_free(&state.book, &full, long_note, 10);
    found = mix_free_night_of(&state.book, SAMPLE_NIGHT);
    CHECK(test, found != NULL);
    CHECK_EQ_U64(test, found == NULL ? 0u : strlen(found->reason), MIX_FREE_REASON_MAX);
    fold_free(&state.book, &utf8, utf8_note, 10);
    found = mix_free_night_of(&state.book, SAMPLE_NIGHT + FULL_CHECK_OFFSET);
    CHECK_EQ_STR(test, found == NULL ? "" : found->reason, utf8_note);
}

static void t_the_full_table_refuses_a_new_night_and_counts_it(ctest_t *test) {
    mix_free_set extra = {.night = SAMPLE_NIGHT - FULL_CHECK_OFFSET, .people = 4};
    mix_free_set existing = {.night = SAMPLE_NIGHT, .people = 9};
    memset(&state, 0, sizeof state);
    for (int32_t offset = 0; offset < MIX_FREE_NIGHTS; offset++) {
        mix_free_set entry = {.night = SAMPLE_NIGHT + offset, .people = 1};
        fold_free(&state.book, &entry, NULL, 10);
    }
    CHECK(test, !mix_free_has_room(&state.book, SAMPLE_NIGHT - FULL_CHECK_OFFSET));
    CHECK(test, mix_free_has_room(&state.book, SAMPLE_NIGHT));
    fold_free(&state.book, &extra, NULL, 20);
    CHECK_EQ_U64(test, state.book.dropped, 1);
    CHECK_EQ_U64(test, state.book.count, MIX_FREE_NIGHTS);
    fold_free(&state.book, &existing, NULL, 20);
    CHECK_EQ_U64(test, mix_free_people_on(&state.book, SAMPLE_NIGHT), 9);
}

CTEST_SUITE("mix_free_book",
            {"the_book_layout_is_pinned", t_the_book_layout_is_pinned},
            {"a_night_is_set_replaced_and_taken_back", t_a_night_is_set_replaced_and_taken_back},
            {"the_newest_origin_time_wins_and_ties_take_the_later", t_the_newest_origin_time_wins_and_ties_take_the_later},
            {"an_untimed_first_entry_is_kept_and_is_the_oldest", t_an_untimed_first_entry_is_kept_and_is_the_oldest},
            {"malformed_events_are_left_out_of_the_fold", t_malformed_events_are_left_out_of_the_fold},
            {"a_two_hundred_byte_reason_and_utf8_fit", t_a_two_hundred_byte_reason_and_utf8_fit},
            {"the_full_table_refuses_a_new_night_and_counts_it", t_the_full_table_refuses_a_new_night_and_counts_it})
