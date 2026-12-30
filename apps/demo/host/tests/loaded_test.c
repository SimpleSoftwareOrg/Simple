#include <stdio.h>
#include <string.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/file/demo_other_so_bytes.h"
#include "apps/demo/host/demo_rooms.h"
#include "apps/demo/host/tests/order_kit.h"
#include "apps/demo/host/tests/served_run.h"
#include "apps/demo/root/demo_root.h"
#include "ctest/ctest.h"
#include "lib/drv/rootload/rootload.h"

enum { SMALL_STATES = 4096 };

static served_run linked;
static served_run from_file;
static rootapp applications[DEMO_ROOMS];
static rootload loads[DEMO_ROOMS];

static order_kit_file file_a(void) {
    return (order_kit_file){.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
}

static order_kit_file file_b(void) {
    return (order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2};
}

static const char *load(uint16_t slot, order_kit_file wanted) {
    rootload_place place = {.folder = order_kit_folder, .own_allowed = true};
    if (!order_kit_give(wanted)) return "the order was not written";
    return rootload_ordered(&loads[slot], &place) ? "loaded" : loads[slot].sentence;
}

static const char *seat(uint16_t slot) {
    return served_run_seat(&applications[slot], loads[slot].exported, &demo_rooms[slot]);
}

static void t_the_file_does_what_the_linked_application_does(ctest_t *test) {
    CHECK_EQ_STR(test, served_run_take(&linked, &demo_root_config), "served");
    CHECK_EQ_STR(test, load(0, file_a()), "loaded");
    CHECK_EQ_STR(test, seat(0), "ready");
    CHECK(test, strncmp(loads[0].label, "app-", 4) == 0 && strncmp(loads[0].label + 4, order_kit_hex, 12) == 0);
    CHECK_EQ_STR(test, served_run_take(&from_file, &applications[0].config), "served");
    CHECK(test, from_file.counted);
    CHECK_EQ_STR(test, from_file.hello, linked.hello);
    CHECK_EQ_U64(test, from_file.event_bytes, linked.event_bytes);
    CHECK(test, memcmp(from_file.events, linked.events, linked.event_bytes) == 0);
    CHECK(test, rootload_close(&loads[0]));
}

static void t_two_files_are_loaded_beside_each_other_and_answer_differently(ctest_t *test) {
    CHECK_EQ_STR(test, load(0, file_a()), "loaded");
    CHECK_EQ_STR(test, load(1, file_b()), "loaded");
    CHECK_EQ_STR(test, seat(0), "ready");
    CHECK_EQ_STR(test, seat(1), "ready");
    CHECK(test, loads[0].exported != loads[1].exported && loads[1].order.number == 2);
    CHECK_EQ_STR(test, served_run_take(&from_file, &applications[0].config), "served");
    CHECK(test, strstr(from_file.hello, "\"0.1.0\"") != NULL);
    CHECK_EQ_STR(test, served_run_take(&from_file, &applications[1].config), "served");
    CHECK(test, from_file.counted && strstr(from_file.hello, "\"0.2.0\"") != NULL);
    CHECK(test, rootload_close(&loads[0]) && rootload_close(&loads[1]));
}

static void t_a_file_with_other_bytes_than_ordered_is_refused(ctest_t *test) {
    static char name[ROOTORDER_NAME_BYTES * 2];
    rootload_place place = {.folder = order_kit_folder, .own_allowed = true};
    CHECK(test, order_kit_give(file_a()));
    (void)snprintf(name, sizeof name, "%s.so", order_kit_hex);
    CHECK(test, order_kit_put(name, demo_b_so_bytes, demo_b_so_bytes_len));
    CHECK(test, !rootload_ordered(&loads[0], &place));
    CHECK_EQ_STR(test, loads[0].sentence, "the application is refused: it is not the file of this digest");
    CHECK(test, loads[0].exported == NULL);
}

static void t_a_file_of_another_boundary_is_refused(ctest_t *test) {
    order_kit_file other = {.bytes = demo_other_so_bytes, .size = demo_other_so_bytes_len, .number = 3};
    CHECK_EQ_STR(test, load(0, other), "the application is refused: it was built for the boundary 2, this program has 1");
    CHECK(test, loads[0].exported == NULL);
}

static void t_a_file_that_needs_more_room_is_refused_with_both_numbers(ctest_t *test) {
    evseat_room small = demo_rooms[0];
    const char *sentence;
    small.state_bytes = SMALL_STATES;
    CHECK_EQ_STR(test, load(0, file_a()), "loaded");
    sentence = served_run_seat(&applications[0], loads[0].exported, &small);
    CHECK(test, strstr(sentence, "the application needs ") == sentence);
    CHECK(test, strstr(sentence, " bytes of states, this program has 4096") != NULL);
    CHECK(test, rootload_close(&loads[0]));
}

static void t_a_turn_reads_only_a_part_of_the_file(ctest_t *test) {
    const rootload_place place = {.folder = order_kit_folder, .own_allowed = true};
    uint32_t turns = 1;
    CHECK(test, order_kit_give(file_a()) && rootload_begin(&loads[0], &place));
    while (rootload_turn(&loads[0]) == ROOTAPP_GOING) turns++;
    CHECK_EQ_U64(test, turns, (demo_a_so_bytes_len + PDL_TURN_BYTES - 1u) / PDL_TURN_BYTES + 1u);
    CHECK(test, loads[0].exported != NULL && rootload_close(&loads[0]));
}

CTEST_SUITE("loaded",
            {"a_turn_reads_only_a_part_of_the_file", t_a_turn_reads_only_a_part_of_the_file},
            {"the_file_does_what_the_linked_application_does", t_the_file_does_what_the_linked_application_does},
            {"two_files_are_loaded_beside_each_other_and_answer_differently",
             t_two_files_are_loaded_beside_each_other_and_answer_differently},
            {"a_file_with_other_bytes_than_ordered_is_refused", t_a_file_with_other_bytes_than_ordered_is_refused},
            {"a_file_of_another_boundary_is_refused", t_a_file_of_another_boundary_is_refused},
            {"a_file_that_needs_more_room_is_refused_with_both_numbers", t_a_file_that_needs_more_room_is_refused_with_both_numbers})
