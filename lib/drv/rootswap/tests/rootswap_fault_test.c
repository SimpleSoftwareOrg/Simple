#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootplan/rootplan.h"
#include "lib/drv/rootswap/tests/swap_kit.h"
#include "lib/mod/clock/catalog/clock_catalog.h"

enum { SOME_TURNS = 4, OPEN_ROOM_GUESS = 256, START_ROOM_GUESS = 512, LITTLE_ROOM = 10, THIRD_FSYNC = 3 };

static const char DIG_ONE[] = "1111111111111111111111111111111111111111111111111111111111111111";
static const char DIG_TWO[] = "2222222222222222222222222222222222222222222222222222222222222222";

static rootswap_port inner_port;
static simfs_watch watch;
static simfs_watch blob_watch;
static simfs_watch secret_watch;
static rootplan plan;
static uint64_t room_at_begins;
static bool arm_free_at_begins;
static bool arm_free_at_opening;
static bool arm_fsync_at_begins;
static bool arm_blob_list_at_begins;
static bool arm_poison_at_begins;
static bool arm_guard_at_begins;
static bool arm_poison_at_fold;
static bool arm_room_at_begins;
static bool arm_begins_room;
static bool arm_settled_io;
static bool arm_low_space_settle;
static bool arm_read_at_fold;
static bool arm_room_at_begins_free_on_begun;
static bool use_plan;
static uint64_t room_size;

static bool watch_begun(void *context, evhost_left *left) {
    if (arm_room_at_begins_free_on_begun) {
        arm_room_at_begins_free_on_begun = false;
        fx_data_room_back();
    }
    return inner_port.begun(context, left);
}

static void arm_at_begins(void) {
    if (arm_free_at_begins) {
        watch = (simfs_watch){.fail_kind = SIMFS_WATCH_FREE, .fail_at = 1};
        simfs_watch_set(&fx_data_fs, &watch);
    }
    if (arm_room_at_begins) {
        arm_room_at_begins_free_on_begun = true;
        fx_data_room(room_at_begins);
    }
    if (arm_fsync_at_begins) fx_data_fault(SIMFS_FAULT_FSYNC_IO, THIRD_FSYNC);
    if (arm_blob_list_at_begins) {
        blob_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_LIST, .fail_at = 1};
        simfs_watch_set(&drv_root_fx_blob_fs, &blob_watch);
    }
    if (arm_poison_at_begins) (void)fx_data_put("events.raw.poisoned", "0\n");
    if (arm_guard_at_begins) rootswap_one.running.memory->guard.poisoned = true;
    if (arm_low_space_settle) {
        arm_room_at_begins_free_on_begun = true;
        fx_data_room(room_at_begins);
        rootswap_one.other.memory->access.endpoints_selector = "desk.none";
    }
}

static bool watch_begins(void *context, const rootswap_sight *sight, const rawfile_place *place) {
    bool started;
    if (arm_begins_room) fx_data_room(room_size);
    if (use_plan) {
        rootanswer_place begun = {.offset = place->offset, .group = place->group, .crc = place->crc};
        memcpy(begun.digest, DIG_TWO, ROOTANSWER_HEX_BYTES);
        if (!rootplan_begins(&plan, sight->data, &begun)) return false;
    }
    started = inner_port.begins(context, sight, place);
    arm_at_begins();
    return started;
}

static bool watch_settled(void *context, const rootswap_sight *sight, const rootswap_ended *how) {
    rootplan_ended ended = {.end = ROOTPLAN_REFUSED, .digest = DIG_TWO, .sentence = how->sentence};
    if (arm_settled_io && how->end == ROOTSWAP_SWITCHED) {
        arm_settled_io = false;
        watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .no_space = true};
        simfs_watch_set(&fx_data_fs, &watch);
    }
    if (use_plan) {
        if (how->unblamed) ended.end = ROOTPLAN_UNBLAMED;
        else if (how->end == ROOTSWAP_SWITCHED) ended.end = ROOTPLAN_SWITCHED;
        else if (how->wanted) ended.end = ROOTPLAN_CAME_BACK;
        if (!rootplan_settles(&plan, sight->data, &ended)) return false;
    }
    return inner_port.settled(context, sight, how);
}

static bool watch_stopped(void *context, const rootswap_sight *sight) {
    if (use_plan && !rootplan_stops(&plan, sight->data)) return false;
    return inner_port.stopped(context, sight);
}

static void watch_ended(void *context, const rootswap_ended *how) {
    if (use_plan && !how->unblamed && how->end == ROOTSWAP_REFUSED) {
        const rootplan_ended ended = {.end = ROOTPLAN_REFUSED, .digest = DIG_TWO, .sentence = how->sentence};
        rootplan_ends(&plan, &ended);
    }
    inner_port.ended(context, how);
}

static bool watch_stopping(void *context) {
    if (arm_free_at_opening && rootswap_one.step == ROOTSWAP_OPENING) {
        arm_free_at_opening = false;
        watch = (simfs_watch){.fail_kind = SIMFS_WATCH_FREE, .fail_at = 1};
        simfs_watch_set(&fx_data_fs, &watch);
    }
    return fx_stopping(context);
}

static bool watch_wants_back(void *context, const rootswap_sight *sight) {
    if (arm_read_at_fold && rootswap_one.step == ROOTSWAP_FOLDING) {
        arm_read_at_fold = false;
        watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_AT, .fail_at = 1, .name_len = sizeof "events.raw" - 1u};
        simfs_watch_set(&fx_data_fs, &watch);
    }
    if (arm_poison_at_fold && rootswap_one.step == ROOTSWAP_BEGINNING) {
        arm_poison_at_fold = false;
        rootswap_one.running.memory->guard.poisoned = true;
    }
    return inner_port.wants_back(context, sight);
}

static void reset_flags(void) {
    memset(&watch, 0, sizeof watch);
    memset(&blob_watch, 0, sizeof blob_watch);
    memset(&secret_watch, 0, sizeof secret_watch);
    memset(&plan, 0, sizeof plan);
    room_at_begins = 0;
    room_size = 0;
    arm_free_at_begins = false;
    arm_free_at_opening = false;
    arm_fsync_at_begins = false;
    arm_blob_list_at_begins = false;
    arm_poison_at_begins = false;
    arm_guard_at_begins = false;
    arm_poison_at_fold = false;
    arm_room_at_begins = false;
    arm_begins_room = false;
    arm_settled_io = false;
    arm_low_space_settle = false;
    arm_read_at_fold = false;
    arm_room_at_begins_free_on_begun = false;
    use_plan = false;
}

static void wrap_port(void) {
    inner_port = rootswap_one.port;
    rootswap_one.world.stopping = watch_stopping;
    rootswap_one.port.begins = watch_begins;
    rootswap_one.port.begun = watch_begun;
    rootswap_one.port.settled = watch_settled;
    rootswap_one.port.stopped = watch_stopped;
    rootswap_one.port.ended = watch_ended;
    rootswap_one.port.wants_back = watch_wants_back;
}

static bool serves_with_plan(void) {
    const ports_kfs_t data = simfs_port(&fx_data_fs);
    const rootplan_order first = {.number = 1, .digest = DIG_ONE};
    const rootplan_order second = {.number = 2, .digest = DIG_TWO};
    const uint64_t now_ms = fx_world.mono.ops->now_ms(fx_world.mono.ctx);
    use_plan = true;
    rootplan_takes(&plan, ROOTPLAN_ORDERED, &first);
    rootplan_serves(&plan, now_ms);
    if (!rootplan_keep(&plan, &data)) return false;
    if (rootplan_sees(&plan, &second, now_ms) != ROOTPLAN_TRIES_IT) return false;
    return rootplan_counts(&plan, &data);
}

static bool serves(bool with_plan) {
    root_fx_reset();
    reset_flags();
    if (!swap_kit_starts() || swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    wrap_port();
    if (with_plan && !serves_with_plan()) return false;
    swap_kit.offered = true;
    return true;
}

static void clear_watches(void) {
    simfs_watch_set(&fx_data_fs, NULL);
    simfs_watch_set(&drv_root_fx_blob_fs, NULL);
    simfs_watch_set(&fx_secret_fs, NULL);
    fx_data_room_back();
}

static void t_a_failing_free_check_at_open_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(false));
    arm_free_at_begins = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, watch.hit && swap_kit.stops == 1 && swap_kit.ends == 0 && swap_kit.begun);
    clear_watches();
}

static bool serves_with_rows(void) {
    root_fx_reset();
    reset_flags();
    fx_use_rows(true);
    if (!swap_kit_starts() || swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    wrap_port();
    swap_kit.offered = true;
    return true;
}

static void t_a_failing_free_check_while_opening_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves_with_rows());
    arm_free_at_opening = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK_EQ_U64(test, (uint64_t)watch.hit * 1000u + (uint64_t)swap_kit.stops * 100u + (uint64_t)swap_kit.ends * 10u + (uint64_t)swap_kit.begun, 1101);
    clear_watches();
}

static void t_a_full_disk_at_open_group_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(true));
    arm_room_at_begins = true;
    room_at_begins = LITTLE_ROOM;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0 && swap_kit.begun);
    CHECK(test, plan.answer.state == ROOTANSWER_TRYING && plan.answer.tries == 0);
    clear_watches();
}

static uint64_t measure_open_bytes(void) {
    static uint64_t open_bytes;
    uint64_t before;
    if (open_bytes > 0) return open_bytes;
    if (!serves(false)) return 0;
    before = fx_data_size("events.raw");
    if (swap_kit_turns_until(1) != ROOT_GOING) return 0;
    open_bytes = fx_data_size("events.raw") - before;
    return open_bytes > OPEN_ROOM_GUESS ? OPEN_ROOM_GUESS : open_bytes;
}

static void t_a_full_disk_at_start_group_keeps_the_order_open(ctest_t *test) {
    const uint64_t grown = measure_open_bytes();
    CHECK(test, grown > 0 && serves(true));
    arm_room_at_begins = true;
    room_at_begins = grown > LITTLE_ROOM ? grown - LITTLE_ROOM : START_ROOM_GUESS;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0 && swap_kit.begun);
    CHECK(test, plan.answer.state == ROOTANSWER_TRYING && plan.answer.tries == 0);
    clear_watches();
}

static void t_a_failing_fsync_at_settle_group_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(true));
    arm_fsync_at_begins = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0 && swap_kit.begun);
    CHECK(test, plan.answer.state == ROOTANSWER_TRYING && plan.answer.tries == 0);
    clear_watches();
}

static void t_low_space_at_settle_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(true));
    arm_low_space_settle = true;
    room_at_begins = 4096;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0 && swap_kit.begun);
    CHECK(test, plan.answer.state == ROOTANSWER_TRYING && plan.answer.tries == 0);
    clear_watches();
}

static void t_a_full_disk_at_begins_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(true));
    arm_begins_room = true;
    room_size = 240;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, plan.answer.state == ROOTANSWER_TRYING && plan.answer.begun.offset == 0);
    CHECK(test, plan.answer.tries == 0 && plan.after == 1);
    clear_watches();
}

static void t_a_full_disk_at_settled_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(true));
    arm_settled_io = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, watch.hit && swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    CHECK(test, plan.answer.state == ROOTANSWER_TRYING && plan.answer.begun.offset == 0 && plan.answer.tries == 0 && plan.after == 1);
    clear_watches();
}

static void t_a_failing_beside_open_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(false));
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_ALL, .fail_at = 1, .name_len = sizeof "events.raw" - 1u};
    simfs_watch_set(&fx_data_fs, &watch);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK(test, watch.hit && swap_kit.ends == 0 && rootswap_one.step == ROOTSWAP_BEGINNING);
    clear_watches();
    simclock_advance(&fx_clock, ROOTSWAP_RETRY_FIRST_MS);
    CHECK(test, swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static void t_a_failing_beside_fold_keeps_the_order_open(ctest_t *test) {
    const clock_tick tick = {.at_s = FX_WALL_SECONDS};
    const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
    CHECK(test, serves(false) && evhost_push(&rootswap_one.running.memory->host, &input) == EVHOST_OK);
    arm_read_at_fold = true;
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK(test, watch.hit && swap_kit.ends == 0 && rootswap_one.step == ROOTSWAP_FOLDING);
    clear_watches();
    simclock_advance(&fx_clock, ROOTSWAP_RETRY_FIRST_MS);
    CHECK(test, swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static void t_a_failing_credentials_read_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(false) && fx_write_credentials("ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n"));
    secret_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_ALL, .fail_at = 1};
    simfs_watch_set(&fx_secret_fs, &secret_watch);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK(test, secret_watch.hit && swap_kit.ends == 0 && rootswap_one.step == ROOTSWAP_SEATING);
    clear_watches();
    simclock_advance(&fx_clock, ROOTSWAP_RETRY_FIRST_MS);
    CHECK(test, swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static void t_a_failing_blob_sweep_at_open_keeps_the_order_open(ctest_t *test) {
    CHECK(test, serves(false));
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = FX_FRONT, .kind = FX_PART, .reply = FX_STORED, .driver = ROOT_DRIVER_BLOBS};
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = FX_FRONT, .kind = FX_CLOSE, .reply = FX_STORED, .driver = ROOT_DRIVER_BLOBS};
    arm_blob_list_at_begins = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, blob_watch.hit && swap_kit.stops == 1 && swap_kit.ends == 0 && swap_kit.begun);
    clear_watches();
}

static void t_a_poisoned_event_file_in_open_blames_nobody(ctest_t *test) {
    CHECK(test, serves(false));
    arm_poison_at_begins = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_FAILED);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0 && swap_kit.begun);
    CHECK_EQ_U64(test, fx_said_count("the event file is poisoned"), 1);
    clear_watches();
}

static void t_a_poisoned_guard_without_mark_is_handed_over(ctest_t *test) {
    CHECK(test, serves(false));
    arm_guard_at_begins = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, swap_kit.stops == 1 && swap_kit.ends == 0 && swap_kit.begun);
    CHECK_EQ_U64(test, fx_said_count("no mark of that could be left"), 1);
    clear_watches();
}

static void t_a_poisoned_event_file_in_fold_blames_nobody(ctest_t *test) {
    const clock_tick tick = {.at_s = FX_WALL_SECONDS};
    const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
    CHECK(test, serves(false) && evhost_push(&rootswap_one.running.memory->host, &input) == EVHOST_OK);
    arm_poison_at_fold = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK_EQ_U64(test, (uint64_t)swap_kit.stops * 100u + (uint64_t)swap_kit.ends * 10u + (uint64_t)swap_kit.begins, 100);
    clear_watches();
}

CTEST_SUITE("rootswap_fault",
            {"a_failing_free_check_at_open_keeps_the_order_open", t_a_failing_free_check_at_open_keeps_the_order_open},
            {"a_failing_free_check_while_opening_keeps_the_order_open", t_a_failing_free_check_while_opening_keeps_the_order_open},
            {"a_full_disk_at_open_group_keeps_the_order_open", t_a_full_disk_at_open_group_keeps_the_order_open},
            {"a_full_disk_at_start_group_keeps_the_order_open", t_a_full_disk_at_start_group_keeps_the_order_open},
            {"a_failing_fsync_at_settle_group_keeps_the_order_open", t_a_failing_fsync_at_settle_group_keeps_the_order_open},
            {"low_space_at_settle_keeps_the_order_open", t_low_space_at_settle_keeps_the_order_open},
            {"a_full_disk_at_begins_keeps_the_order_open", t_a_full_disk_at_begins_keeps_the_order_open},
            {"a_full_disk_at_settled_keeps_the_order_open", t_a_full_disk_at_settled_keeps_the_order_open},
            {"a_failing_beside_open_keeps_the_order_open", t_a_failing_beside_open_keeps_the_order_open},
            {"a_failing_beside_fold_keeps_the_order_open", t_a_failing_beside_fold_keeps_the_order_open},
            {"a_failing_credentials_read_keeps_the_order_open", t_a_failing_credentials_read_keeps_the_order_open},
            {"a_failing_blob_sweep_at_open_keeps_the_order_open", t_a_failing_blob_sweep_at_open_keeps_the_order_open},
            {"a_poisoned_event_file_in_open_blames_nobody", t_a_poisoned_event_file_in_open_blames_nobody},
            {"a_poisoned_guard_without_mark_is_handed_over", t_a_poisoned_guard_without_mark_is_handed_over},
            {"a_poisoned_event_file_in_fold_blames_nobody", t_a_poisoned_event_file_in_fold_blames_nobody})
