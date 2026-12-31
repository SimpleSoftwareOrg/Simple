#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/rawfile/rawfile.h"

enum { SOME_TURNS = 4, TICKS = 2000, LONG_LOG_BYTES = 200000, HELD_READS_MOST = RAWFILE_MIN_WINDOW_BYTES + 4096, KEPT_BYTES = 10, LOG_ROOM = 65536 };

static bool is_kept_missing;
static rootswap_port inner_port;
static simfs_watch tail_watch;
static drvloop *draining_loop;
static bool busy_pending;
static bool push_in_drain;
static bool pushed_in_drain;
static bool arm_tail_read_fail;
static bool arm_tail_corrupt;
static bool tail_corrupted;
static uint64_t start_before_drain;
static uint64_t place_at_begin;
static uint64_t synced_at_begin;

static bool busy_once(const void *self) {
    const clock_tick tick = {.at_s = FX_WALL_SECONDS};
    const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
    (void)self;
    if (!draining_loop->shut || !busy_pending) return false;
    busy_pending = false;
    if (push_in_drain && !pushed_in_drain) {
        start_before_drain = rootswap_one.beside.reader.start;
        pushed_in_drain = evhost_push(&rootswap_one.running.memory->host, &input) == EVHOST_OK;
    }
    return true;
}

static const drv_ops *saved_driver_ops;

static bool drain_take(void *self, const evhost_delivery *delivery) {
    return saved_driver_ops->take(self, delivery);
}

static uint32_t drain_idle(const void *self) {
    return saved_driver_ops->idle_ms(self);
}

static void drain_turn(void *self, const drv_turn *turn) {
    saved_driver_ops->turn(self, turn);
}

static const drv_ops busy_once_ops = {.take = drain_take, .idle_ms = drain_idle,
                                      .turn = drain_turn, .busy = busy_once};

static bool corrupt_tail(void) {
    static unsigned char copy[LOG_ROOM];
    const ports_kfs_t data = simfs_port(&fx_data_fs);
    size_t length = 0;
    if (data.ops->read_all(data.ctx, core_str_from_cstr("events.raw"), (ports_room_t){copy, sizeof copy}, &length) != PORTS_KFS_OK || length == 0) return false;
    copy[length - 1u] ^= 1u;
    return data.ops->replace(data.ctx, core_str_from_cstr("events.raw"), (ports_bytes_t){copy, length}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

static void maybe_arm_tail(void) {
    const uint64_t synced = rawfile_synced_end(&rootswap_one.running.memory->host.file);
    if (!pushed_in_drain || synced <= rootswap_one.beside.reader.start) return;
    if (arm_tail_read_fail) {
        arm_tail_read_fail = false;
        drvloop_hurry(&rootswap_one.running.memory->loop, true);
        tail_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_AT, .fail_at = 1, .name_len = sizeof "events.raw" - 1u};
        simfs_watch_set(&fx_data_fs, &tail_watch);
    }
    if (arm_tail_corrupt) {
        arm_tail_corrupt = false;
        tail_corrupted = corrupt_tail();
    }
}

static bool watch_wants_back(void *context, const rootswap_sight *sight) {
    if (rootswap_one.step == ROOTSWAP_DRAINING) maybe_arm_tail();
    return inner_port.wants_back(context, sight);
}

static bool watch_begins(void *context, const rootswap_sight *sight, const rawfile_place *place) {
    place_at_begin = place->offset;
    synced_at_begin = rawfile_synced_end(&rootswap_one.running.memory->host.file);
    return inner_port.begins(context, sight, place);
}

static void reset_tail_state(void) {
    memset(&tail_watch, 0, sizeof tail_watch);
    busy_pending = false;
    push_in_drain = false;
    pushed_in_drain = false;
    arm_tail_read_fail = false;
    arm_tail_corrupt = false;
    tail_corrupted = false;
    start_before_drain = 0;
    place_at_begin = 0;
    synced_at_begin = 0;
}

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
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_ALL, .fail_at = 1, .name_len = sizeof "events.raw.poisoned" - 1u};
    simfs_watch_set(&fx_data_fs, &watch);
    CHECK(test, !swap_kit_starts() && watch.hit);
    CHECK_EQ_I64(test, swap_kit.code_at_start, ROOT_EXIT_HOST);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0);
    simfs_watch_set(&fx_data_fs, NULL);
}

static bool serves_for_drain(void) {
    root_fx_reset();
    reset_tail_state();
    if (!serves()) return false;
    inner_port = rootswap_one.port;
    rootswap_one.port.wants_back = watch_wants_back;
    rootswap_one.port.begins = watch_begins;
    draining_loop = &rootswap_one.running.memory->loop;
    saved_driver_ops = draining_loop->drivers[0].ops;
    draining_loop->drivers[0].ops = &busy_once_ops;
    busy_pending = true;
    push_in_drain = true;
    return true;
}

static void t_a_group_appended_while_draining_is_folded_before_the_hold(ctest_t *test) {
    CHECK(test, serves_for_drain());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, pushed_in_drain && synced_at_begin > start_before_drain && place_at_begin + RAWFILE_COMMIT_BYTES == synced_at_begin);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static bool wait_for_tail_hit(void) {
    for (uint32_t turn = 0; !tail_watch.hit && turn < SWAP_KIT_TURNS; turn++) {
        if (swap_kit_turns(1) != ROOT_GOING) return false;
    }
    return tail_watch.hit;
}

static void t_a_tail_that_cannot_be_read_before_the_hand_over_holds_nothing(ctest_t *test) {
    CHECK(test, serves_for_drain());
    arm_tail_read_fail = true;
    CHECK(test, wait_for_tail_hit() && swap_kit.begins == 0 && swap_kit.ends == 0);
    CHECK(test, !rootswap_one.running.memory->loop.hurry);
    simfs_watch_set(&fx_data_fs, NULL);
    simclock_advance(&fx_clock, ROOTSWAP_RETRY_FIRST_MS);
    CHECK(test, swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static void t_a_corrupt_tail_before_the_hand_over_is_refused(ctest_t *test) {
    CHECK(test, serves_for_drain());
    arm_tail_corrupt = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, tail_corrupted && swap_kit.begins == 0);
    CHECK(test, swap_kit.end == ROOTSWAP_REFUSED && swap_kit_running() == 0);
}

CTEST_SUITE("rootswap_held", {"a_long_file_is_not_read_while_requests_wait", t_a_long_file_is_not_read_while_requests_wait},
            {"what_was_folded_beside_and_does_not_fit_gives_way", t_what_was_folded_beside_and_does_not_fit_gives_way},
            {"a_poisoned_event_file_asks_for_a_hand_and_blames_no_application", t_a_poisoned_event_file_asks_for_a_hand_and_blames_no_application},
            {"an_event_file_that_cannot_be_read_now_is_tried_again", t_an_event_file_that_cannot_be_read_now_is_tried_again},
            {"a_kept_answer_that_is_missing_is_left_to_a_start", t_a_kept_answer_that_is_missing_is_left_to_a_start},
            {"a_group_appended_while_draining_is_folded_before_the_hold", t_a_group_appended_while_draining_is_folded_before_the_hold},
            {"a_tail_that_cannot_be_read_before_the_hand_over_holds_nothing", t_a_tail_that_cannot_be_read_before_the_hand_over_holds_nothing},
            {"a_corrupt_tail_before_the_hand_over_is_refused", t_a_corrupt_tail_before_the_hand_over_is_refused})
