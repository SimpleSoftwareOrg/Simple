#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/buslink/tests/buslinkbench.h"

static const buslinkbench_way way = {.list = 2, .system = 1};

static void t_a_kind_without_a_row_is_refused_and_the_next_one_arrives(ctest_t *test) {
    const buslinkbench_count count = {.number = 1};
    buslink_arrived event = buslinkbench_event(way, BUSLINKBENCH_THERE_NOTHING, 1, 0);
    event.bytes = sizeof count;
    CHECK(test, buslinkbench_open());
    CHECK(test, buslinkbench_send(&event, &count) && buslinkbench_refused_for(&event, BUSLINK_REFUSED_NO_ROW));
    CHECK(test, buslinkbench_send(&event, &count) && buslinkbench_gave_nothing());
    CHECK(test, buslinkbench_count_sent(way, 2, 1) && buslinkbench_gave(2));
    CHECK_EQ_U64(test, buslinkbench_seen.refused, 1);
}

static bool refused_with(uint16_t kind, uint32_t bytes) {
    static const unsigned char stored[sizeof(buslinkbench_list) + (BUSLINKBENCH_PARTS_MOST + 1) * sizeof(uint64_t)];
    buslink_arrived event = buslinkbench_event(way, kind, 1, 0);
    event.bytes = bytes;
    if (!buslinkbench_open() || !buslinkbench_send(&event, stored)) return false;
    if (!buslinkbench_refused_for(&event, BUSLINK_REFUSED_LENGTH)) return false;
    return buslinkbench_count_sent(way, 2, 1) && buslinkbench_gave(2);
}

static void t_a_wrong_length_is_refused_and_the_next_one_arrives(ctest_t *test) {
    const uint32_t list = sizeof(buslinkbench_list);
    CHECK(test, refused_with(BUSLINKBENCH_THERE_COUNT, 0));
    CHECK(test, refused_with(BUSLINKBENCH_THERE_COUNT, sizeof(buslinkbench_count) - 1));
    CHECK(test, refused_with(BUSLINKBENCH_THERE_COUNT, sizeof(buslinkbench_count) + 1));
    CHECK(test, refused_with(BUSLINKBENCH_THERE_NOTE, sizeof(buslinkbench_note) - 1));
    CHECK(test, refused_with(BUSLINKBENCH_THERE_LIST, list + sizeof(uint64_t) - 1));
    CHECK(test, refused_with(BUSLINKBENCH_THERE_LIST, list + (BUSLINKBENCH_PARTS_MOST + 1) * sizeof(uint64_t)));
}

static void t_a_list_with_all_its_records_is_given_on(ctest_t *test) {
    uint64_t stored[2 + BUSLINKBENCH_PARTS_MOST] = {1, BUSLINKBENCH_PARTS_MOST, 3, 4, 5, 6};
    const evtest_expect wanted = {.kind = BUSLINKBENCH_LIST, .len = sizeof stored, .payload = stored};
    buslink_arrived event = buslinkbench_event(way, BUSLINKBENCH_THERE_LIST, 1, 0);
    event.bytes = sizeof stored;
    CHECK(test, buslinkbench_open() && buslinkbench_send(&event, stored));
    CHECK(test, evtest_only_output(&buslinkbench_kit.bench, &wanted));
}

static void t_a_kind_that_no_slot_has_is_refused_and_the_next_one_arrives(ctest_t *test) {
    static buslink_state table;
    const buslinkbench_count count = {.number = 1};
    buslink_arrived event = buslinkbench_event(way, BUSLINKBENCH_THERE_NOTHING, 1, 0);
    table = buslinkbench_table;
    table.ways.rows[BUSLINK_ROWS - 1] = (buslink_row){.list = 2, .system = 1, .kind = BUSLINKBENCH_THERE_NOTHING,
                                                     .fixed_bytes = sizeof count, .into = BUSLINKBENCH_LOOSE};
    event.bytes = sizeof count;
    CHECK(test, buslinkbench_open_with(&table));
    CHECK(test, buslinkbench_send(&event, &count) && buslinkbench_refused_for(&event, BUSLINK_REFUSED_NO_SLOT));
    CHECK(test, buslinkbench_count_sent(way, 2, 1) && buslinkbench_gave(2));
}

static void t_a_way_without_a_place_is_refused_and_the_others_go_on(ctest_t *test) {
    const buslinkbench_way stranger = {.list = 99, .system = 1};
    const buslinkbench_count count = {.number = 1};
    buslink_arrived event = buslinkbench_event(stranger, BUSLINKBENCH_THERE_COUNT, 1, 0);
    event.bytes = sizeof count;
    CHECK(test, buslinkbench_open());
    for (uint16_t system = 1; system <= BUSLINK_WAYS; system++) {
        CHECK(test, buslinkbench_count_sent((buslinkbench_way){.list = 50, .system = system}, 1, 0));
    }
    CHECK(test, buslinkbench_send(&event, &count) && buslinkbench_refused_for(&event, BUSLINK_REFUSED_NO_PLACE));
    CHECK(test, buslinkbench_count_sent(way, 1, 0) && buslinkbench_gave(1));
    CHECK(test, buslinkbench_count_sent(way, 1, 0) && buslinkbench_gave_nothing());
}

static void t_a_peer_reaches_the_system_and_moves_no_way(ctest_t *test) {
    const buslink_peer peer = {.list = 2, .state = BUSLINK_PEER_LOST, .since_us = 1};
    const evtest_event input = {.kind = BUSLINKBENCH_PEER, .len = sizeof peer, .payload = &peer};
    CHECK(test, buslinkbench_open() && buslinkbench_count_sent(way, 1, 0));
    CHECK_EQ_I64(test, evtest_kit_step(&buslinkbench_kit, &input), EVTEST_OK);
    CHECK(test, buslinkbench_gave_nothing());
    CHECK_EQ_U64(test, buslinkbench_seen.peers, 1);
    CHECK(test, buslinkbench_count_sent(way, 2, 1) && buslinkbench_gave(2));
}

CTEST_SUITE("buslink_refused",
            {"a_kind_without_a_row_is_refused_and_the_next_one_arrives", t_a_kind_without_a_row_is_refused_and_the_next_one_arrives},
            {"a_wrong_length_is_refused_and_the_next_one_arrives", t_a_wrong_length_is_refused_and_the_next_one_arrives},
            {"a_list_with_all_its_records_is_given_on", t_a_list_with_all_its_records_is_given_on},
            {"a_kind_that_no_slot_has_is_refused_and_the_next_one_arrives", t_a_kind_that_no_slot_has_is_refused_and_the_next_one_arrives},
            {"a_way_without_a_place_is_refused_and_the_others_go_on", t_a_way_without_a_place_is_refused_and_the_others_go_on},
            {"a_peer_reaches_the_system_and_moves_no_way", t_a_peer_reaches_the_system_and_moves_no_way})
