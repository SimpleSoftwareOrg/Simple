#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/wide.h"

enum { FILE_MOST = 65536, TICKS = 3 };

static evhost_config config;
static const evhost_wait_kind bulk_waits[] = {{.system = VENUE, .kind = HALL_BULK}};
static unsigned char closed_file[FILE_MOST];
static unsigned char stopped_file[FILE_MOST];

static evhost_rc push_bulk(uint64_t value) {
    wide_bulk bulk = {.value = value, .act = 0, .tail_bytes = 0, .reserved = 0};
    evhost_input input = kit_input(VENUE, HALL_BULK, &bulk, sizeof bulk);
    return evhost_push(&kit_host, &input);
}

static evhost_rc push_tick(uint64_t value) {
    wide_note note = {.value = value};
    evhost_input input = kit_input(LOBBY, DOOR_TICK, &note, sizeof note);
    return evhost_push(&kit_host, &input);
}

static void open_with_queue(ctest_t *test) {
    evhost_kit_reset();
    wide_reset();
    config = evhost_kit_config(&wide_application);
    config.wait_kinds = bulk_waits;
    config.wait_kind_count = 1;
    config.reserve_bytes = evhost_drain_bytes(&config);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    for (uint64_t value = 1; value <= TICKS; value++) CHECK_EQ_I64(test, push_tick(value), EVHOST_OK);
}

static void expect_reopened(ctest_t *test) {
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
    CHECK_EQ_U64(test, wide_door_state()->ticks, TICKS);
}

static void t_a_stopped_host_takes_and_runs_nothing_more(ctest_t *test) {
    uint64_t size;
    open_with_queue(test);
    size = kit_file_size();
    evhost_stop(&kit_host);
    evhost_stop(&kit_host);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !evhost_has_input(&kit_host));
    CHECK_EQ_I64(test, push_tick(9), EVHOST_NOT_OPEN);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_NOT_OPEN);
    CHECK_EQ_U64(test, kit_file_size(), size);
    CHECK(test, kit_lock_held());
}

static void t_a_stop_and_a_close_write_the_same_file_as_a_close(ctest_t *test) {
    uint64_t closed = 0;
    uint64_t stopped = 0;
    open_with_queue(test);
    evhost_close(&kit_host);
    CHECK(test, kit_read_file(closed_file, sizeof closed_file, &closed));
    open_with_queue(test);
    evhost_stop(&kit_host);
    CHECK_EQ_I64(test, push_tick(9), EVHOST_NOT_OPEN);
    evhost_close(&kit_host);
    CHECK(test, !kit_lock_held());
    CHECK(test, kit_read_file(stopped_file, sizeof stopped_file, &stopped));
    CHECK_EQ_MEM(test, closed_file, closed, stopped_file, stopped);
    wide_reset();
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    expect_reopened(test);
}

static void t_an_open_ends_a_stop_first(ctest_t *test) {
    open_with_queue(test);
    evhost_stop(&kit_host);
    wide_reset();
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    expect_reopened(test);
}

static void t_a_stop_of_a_closed_host_does_nothing(ctest_t *test) {
    open_with_queue(test);
    evhost_close(&kit_host);
    evhost_stop(&kit_host);
    evhost_stop(NULL);
    evhost_close(&kit_host);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
}

static void t_a_second_close_after_a_stop_does_nothing(ctest_t *test) {
    uint64_t size;
    open_with_queue(test);
    evhost_stop(&kit_host);
    evhost_close(&kit_host);
    CHECK_EQ_U64(test, kit_lock_releases, 1);
    size = kit_file_size();
    evhost_close(&kit_host);
    CHECK_EQ_U64(test, kit_lock_releases, 1);
    CHECK_EQ_U64(test, kit_file_size(), size);
    CHECK(test, !evhost_is_open(&kit_host));
}

CTEST_SUITE("evhost_stop", {"a_stopped_host_takes_and_runs_nothing_more", t_a_stopped_host_takes_and_runs_nothing_more},
            {"a_stop_and_a_close_write_the_same_file_as_a_close", t_a_stop_and_a_close_write_the_same_file_as_a_close},
            {"an_open_ends_a_stop_first", t_an_open_ends_a_stop_first},
            {"a_stop_of_a_closed_host_does_nothing", t_a_stop_of_a_closed_host_does_nothing},
            {"a_second_close_after_a_stop_does_nothing", t_a_second_close_after_a_stop_does_nothing})
