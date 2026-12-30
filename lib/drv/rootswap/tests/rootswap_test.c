#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"

enum { SOME_TURNS = 4, MANY_CALLS = 8, SLOW_MS = 400 };

static root_exchanger quick;

static bool serves(void) {
    if (!swap_kit_starts() || swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    swap_kit.offered = true;
    return true;
}

static void t_a_new_one_takes_the_place_of_the_old_one(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1 && !swap_kit.begun);
    CHECK(test, swap_kit.begins == 1 && swap_kit.settles == 1);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
}

static void t_no_outside_call_begins_before_the_exchange_is_settled(ctest_t *test) {
    root_fx_reset();
    fx_requests = 1;
    CHECK(test, serves());
    CHECK_EQ_U64(test, fx_exchanges, 1);
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, swap_kit.outside_calls_at_settle, 1);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK_EQ_U64(test, fx_exchanges, 2);
}

static void t_calls_under_way_are_answered_before_the_exchange(ctest_t *test) {
    root_fx_reset();
    fx_requests = MANY_CALLS;
    CHECK(test, swap_kit_starts() && fx_exchanges < MANY_CALLS);
    swap_kit.offered = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
    CHECK_EQ_U64(test, swap_kit.outside_calls_at_begin, MANY_CALLS);
    CHECK_EQ_U64(test, swap_kit.answers_at_begin, MANY_CALLS);
}

static void t_a_call_of_one_that_gives_way_is_never_made(ctest_t *test) {
    root_fx_reset();
    fx_requests = 1;
    CHECK(test, serves());
    swap_kit.settles_that_fail = 1;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    CHECK_EQ_U64(test, swap_kit.outside_calls_at_settle, 1);
}

static void t_an_exchange_that_cannot_be_settled_is_taken_back(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    swap_kit.settles_that_fail = 1;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0 && swap_kit.settles == 2 && !swap_kit.begun);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK(test, fx_said("back to the application before") && fx_data_has("events.raw.cut"));
}

static void t_a_way_back_that_cannot_be_settled_ends_the_program(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    swap_kit.settles_that_fail = 2;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, swap_kit.ends == 0 && swap_kit.begun);
    CHECK_EQ_U64(test, fx_said_count("the answer to the order cannot be written; the program ends before anybody is answered"), 1);
}

static void t_what_cannot_be_put_aside_stays_named(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    swap_kit.settles_that_fail = 1;
    swap_kit.has_no_room_aside = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, swap_kit.begun && swap_kit.ends == 0 && swap_kit.settles == 1);
    CHECK(test, fx_said_error("what the new application wrote cannot be put aside; nothing is served: "));
}

static void t_what_somebody_else_wrote_is_not_cut(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    swap_kit.settles_that_fail = 1;
    swap_kit.names_another = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_FAILED);
    CHECK(test, swap_kit.begun && swap_kit.ends == 0 && swap_kit.settles == 1 && !fx_data_has("events.raw.cut"));
    CHECK(test, fx_said_error("nothing is cut and nothing is served: "));
}

static void t_a_place_that_cannot_be_written_changes_nothing(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    swap_kit.refuses_the_place = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_REFUSED && swap_kit_running() == 0 && swap_kit.settles == 1);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
}

static void t_a_place_neither_written_nor_taken_back_ends_the_program(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    swap_kit.refuses_the_place = true;
    swap_kit.settles_that_fail = 1;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_EXIT_HOST);
    CHECK(test, swap_kit.ends == 0 && swap_kit.settles == 1);
}

static void t_a_write_behind_the_place_is_refused_and_seen(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    swap_kit.writes_late = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK_EQ_I64(test, swap_kit.late, EVHOST_SEALED);
    CHECK(test, swap_kit.end == ROOTSWAP_REFUSED && swap_kit_running() == 0 && !swap_kit.begun);
    CHECK(test, fx_said_error("the old application would write behind the place of the exchange"));
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    swap_kit.writes_late = false;
    swap_kit.offered = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(2), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static void t_a_new_one_without_its_tool_rows_gives_way(ctest_t *test) {
    root_fx_reset();
    fx_use_rows(true);
    CHECK(test, serves());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0 && !swap_kit.begun);
    CHECK(test, swap_kit.settled_ms - swap_kit.begun_ms >= ROOTSWAP_READY_MS);
    CHECK(test, swap_kit.settled_ms - swap_kit.begun_ms < 2 * ROOTSWAP_READY_MS);
    CHECK(test, fx_said_error("not ready after 1 s: ") && fx_said_error("back to the application before; requests waited "));
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
}

static bool now_it_looks_back(void) {
    static const ev_route back = {.from = FX_FRONT, .into = FX_FRONT, .backfill = true};
    static ev_application application;
    evhost_beside *beside = &rootswap_one.beside;
    for (uint32_t turn = 0; rootswap_one.step != ROOTSWAP_FOLDING && turn < SWAP_KIT_TURNS; turn++) {
        if (swap_kit_turns(1) != ROOT_GOING) return false;
    }
    application = *beside->folding.plan.application;
    application.routes = &back;
    application.route_count = 1;
    beside->folding.plan.application = &application;
    beside->folding.links.build_routes = 1;
    beside->folding.links.routes[0] = (evlink_route){.since = UINT64_MAX};
    return rootswap_one.step == ROOTSWAP_FOLDING;
}

static void t_a_look_into_the_past_is_left_to_a_start(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves() && now_it_looks_back());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_AT_START && swap_kit.begins == 0 && swap_kit_running() == 0);
    CHECK_EQ_U64(test, fx_said_count("a new system has old records to look through"), 1);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
}

static drv_patience holds;
static drv_patience let_go_at;

static bool holds_on(const void *self, drv_patience patience) {
    (void)self;
    return holds <= patience;
}

static void is_let_go(void *self, drv_patience patience) {
    (void)self;
    let_go_at = patience;
    holds = DRV_WAITS;
}

static uint64_t waits_for(drv_patience kind) {
    drv *driver = &rootswap_one.running.memory->loop.drivers[0];
    const uint64_t ordered = rootswap_now(&rootswap_one);
    holds = kind;
    let_go_at = DRV_WAITS;
    driver->calm = holds_on;
    driver->let_go = is_let_go;
    while (swap_kit.ends == 0 && rootswap_now(&rootswap_one) - ordered < ROOTSWAP_GIVE_UP_MS) {
        simclock_advance(&fx_clock, SLOW_MS);
        if (swap_kit_turns(1) != ROOT_GOING) return 0;
    }
    return swap_kit.begun_ms - ordered;
}

static bool ends_after(drv_patience kind, uint64_t limit) {
    uint64_t waited;
    root_fx_reset();
    if (!serves()) return false;
    waited = waits_for(kind);
    return swap_kit.end == ROOTSWAP_SWITCHED && let_go_at == kind && waited >= limit && waited < limit + SOME_TURNS * SLOW_MS;
}

static void t_the_wait_for_others_ends(ctest_t *test) {
    CHECK(test, ends_after(DRV_WAITS_FOR_NO_REQUEST, ROOTSWAP_REQUESTS_MS));
    CHECK(test, ends_after(DRV_WAITS_FOR_NO_ANSWER, ROOTSWAP_ANSWERS_MS));
    CHECK(test, ends_after(DRV_WAITS_FOR_NO_UPLOAD, ROOTSWAP_UPLOADS_MS));
}

static https_outcome slow_exchange(void *context, const root_asked *asked) {
    simclock_advance(&fx_clock, SLOW_MS);
    return quick.exchange(context, asked);
}

static void t_a_slow_turn_after_the_exchange_is_told(ctest_t *test) {
    root_fx_reset();
    fx_requests = 1;
    CHECK(test, serves());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && fx_said_count("slow turn: https") == 0);
    quick = rootswap_one.running.memory->counter.inner;
    rootswap_one.running.memory->counter.inner.exchange = slow_exchange;
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK_EQ_U64(test, fx_said_count("slow turn: https"), 1);
}

static void t_a_start_is_counted_once_and_with_the_lock(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    CHECK(test, swap_kit.starts == 1 && swap_kit.held_at_start);
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK_EQ_U64(test, swap_kit.starts, 1);
}

static void t_a_start_that_finds_another_server_is_not_counted(ctest_t *test) {
    root_fx_reset();
    fx_lock_busy = true;
    CHECK(test, !swap_kit_starts());
    CHECK_EQ_U64(test, swap_kit.starts, 0);
}

static void t_a_stop_is_told_once(ctest_t *test) {
    root_fx_reset();
    CHECK(test, serves());
    fx_turns_left = 0;
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, swap_kit.stops, 1);
}

CTEST_SUITE("rootswap",
            {"a_new_one_takes_the_place_of_the_old_one", t_a_new_one_takes_the_place_of_the_old_one},
            {"no_outside_call_begins_before_the_exchange_is_settled", t_no_outside_call_begins_before_the_exchange_is_settled},
            {"calls_under_way_are_answered_before_the_exchange", t_calls_under_way_are_answered_before_the_exchange},
            {"a_call_of_one_that_gives_way_is_never_made", t_a_call_of_one_that_gives_way_is_never_made},
            {"an_exchange_that_cannot_be_settled_is_taken_back", t_an_exchange_that_cannot_be_settled_is_taken_back},
            {"a_way_back_that_cannot_be_settled_ends_the_program", t_a_way_back_that_cannot_be_settled_ends_the_program},
            {"what_cannot_be_put_aside_stays_named", t_what_cannot_be_put_aside_stays_named},
            {"what_somebody_else_wrote_is_not_cut", t_what_somebody_else_wrote_is_not_cut},
            {"a_place_that_cannot_be_written_changes_nothing", t_a_place_that_cannot_be_written_changes_nothing},
            {"a_place_neither_written_nor_taken_back_ends_the_program", t_a_place_neither_written_nor_taken_back_ends_the_program},
            {"a_write_behind_the_place_is_refused_and_seen", t_a_write_behind_the_place_is_refused_and_seen},
            {"a_new_one_without_its_tool_rows_gives_way", t_a_new_one_without_its_tool_rows_gives_way},
            {"a_look_into_the_past_is_left_to_a_start", t_a_look_into_the_past_is_left_to_a_start},
            {"the_wait_for_others_ends", t_the_wait_for_others_ends},
            {"a_slow_turn_after_the_exchange_is_told", t_a_slow_turn_after_the_exchange_is_told},
            {"a_start_is_counted_once_and_with_the_lock", t_a_start_is_counted_once_and_with_the_lock},
            {"a_start_that_finds_another_server_is_not_counted", t_a_start_that_finds_another_server_is_not_counted},
            {"a_stop_is_told_once", t_a_stop_is_told_once})
