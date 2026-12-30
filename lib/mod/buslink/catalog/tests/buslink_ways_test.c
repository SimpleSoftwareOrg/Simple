#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buslink/catalog/buslink_ways.h"

enum { THERE = 9, HERE = 4100, BYTES = 8 };

static buslink_ways state;

static void begin(uint32_t list, uint32_t ways) {
    memset(&state, 0, sizeof state);
    for (uint16_t row = 0; row < ways; row++) {
        state.rows[row] = (buslink_row){.list = list, .system = row, .kind = THERE, .fixed_bytes = BYTES, .into = HERE};
    }
}

static buslink_arrived sent(uint32_t list, uint16_t system, uint64_t seq, uint64_t before) {
    return (buslink_arrived){.list = list, .system = system, .kind = THERE, .seq = seq, .before = before, .bytes = BYTES};
}

static buslink_answer take(uint32_t list, uint16_t system, uint64_t seq, uint64_t before) {
    const ev_head head = {.len = BUSLINK_ARRIVED_BYTES + BYTES};
    const buslink_arrived event = sent(list, system, seq, before);
    const buslink_answer answer = buslink_judge(&state, &event);
    buslink_ways_on_arrived(&state, &head, &event);
    return answer;
}

static void t_all_32_ways_of_a_table_are_kept(ctest_t *test) {
    begin(1, BUSLINK_WAYS);
    for (uint16_t system = 0; system < BUSLINK_WAYS; system++) CHECK_EQ_I64(test, take(1, system, 10u + system, 0), BUSLINK_GIVEN_ON);
    for (uint16_t system = 0; system < BUSLINK_WAYS; system++) CHECK_EQ_U64(test, buslink_last(&state, 1, system), 10u + system);
    CHECK_EQ_I64(test, take(7, 0, 1, 0), BUSLINK_NO_PLACE);
    CHECK_EQ_I64(test, take(7, 0, 2, 1), BUSLINK_NO_PLACE);
    CHECK_EQ_U64(test, buslink_last(&state, 7, 0), 0);
}

static void t_a_way_of_the_table_takes_the_place_of_one_without_a_row(ctest_t *test) {
    begin(1, 2);
    CHECK_EQ_I64(test, take(1, 0, 5, 0), BUSLINK_GIVEN_ON);
    for (uint16_t system = 1; system < BUSLINK_WAYS; system++) CHECK_EQ_I64(test, take(7, system, 6, 0), BUSLINK_NO_ROW);
    CHECK_EQ_I64(test, take(8, 1, 6, 0), BUSLINK_NO_PLACE);
    CHECK_EQ_I64(test, take(1, 1, 9, 0), BUSLINK_GIVEN_ON);
    CHECK_EQ_U64(test, buslink_last(&state, 1, 0), 5);
    CHECK_EQ_U64(test, buslink_last(&state, 1, 1), 9);
    CHECK_EQ_U64(test, buslink_last(&state, 7, 1), 0);
    CHECK_EQ_U64(test, buslink_last(&state, 7, 2), 6);
}

static void t_a_way_whose_first_event_is_missing_waits_for_it(ctest_t *test) {
    begin(1, 1);
    CHECK_EQ_I64(test, take(1, 0, 6, 5), BUSLINK_HOLE);
    CHECK(test, buslink_way_of(&state, 1, 0) != NULL && buslink_way_of(&state, 1, 0)->hole_told == 1);
    CHECK_EQ_U64(test, buslink_last(&state, 1, 0), 0);
    CHECK_EQ_I64(test, take(1, 0, 5, 0), BUSLINK_GIVEN_ON);
    CHECK_EQ_U64(test, buslink_way_of(&state, 1, 0)->hole_told, 0);
    CHECK_EQ_I64(test, take(1, 0, 6, 5), BUSLINK_GIVEN_ON);
}

static void t_a_number_before_that_is_lower_than_the_last_is_a_hole(ctest_t *test) {
    begin(1, 1);
    CHECK_EQ_I64(test, take(1, 0, 5, 0), BUSLINK_GIVEN_ON);
    CHECK_EQ_I64(test, take(1, 0, 6, 4), BUSLINK_HOLE);
    CHECK_EQ_U64(test, buslink_last(&state, 1, 0), 5);
    CHECK_EQ_I64(test, take(1, 0, 6, 5), BUSLINK_GIVEN_ON);
}

static void t_the_writer_and_the_cluster_are_not_compared(ctest_t *test) {
    buslink_arrived event = sent(1, 0, 5, 4);
    begin(1, 1);
    CHECK_EQ_I64(test, take(1, 0, 5, 0), BUSLINK_GIVEN_ON);
    event.writer = 13;
    event.cluster = 2;
    CHECK_EQ_I64(test, buslink_judge(&state, &event), BUSLINK_OLD);
    event.seq = 6;
    event.before = 5;
    CHECK_EQ_I64(test, buslink_judge(&state, &event), BUSLINK_GIVEN_ON);
}

static void t_the_last_number_there_is_ends_the_way(ctest_t *test) {
    begin(1, 1);
    CHECK_EQ_I64(test, take(1, 0, 0, 0), BUSLINK_OLD);
    CHECK_EQ_I64(test, take(1, 0, UINT64_MAX, 0), BUSLINK_GIVEN_ON);
    CHECK_EQ_I64(test, take(1, 0, UINT64_MAX, UINT64_MAX), BUSLINK_OLD);
}

static void t_an_empty_row_fits_nothing(ctest_t *test) {
    const buslink_arrived nothing = {.seq = 1};
    begin(0, 0);
    CHECK(test, buslink_way_of(&state, 0, 0) == NULL);
    CHECK(test, buslink_row_of(&state, &nothing) == NULL);
    CHECK_EQ_I64(test, buslink_judge(&state, &nothing), BUSLINK_NO_ROW);
}

static bool has_a_row(uint32_t list, uint16_t system, uint16_t kind) {
    const buslink_arrived event = {.list = list, .system = system, .kind = kind, .seq = 1, .bytes = BYTES};
    return buslink_row_of(&state, &event) != NULL;
}

static void t_a_row_fits_its_list_its_system_and_its_kind(ctest_t *test) {
    begin(3, 1);
    CHECK(test, has_a_row(3, 0, THERE));
    CHECK(test, !has_a_row(2, 0, THERE) && !has_a_row(4, 0, THERE));
    CHECK(test, !has_a_row(3, 1, THERE));
    CHECK(test, !has_a_row(3, 0, THERE - 1) && !has_a_row(3, 0, THERE + 1));
}

static void t_an_event_shorter_than_the_fixed_part_never_fits(ctest_t *test) {
    buslink_arrived event = sent(1, 0, 1, 0);
    begin(1, 1);
    state.rows[0].tail_bytes = UINT32_MAX;
    CHECK_EQ_I64(test, buslink_judge(&state, &event), BUSLINK_GIVEN_ON);
    event.bytes = BYTES - 1;
    CHECK_EQ_I64(test, buslink_judge(&state, &event), BUSLINK_WRONG_LENGTH);
}

CTEST_SUITE("buslink_ways",
            {"all_32_ways_of_a_table_are_kept", t_all_32_ways_of_a_table_are_kept},
            {"a_way_of_the_table_takes_the_place_of_one_without_a_row", t_a_way_of_the_table_takes_the_place_of_one_without_a_row},
            {"a_way_whose_first_event_is_missing_waits_for_it", t_a_way_whose_first_event_is_missing_waits_for_it},
            {"a_number_before_that_is_lower_than_the_last_is_a_hole", t_a_number_before_that_is_lower_than_the_last_is_a_hole},
            {"a_row_fits_its_list_its_system_and_its_kind", t_a_row_fits_its_list_its_system_and_its_kind},
            {"an_event_shorter_than_the_fixed_part_never_fits", t_an_event_shorter_than_the_fixed_part_never_fits},
            {"the_writer_and_the_cluster_are_not_compared", t_the_writer_and_the_cluster_are_not_compared},
            {"the_last_number_there_is_ends_the_way", t_the_last_number_there_is_ends_the_way},
            {"an_empty_row_fits_nothing", t_an_empty_row_fits_nothing})
