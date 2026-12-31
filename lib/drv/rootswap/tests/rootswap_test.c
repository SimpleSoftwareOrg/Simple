#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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

static uint64_t waited_ms(void) {
    static const char BEFORE[] = "exchanged; requests waited ";
    for (uint32_t index = 0; index < fx_line_count(); index++) {
        const char *found = strstr(fx_line_at(index)->text, BEFORE);
        if (found != NULL) return strtoull(found + sizeof BEFORE - 1u, NULL, 10);
    }
    return 0;
}

static bool now_it_answers(void) {
    for (uint32_t turn = 0; rootswap_one.step != ROOTSWAP_ANSWERING && turn < SWAP_KIT_TURNS; turn++) {
        if (swap_kit_turns(1) != ROOT_GOING) return false;
    }
    return rootswap_one.step == ROOTSWAP_ANSWERING;
}

static https_outcome slow_exchange(void *context, const root_asked *asked) {
    simclock_advance(&fx_clock, SLOW_MS);
    return quick.exchange(context, asked);
}

static void t_a_slow_turn_after_the_exchange_is_told(ctest_t *test) {
    root_fx_reset();
    fx_requests = 1;
    CHECK(test, serves() && now_it_answers());
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && fx_said_count("slow turn: https") == 0);
    quick = rootswap_one.running.memory->counter.inner;
    rootswap_one.running.memory->counter.inner.exchange = slow_exchange;
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK_EQ_U64(test, fx_said_count("slow turn: https"), 1);
}

static void t_a_call_before_the_first_answer_is_in_the_time_requests_waited(ctest_t *test) {
    root_fx_reset();
    fx_requests = 1;
    CHECK(test, serves() && now_it_answers());
    CHECK_EQ_U64(test, fx_said_count("exchanged; requests waited "), 0);
    quick = rootswap_one.running.memory->counter.inner;
    rootswap_one.running.memory->counter.inner.exchange = slow_exchange;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, waited_ms() >= SLOW_MS && waited_ms() < 2 * SLOW_MS);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK_EQ_U64(test, fx_said_count("exchanged; requests waited "), 1);
}

static drvloop *busy_loop;

static bool is_busy_until_shut(const void *self) {
    (void)self;
    return !busy_loop->shut;
}

static bool is_busy_forever(const void *self) {
    (void)self;
    return true;
}

enum { BACKOFF_HOLDS = 13, BACKOFF_STEP_MS = 1000, BACKOFF_MAX_GAPS = 64 };

static bool pauses_match(const uint64_t *pauses, uint32_t count) {
    static const uint64_t expected[] = {5000, 10000, 20000, 40000, 60000};
    if (count < sizeof expected / sizeof expected[0]) return false;
    for (uint32_t index = 0; index < count; index++) {
        const uint64_t want = index < 4u ? expected[index] : expected[4];
        if (pauses[index] != want) return false;
    }
    return true;
}

typedef struct drain_watch {
    uint64_t pauses[BACKOFF_MAX_GAPS];
    uint32_t holds;
    uint32_t gap_count;
    bool draining;
} drain_watch;

static void watch_drain(drain_watch *watch) {
    const bool draining = rootswap_one.step == ROOTSWAP_DRAINING;
    if (draining && !watch->draining) watch->holds++;
    if (!draining && watch->draining && watch->gap_count < BACKOFF_MAX_GAPS) {
        watch->pauses[watch->gap_count++] = rootswap_one.again_ms - rootswap_now(&rootswap_one);
    }
    watch->draining = draining;
}

static void t_a_busy_program_backs_off_its_drain_holds(ctest_t *test) {
    static drain_watch watch;
    root_fx_reset();
    CHECK(test, serves());
    rootswap_one.running.memory->loop.drivers[0].busy = is_busy_forever;
    while (swap_kit.ends == 0) {
        CHECK_EQ_I64(test, swap_kit_turns(1), ROOT_GOING);
        watch_drain(&watch);
        if (swap_kit.ends == 0) simclock_advance(&fx_clock, BACKOFF_STEP_MS);
    }
    CHECK(test, swap_kit.end == ROOTSWAP_REFUSED && watch.holds == BACKOFF_HOLDS);
    CHECK(test, pauses_match(watch.pauses, watch.gap_count));
}

static void t_a_busy_program_is_exchanged_10_s_after_the_order(ctest_t *test) {
    uint64_t ordered;
    root_fx_reset();
    CHECK(test, serves());
    busy_loop = &rootswap_one.running.memory->loop;
    busy_loop->drivers[0].busy = is_busy_until_shut;
    ordered = rootswap_now(&rootswap_one);
    while (swap_kit.begins == 0 && rootswap_now(&rootswap_one) < ordered + 2 * ROOTSWAP_REQUESTS_MS) {
        simclock_advance(&fx_clock, SLOW_MS);
        CHECK_EQ_I64(test, swap_kit_turns(1), ROOT_GOING);
    }
    CHECK(test, swap_kit.begun_ms - rootswap_one.ordered_ms >= ROOTSWAP_REQUESTS_MS);
    CHECK(test, swap_kit.begun_ms - rootswap_one.ordered_ms < ROOTSWAP_REQUESTS_MS + SOME_TURNS * SLOW_MS);
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static bool half_is_open;

static bool is_calm_without_half(const void *self) {
    (void)self;
    return !half_is_open;
}

static void half_is_closed(void *self, uint64_t now_ms) {
    (void)self;
    (void)now_ms;
    half_is_open = false;
}

static void t_half_a_request_is_waited_for_10_s_and_then_closed(ctest_t *test) {
    drv *driver;
    uint64_t ordered;
    root_fx_reset();
    CHECK(test, serves());
    half_is_open = true;
    driver = &rootswap_one.running.memory->loop.drivers[0];
    driver->calm = is_calm_without_half;
    driver->let_go = half_is_closed;
    ordered = rootswap_now(&rootswap_one);
    while (half_is_open && rootswap_now(&rootswap_one) < ordered + 2 * ROOTSWAP_REQUESTS_MS) {
        CHECK(test, swap_kit.begins == 0);
        simclock_advance(&fx_clock, SLOW_MS);
        CHECK_EQ_I64(test, swap_kit_turns(1), ROOT_GOING);
    }
    CHECK(test, rootswap_now(&rootswap_one) - ordered >= ROOTSWAP_REQUESTS_MS);
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
}

static bool let_go_saw_open;

static void record_shut_on_let_go(void *self, uint64_t now_ms) {
    (void)self;
    (void)now_ms;
    if (!busy_loop->shut) let_go_saw_open = true;
    half_is_open = false;
}

static void t_let_go_is_not_called_while_shut_is_false(ctest_t *test) {
    drv *driver;
    uint64_t ordered;
    root_fx_reset();
    CHECK(test, serves());
    half_is_open = true;
    let_go_saw_open = false;
    busy_loop = &rootswap_one.running.memory->loop;
    driver = &busy_loop->drivers[0];
    driver->calm = is_calm_without_half;
    driver->let_go = record_shut_on_let_go;
    ordered = rootswap_now(&rootswap_one);
    while (half_is_open && rootswap_now(&rootswap_one) < ordered + 2 * ROOTSWAP_REQUESTS_MS) {
        simclock_advance(&fx_clock, SLOW_MS);
        CHECK_EQ_I64(test, swap_kit_turns(1), ROOT_GOING);
    }
    CHECK(test, !half_is_open && !let_go_saw_open);
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
}

static uint32_t page_closes;
static plis_t page_listener;

static int64_t page_ok(void *context) { (void)context; return 20; }
static int64_t page_fine(void *context, int handle) { (void)context; (void)handle; return 0; }
static int64_t page_bind(void *context, int handle, const uint8_t addr[4], uint16_t port) {
    (void)context; (void)handle; (void)addr; (void)port; return 0;
}
static int64_t page_listen(void *context, int handle, int backlog) { (void)context; (void)handle; (void)backlog; return 0; }
static int64_t page_name(void *context, int handle, uint16_t *port) { (void)context; (void)handle; *port = 1; return 0; }
static int64_t page_close(void *context, int handle) { (void)context; (void)handle; page_closes++; return 0; }

static bool open_fake_page_port(void) {
    static plis_sys_t table;
    uint16_t port = 0;
    table = plis_sys_libc;
    table.socket = page_ok;
    table.reuse_addr = page_fine;
    table.bind = page_bind;
    table.listen = page_listen;
    table.getsockname = page_name;
    table.close = page_close;
    page_closes = 0;
    if (!plis_init(&page_listener, &table, NULL) || plis_listen(&page_listener, &port) != PLIS_OK) return false;
    rootswap_one.world.pages_listener = &page_listener;
    return true;
}

static void t_the_way_back_closes_a_new_port_the_failed_one_opened(ctest_t *test) {
    root_fx_reset();
    fx_use_rows(true);
    CHECK(test, serves() && open_fake_page_port());
    while (rootswap_one.step != ROOTSWAP_OPENING && swap_kit.ends == 0) CHECK_EQ_I64(test, swap_kit_turns(1), ROOT_GOING);
    CHECK(test, rootswap_one.step == ROOTSWAP_OPENING);
    rootswap_one.running.memory->pages.listening = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && page_closes == 1 && !plis_is_listening(&page_listener));
}

static uint32_t closed_place_calls;
static uint8_t closed_place_last;

static void record_close_place(void *context, uint8_t place) {
    (void)context;
    closed_place_calls++;
    closed_place_last = place;
}

static void t_keys_dir_is_closed_when_the_next_has_no_keys(ctest_t *test) {
    root_fx_reset();
    closed_place_calls = 0;
    closed_place_last = 0;
    CHECK(test, serves());
    rootswap_one.world.close = record_close_place;
    rootswap_one.running.memory->keys.opened = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && closed_place_calls == 1 && closed_place_last == ROOT_PLACE_KEYS);
}

static bool driver_bytes_zero(const root_memory *memory) {
    const unsigned char *marks[] = {memory->sockets.held, memory->calls.held, memory->media.server.told,
                                    memory->hooks.server.key_bytes, (const unsigned char *)memory->keys.server.run,
                                    (const unsigned char *)memory->pages.server.line};
    for (size_t index = 0; index < sizeof marks / sizeof marks[0]; index++) {
        if (*marks[index] != 0) return false;
    }
    return true;
}

static void mark_driver_bytes(root_memory *memory) {
    memory->sockets.held[0] = 0x5A;
    memory->calls.held[0] = 0x5A;
    memory->media.server.told[0] = 0x5A;
    memory->hooks.server.key_bytes[0] = 0x5A;
    memory->keys.server.run[0] = 0x5A;
    memory->pages.server.line[0] = 0x5A;
}

static void t_driver_buffers_are_wiped_when_the_old_one_gives_way(ctest_t *test) {
    root_fx_reset();
    fx_use_rows(true);
    CHECK(test, serves());
    mark_driver_bytes(rootswap_one.running.memory);
    while (rootswap_one.step != ROOTSWAP_OPENING && swap_kit.ends == 0) CHECK_EQ_I64(test, swap_kit_turns(1), ROOT_GOING);
    CHECK(test, rootswap_one.step == ROOTSWAP_OPENING && driver_bytes_zero(rootswap_one.other.memory));
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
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
            {"half_a_request_is_waited_for_10_s_and_then_closed", t_half_a_request_is_waited_for_10_s_and_then_closed},
            {"let_go_is_not_called_while_shut_is_false", t_let_go_is_not_called_while_shut_is_false},
            {"the_way_back_closes_a_new_port_the_failed_one_opened", t_the_way_back_closes_a_new_port_the_failed_one_opened},
            {"keys_dir_is_closed_when_the_next_has_no_keys", t_keys_dir_is_closed_when_the_next_has_no_keys},
            {"driver_buffers_are_wiped_when_the_old_one_gives_way", t_driver_buffers_are_wiped_when_the_old_one_gives_way},
            {"a_slow_turn_after_the_exchange_is_told", t_a_slow_turn_after_the_exchange_is_told},
            {"a_call_before_the_first_answer_is_in_the_time_requests_waited", t_a_call_before_the_first_answer_is_in_the_time_requests_waited},
            {"a_busy_program_is_exchanged_10_s_after_the_order", t_a_busy_program_is_exchanged_10_s_after_the_order},
            {"a_busy_program_backs_off_its_drain_holds", t_a_busy_program_backs_off_its_drain_holds},
            {"a_start_is_counted_once_and_with_the_lock", t_a_start_is_counted_once_and_with_the_lock},
            {"a_start_that_finds_another_server_is_not_counted", t_a_start_that_finds_another_server_is_not_counted},
            {"a_stop_is_told_once", t_a_stop_is_told_once})
