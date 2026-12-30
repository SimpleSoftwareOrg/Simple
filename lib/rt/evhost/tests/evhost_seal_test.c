#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/wide.h"

static evhost_config config;
static const evhost_wait_kind waits[] = {{.system = VENUE, .kind = HALL_BULK}};

static evhost_rc push_bulk(void) {
    const wide_bulk bulk = {.value = 1};
    const evhost_input input = kit_input(VENUE, HALL_BULK, &bulk, sizeof bulk);
    return evhost_push(&kit_host, &input);
}

static evhost_rc push_tick(void) {
    const wide_note note = {.value = 1};
    const evhost_input input = kit_input(LOBBY, DOOR_TICK, &note, sizeof note);
    return evhost_push(&kit_host, &input);
}

static evhost_rc settle(void) {
    evhost_rc result = evhost_run(&kit_host, NULL);
    while (result == EVHOST_OK) result = evhost_run(&kit_host, NULL);
    return result;
}

static void open_waiting(ctest_t *test) {
    kit_reset();
    wide_reset();
    config = kit_config(&wide_application);
    config.wait_kinds = waits;
    config.wait_kind_count = 1;
    config.reserve_bytes = evhost_drain_bytes(&config);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
}

static void t_a_host_in_a_hurry_writes_what_waits(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK_EQ_I64(test, push_bulk(), EVHOST_OK);
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK(test, !evhost_has_input(&kit_host) && wide_hall_state()->bulks == 0);
    evhost_hurry(&kit_host, true);
    CHECK(test, evhost_has_input(&kit_host));
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK(test, wide_hall_state()->bulks == 1 && evhost_seal(&kit_host));
    evhost_unseal(&kit_host);
    evhost_hurry(&kit_host, false);
    CHECK_EQ_I64(test, push_bulk(), EVHOST_OK);
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
}

static void t_nothing_is_sealed_while_something_waits(ctest_t *test) {
    open_waiting(test);
    CHECK(test, !evhost_seal(NULL) && !evhost_seal(&kit_host));
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK_EQ_I64(test, push_bulk(), EVHOST_OK);
    CHECK(test, !evhost_seal(&kit_host));
    evhost_hurry(&kit_host, true);
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK_EQ_I64(test, push_tick(), EVHOST_OK);
    CHECK(test, !evhost_seal(&kit_host));
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK(test, evhost_seal(&kit_host));
    evhost_close(&kit_host);
    CHECK(test, !evhost_seal(&kit_host));
}

static void t_a_sealed_host_writes_nothing_and_says_so(ctest_t *test) {
    const evhost_swap_args args = {.application = &wide_application};
    uint64_t size;
    open_waiting(test);
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK(test, evhost_seal(&kit_host) && !evhost_written_late(&kit_host));
    size = kit_file_size();
    CHECK_EQ_I64(test, push_bulk(), EVHOST_SEALED);
    CHECK(test, evhost_written_late(&kit_host));
    evhost_unseal(&kit_host);
    CHECK(test, !evhost_written_late(&kit_host) && evhost_seal(&kit_host));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_SEALED);
    CHECK(test, evhost_written_late(&kit_host));
    evhost_unseal(&kit_host);
    CHECK(test, evhost_seal(&kit_host));
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, NULL), EVHOST_SEALED);
    CHECK(test, evhost_written_late(&kit_host) && evhost_is_open(&kit_host));
    evhost_close(&kit_host);
    CHECK_EQ_U64(test, kit_file_size(), size);
    CHECK(test, !kit_lock_held());
}

static void t_a_host_without_its_seal_writes_again(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK(test, evhost_seal(&kit_host));
    evhost_unseal(&kit_host);
    CHECK_EQ_I64(test, push_tick(), EVHOST_OK);
    CHECK_EQ_I64(test, settle(), EVHOST_IDLE);
    CHECK_EQ_U64(test, wide_door_state()->ticks, 1);
}

CTEST_SUITE("evhost_seal",
            {"a_host_in_a_hurry_writes_what_waits", t_a_host_in_a_hurry_writes_what_waits},
            {"nothing_is_sealed_while_something_waits", t_nothing_is_sealed_while_something_waits},
            {"a_sealed_host_writes_nothing_and_says_so", t_a_sealed_host_writes_nothing_and_says_so},
            {"a_host_without_its_seal_writes_again", t_a_host_without_its_seal_writes_again})
