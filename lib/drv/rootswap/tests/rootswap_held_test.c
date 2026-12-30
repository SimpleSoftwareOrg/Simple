#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/rawfile/rawfile.h"

enum { SOME_TURNS = 4, TICKS = 2000, LONG_LOG_BYTES = 200000, HELD_READS_MOST = RAWFILE_MIN_WINDOW_BYTES + 4096, KEPT_BYTES = 10 };

static bool is_kept_missing;

static bool wanted(const void *state, uint32_t row, blobs_wanted *answer) {
    *answer = (blobs_wanted){.stream = 1, .bytes = KEPT_BYTES};
    memset(answer->hash, 1, sizeof answer->hash);
    return is_kept_missing && state != NULL && row == 0;
}

static bool serves(void) {
    if (!swap_kit_starts() || swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    swap_kit.offered = true;
    return true;
}

static bool grows(void) {
    const clock_tick tick = {.at_s = FX_WALL_SECONDS};
    const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
    swap_kit.offered = false;
    for (uint32_t count = 0; count < TICKS; count++) {
        if (evhost_push(&rootswap_one.running.memory->host, &input) != EVHOST_OK || swap_kit_turns(1) != ROOT_GOING) return false;
    }
    swap_kit.offered = true;
    return true;
}

static void t_a_long_file_is_not_read_while_requests_wait(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves() && grows());
    CHECK(test, fx_data_size("events.raw") > LONG_LOG_BYTES);
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
    CHECK(test, swap_kit.read_at_begin > LONG_LOG_BYTES);
    CHECK(test, swap_kit.read_at_settle - swap_kit.read_at_begin <= HELD_READS_MOST);
}

static void t_what_was_folded_beside_and_does_not_fit_gives_way(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    swap_kit.does_not_fit = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0 && !swap_kit.begun);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
}

static void t_a_kept_answer_that_is_missing_is_left_to_a_start(ctest_t *test) {
    root_fx_reset();
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = FX_FRONT, .kind = FX_PART, .reply = FX_STORED, .driver = ROOT_DRIVER_BLOBS};
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = FX_FRONT, .kind = FX_CLOSE, .reply = FX_STORED, .driver = ROOT_DRIVER_BLOBS};
    fx_config.kept = (root_kept){.selector = "desk.book", .wanted = wanted, .state_bytes = sizeof(fx_book), .rows = 1};
    is_kept_missing = true;
    CHECK(test, serves());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_AT_START && swap_kit.begins == 0 && swap_kit_running() == 0);
    CHECK_EQ_U64(test, fx_said_count("an answer that was kept is missing and is rebuilt by a start"), 1);
    is_kept_missing = false;
    swap_kit.offered = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(2), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static void t_a_poisoned_event_file_asks_for_a_hand_and_blames_no_application(ctest_t *test) {
    root_fx_reset();
    CHECK(test, fx_data_put("events.raw.poisoned", "0\n"));
    CHECK(test, !swap_kit_starts());
    CHECK_EQ_I64(test, swap_kit.code_at_start, ROOT_EXIT_FAILED);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0);
}

static void t_an_event_file_that_cannot_be_read_now_is_tried_again(ctest_t *test) {
    static simfs_watch watch;
    root_fx_reset();
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_AT, .fail_at = 1};
    CHECK(test, serves());
    evhost_close(&rootswap_one.running.memory->host);
    simfs_watch_set(&fx_data_fs, &watch);
    CHECK(test, !swap_kit_starts() && watch.hit);
    CHECK_EQ_I64(test, swap_kit.code_at_start, ROOT_EXIT_HOST);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0);
    simfs_watch_set(&fx_data_fs, NULL);
}

CTEST_SUITE("rootswap_held", {"a_long_file_is_not_read_while_requests_wait", t_a_long_file_is_not_read_while_requests_wait},
            {"what_was_folded_beside_and_does_not_fit_gives_way", t_what_was_folded_beside_and_does_not_fit_gives_way},
            {"a_poisoned_event_file_asks_for_a_hand_and_blames_no_application", t_a_poisoned_event_file_asks_for_a_hand_and_blames_no_application},
            {"an_event_file_that_cannot_be_read_now_is_tried_again", t_an_event_file_that_cannot_be_read_now_is_tried_again},
            {"a_kept_answer_that_is_missing_is_left_to_a_start", t_a_kept_answer_that_is_missing_is_left_to_a_start})
