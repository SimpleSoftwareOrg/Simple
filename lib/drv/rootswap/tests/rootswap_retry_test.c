#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootplan/rootplan.h"
#include "lib/drv/rootswap/tests/swap_kit.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/rawfile/rawfile.h"

enum { SOME_TURNS = 4, STEP_MS = 1000, FIRST_WAIT_MS = 10000, SECOND_WAIT_MS = 60000, FAR_MS = 900000, HELD_MOST = 3, LINES_MOST = 5 };
enum { ROOM_BEGINS = 240, ROOM_SETTLE_PAD = 16, MAX_ROWS = 16 };

typedef enum {
    RETRY_PLACE_CREDENTIALS = 0,
    RETRY_PLACE_BESIDE_OPEN,
    RETRY_PLACE_BESIDE_FOLD,
    RETRY_PLACE_BESIDE_CLOSED,
    RETRY_PLACE_SIGNIN,
    RETRY_PLACE_TAIL_READ,
    RETRY_PLACE_TAIL_CLOSED,
    RETRY_PLACE_BEGINS,
    RETRY_PLACE_SETTLED_FULL,
    RETRY_PLACE_SETTLED_LONG,
    RETRY_PLACE_COUNT
} retry_place;

typedef struct place_row {
    retry_place place;
    const char *name;
    bool needs_tick;
    bool needs_credentials;
    bool needs_drain;
    bool needs_plan;
    bool uses_signin;
    uint32_t once_lines;
    uint32_t always_lines;
} place_row;

static const place_row places[RETRY_PLACE_COUNT] = {
    {RETRY_PLACE_CREDENTIALS, "credentials", false, true, false, true, false, 2, 4},
    {RETRY_PLACE_BESIDE_OPEN, "beside_open", false, false, false, true, false, 2, 2},
    {RETRY_PLACE_BESIDE_FOLD, "beside_fold", true, false, false, true, false, 2, 2},
    {RETRY_PLACE_BESIDE_CLOSED, "beside_closed", true, false, false, true, false, 2, 2},
    {RETRY_PLACE_SIGNIN, "signin_keys", false, true, false, true, true, 3, 2},
    {RETRY_PLACE_TAIL_READ, "tail_read", false, false, true, true, false, 2, 2},
    {RETRY_PLACE_TAIL_CLOSED, "tail_closed", false, false, true, true, false, 2, 2},
    {RETRY_PLACE_BEGINS, "begins", false, false, false, true, false, 2, 2},
    {RETRY_PLACE_SETTLED_FULL, "settled_full", false, false, false, true, false, 3, 5},
    {RETRY_PLACE_SETTLED_LONG, "settled_long", false, false, false, true, false, 3, 5},
};

_Static_assert(sizeof places / sizeof places[0] == RETRY_PLACE_COUNT, "every exchange place has a row");

static const char DIG_ONE[] = "1111111111111111111111111111111111111111111111111111111111111111";
static const char DIG_TWO[] = "2222222222222222222222222222222222222222222222222222222222222222";
static const char DIG_THREE[] = "3333333333333333333333333333333333333333333333333333333333333333";
static const char KEY_REST[] = "\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\"";

static rootswap_port inner_port;
static rootplan plan;
static simfs_watch data_watch;
static simfs_watch secret_watch;
static retry_place active_place;
static bool fault_active;
static bool fault_once;
static bool fault_fired;
static bool offer_pending;
static uint64_t order_number;
static const char *order_digest;
static drvloop *draining_loop;
static bool busy_pending;
static bool pushed_in_drain;
static bool arm_stale_result;
static bool hurries_at_rest;
static uint32_t held_count;

static https_outcome silent_exchange(void *context, const root_asked *asked) {
    const https_exchange *call = asked->exchange;
    const core_str_t document = ksfx_one_key_doc("one", ksfx_modulus_2048(), KEY_REST);
    const bool fail = fault_active;
    (void)context;
    fx_exchanges++;
    *asked->reply = (https_reply){.exchanged = 1, .status = fail ? 503 : 200};
    if (fail) {
        fault_fired = true;
        if (fault_once) fault_active = false;
        return HTTPS_ANSWERED;
    }
    if (document.len > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, document.ptr, document.len);
    asked->reply->body_len = core_at_most_u32(document.len, KEYSET_DOC_MAX);
    return HTTPS_ANSWERED;
}

static bool busy_once(const void *self) {
    const clock_tick tick = {.at_s = FX_WALL_SECONDS};
    const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
    (void)self;
    if (!draining_loop->shut || !busy_pending) return false;
    busy_pending = false;
    if (!pushed_in_drain) pushed_in_drain = evhost_push(&rootswap_one.running.memory->host, &input) == EVHOST_OK;
    return true;
}

static const drv_ops *saved_driver_ops;

static bool retry_take(void *self, const evhost_delivery *delivery) {
    return saved_driver_ops->take(self, delivery);
}

static uint32_t retry_idle(const void *self) {
    return saved_driver_ops->idle_ms(self);
}

static void retry_turn(void *self, const drv_turn *turn) {
    saved_driver_ops->turn(self, turn);
}

static const drv_ops busy_once_ops = {.take = retry_take, .idle_ms = retry_idle,
                                      .turn = retry_turn, .busy = busy_once};

static void clear_fault_now(void) {
    fault_active = false;
    simfs_watch_set(&fx_data_fs, NULL);
    simfs_watch_set(&fx_secret_fs, NULL);
    fx_data_room_back();
}

static void arm_close_beside(void) {
    if (!fault_active || !rootswap_one.beside.open) return;
    fault_fired = true;
    rawfile_close(&rootswap_one.beside.folding.file);
    if (fault_once) fault_active = false;
}

static void arm_read_at_fault(void) {
    if (!fault_active) return;
    data_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_AT, .fail_at = 1, .name_len = sizeof "events.raw" - 1u};
    simfs_watch_set(&fx_data_fs, &data_watch);
    if (fault_once) fault_active = false;
}

static void arm_for_fold(void) {
    if (active_place == RETRY_PLACE_BESIDE_FOLD) arm_read_at_fault();
    if (active_place == RETRY_PLACE_BESIDE_CLOSED) arm_close_beside();
    if (!fault_once && !pushed_in_drain && (active_place == RETRY_PLACE_TAIL_READ || active_place == RETRY_PLACE_TAIL_CLOSED)) {
        busy_pending = true;
    }
    if (arm_stale_result) {
        arm_stale_result = false;
        evhost_beside_close(&rootswap_one.beside);
        rootswap_one.beside.report.result = EVHOST_IO;
    }
}

static void arm_for_drain(void) {
    const uint64_t synced = rawfile_synced_end(&rootswap_one.running.memory->host.file);
    if (!pushed_in_drain || synced <= rootswap_one.beside.reader.start || !root_rests(rootswap_one.running.memory)) return;
    if (active_place == RETRY_PLACE_TAIL_READ) arm_read_at_fault();
    if (active_place == RETRY_PLACE_TAIL_CLOSED) arm_close_beside();
    if (!fault_once) pushed_in_drain = false;
}

static rootswap_found watch_look(void *context, const rootswap_sight *sight, const root_config **config) {
    const rootplan_order order = {.number = order_number, .digest = order_digest};
    rootplan_sight seen;
    if (offer_pending) {
        seen = rootplan_sees(&plan, &order, sight->now_ms);
        if (seen == ROOTPLAN_TRIES_IT && rootplan_counts(&plan, sight->data)) {
            offer_pending = false;
            swap_kit.offered = true;
        }
    }
    return inner_port.look(context, sight, config);
}

static bool watch_begins(void *context, const rootswap_sight *sight, const rawfile_place *place) {
    rootanswer_place begun = {.offset = place->offset, .group = place->group, .crc = place->crc};
    const bool fail_here = fault_active && active_place == RETRY_PLACE_BEGINS;
    bool saved;
    held_count++;
    memcpy(begun.digest, order_digest, ROOTANSWER_HEX_BYTES);
    if (fail_here) {
        fault_fired = true;
        fx_data_room(ROOM_BEGINS);
        if (fault_once) fault_active = false;
    }
    saved = rootplan_begins(&plan, sight->data, &begun);
    if (fail_here) fx_data_room_back();
    return saved && inner_port.begins(context, sight, place);
}

static void arm_settled_fault(const rootswap_ended *how) {
    if (!fault_active || how->end != ROOTSWAP_SWITCHED) return;
    if (active_place == RETRY_PLACE_SETTLED_FULL) {
        fault_fired = true;
        data_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .no_space = true};
        simfs_watch_set(&fx_data_fs, &data_watch);
        if (fault_once) fault_active = false;
    } else if (active_place == RETRY_PLACE_SETTLED_LONG) {
        fault_fired = true;
        fx_data_room(fx_data_size("application") + ROOM_SETTLE_PAD);
        if (fault_once) fault_active = false;
    }
}

static rootplan_end plan_end_of(const rootswap_ended *how) {
    if (how->unblamed) return ROOTPLAN_UNBLAMED;
    if (how->end == ROOTSWAP_SWITCHED) return ROOTPLAN_SWITCHED;
    if (how->end == ROOTSWAP_AT_START) return ROOTPLAN_AT_START;
    return how->wanted ? ROOTPLAN_CAME_BACK : ROOTPLAN_REFUSED;
}

static bool watch_settled(void *context, const rootswap_sight *sight, const rootswap_ended *how) {
    rootplan_ended ended = {.end = plan_end_of(how), .digest = order_digest, .sentence = how->sentence};
    bool settled;
    arm_settled_fault(how);
    settled = rootplan_settles(&plan, sight->data, &ended);
    if (how->end != ROOTSWAP_SWITCHED || (!settled && active_place == RETRY_PLACE_SETTLED_LONG)) fx_data_room_back();
    return settled && inner_port.settled(context, sight, how);
}

static void arm_prepare_fault(void) {
    if (!fault_active) return;
    if (rootswap_one.step == ROOTSWAP_SEATING && active_place == RETRY_PLACE_CREDENTIALS) {
        fault_fired = true;
        secret_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_ALL, .fail_at = 1};
        simfs_watch_set(&fx_secret_fs, &secret_watch);
        if (fault_once) fault_active = false;
    } else if (rootswap_one.step == ROOTSWAP_BEGINNING && active_place == RETRY_PLACE_BESIDE_OPEN) {
        fault_fired = true;
        data_watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_ALL, .fail_at = 1, .name_len = sizeof "events.raw" - 1u};
        simfs_watch_set(&fx_data_fs, &data_watch);
        if (fault_once) fault_active = false;
    }
}

static void note_watch_hit(void) {
    if (data_watch.hit || secret_watch.hit) fault_fired = true;
}

static bool watch_wants_back(void *context, const rootswap_sight *sight) {
    note_watch_hit();
    if (rootswap_one.step == ROOTSWAP_FOLDING) arm_for_fold();
    if (rootswap_one.step == ROOTSWAP_DRAINING) arm_for_drain();
    arm_prepare_fault();
    note_watch_hit();
    return inner_port.wants_back(context, sight);
}

static void watch_ended(void *context, const rootswap_ended *how) {
    if (how->end == ROOTSWAP_AT_START && rootswap_one.running.memory->loop.hurry) hurries_at_rest = true;
    if (!how->unblamed && (how->end == ROOTSWAP_REFUSED || how->end == ROOTSWAP_AT_START)) {
        const rootplan_ended ended = {.end = how->end == ROOTSWAP_AT_START ? ROOTPLAN_AT_START : ROOTPLAN_REFUSED,
                                      .digest = order_digest, .sentence = how->sentence};
        rootplan_ends(&plan, &ended);
    }
    if (how->unblamed) offer_pending = true;
    inner_port.ended(context, how);
}

static void reset_state(retry_place place, bool once) {
    memset(&plan, 0, sizeof plan);
    memset(&data_watch, 0, sizeof data_watch);
    memset(&secret_watch, 0, sizeof secret_watch);
    active_place = place;
    fault_active = true;
    fault_once = once;
    fault_fired = false;
    offer_pending = false;
    order_number = 2;
    order_digest = DIG_TWO;
    draining_loop = NULL;
    busy_pending = false;
    pushed_in_drain = false;
    arm_stale_result = false;
    hurries_at_rest = false;
    held_count = 0;
}

static void attach_watch_port(void) {
    inner_port = rootswap_one.port;
    rootswap_one.port.look = watch_look;
    rootswap_one.port.begins = watch_begins;
    rootswap_one.port.settled = watch_settled;
    rootswap_one.port.wants_back = watch_wants_back;
    rootswap_one.port.ended = watch_ended;
}

static bool prepare_row_world(const place_row *row) {
    if (row->needs_credentials && !fx_write_credentials("ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\nACCESS_MODE=enforce\n")) {
        return false;
    }
    if (row->uses_signin) {
        fx_keep_keys(true);
        fx_requests = 1;
        fx_config.pace_selector = "desk.keys";
        fx_world.transport = (root_exchanger){.exchange = silent_exchange};
        fault_active = false;
    }
    return true;
}

static bool prepare_row_hooks(const place_row *row) {
    if (row->needs_tick) {
        const clock_tick tick = {.at_s = FX_WALL_SECONDS};
        const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
        if (evhost_push(&rootswap_one.running.memory->host, &input) != EVHOST_OK) return false;
    }
    if (row->needs_drain) {
        draining_loop = &rootswap_one.running.memory->loop;
        saved_driver_ops = draining_loop->drivers[0].ops;
        draining_loop->drivers[0].ops = &busy_once_ops;
        busy_pending = true;
    }
    return true;
}

static bool setup_place(const place_row *row, bool once) {
    const rootplan_order first = {.number = 1, .digest = DIG_ONE};
    ports_kfs_t data;
    uint64_t now_ms;
    root_fx_reset();
    data = simfs_port(&fx_data_fs);
    now_ms = fx_world.mono.ops->now_ms(fx_world.mono.ctx);
    reset_state(row->place, once);
    if (!prepare_row_world(row) || !swap_kit_starts() || swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    if (!prepare_row_hooks(row)) return false;
    attach_watch_port();
    rootplan_takes(&plan, ROOTPLAN_ORDERED, &first);
    rootplan_serves(&plan, now_ms);
    if (!rootplan_keep(&plan, &data)) return false;
    fx_lines_reset();
    fault_active = true;
    offer_pending = true;
    return true;
}

static void note_pause(void) {
    const bool pauses = rootswap_now(&rootswap_one) < rootswap_retry_of(&rootswap_one)->next_ms;
    if (pauses && rootswap_one.step != ROOTSWAP_ANSWERING && rootswap_one.running.memory->loop.hurry) hurries_at_rest = true;
}

static bool advance_until_done(uint32_t seconds, bool stop_on_waits, uint32_t ends_before) {
    for (uint32_t second = 0; second < seconds; second++) {
        if (stop_on_waits && plan.answer.state == ROOTANSWER_WAITS) break;
        if (swap_kit.ends > ends_before && swap_kit.end == ROOTSWAP_SWITCHED) break;
        if (swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
        note_pause();
        simclock_advance(&fx_clock, STEP_MS);
    }
    return true;
}

static bool is_normal_line(const fx_line *entry) {
    if (!entry->error && strstr(entry->text, "no alarms: the application has no plan for the watch") != NULL) return true;
    if (!entry->error && strcmp(entry->text, "ready") == 0) return true;
    if (!entry->error && strstr(entry->text, "exchanged; requests waited") != NULL) return true;
    return strstr(entry->text, "issuer") != NULL;
}

static uint32_t fault_line_count(void) {
    uint32_t total = 0;
    for (uint32_t line = 0; line < fx_line_count(); line++) {
        if (!is_normal_line(fx_line_at(line))) total++;
    }
    return total;
}

static void check_once_row(ctest_t *test, const place_row *row) {
    CHECK(test, setup_place(row, true) && advance_until_done(FIRST_WAIT_MS / STEP_MS + SOME_TURNS * 4u, true, 0));
    CHECK(test, fault_fired && swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
    CHECK(test, held_count <= HELD_MOST);
    CHECK_EQ_U64(test, fault_line_count(), row->once_lines);
    clear_fault_now();
}

static bool next_order_switches(void) {
    const uint32_t ends_before = swap_kit.ends;
    clear_fault_now();
    order_number = 3;
    order_digest = DIG_THREE;
    offer_pending = true;
    return advance_until_done(SOME_TURNS * 4u, false, ends_before) && swap_kit.ends > ends_before && swap_kit.end == ROOTSWAP_SWITCHED &&
           swap_kit_running() == 1;
}

static uint64_t lines_of(const place_row *row) {
    return row->place >= RETRY_PLACE_SETTLED_FULL ? fault_line_count() : fx_line_count();
}

static void check_always_row(ctest_t *test, const place_row *row) {
    CHECK(test, setup_place(row, false) && advance_until_done(FAR_MS / STEP_MS, true, 0));
    CHECK(test, fault_fired && plan.answer.state == ROOTANSWER_WAITS && plan.answer.sentence[0] != '\0');
    CHECK(test, !fx_data_has("application.try") && !hurries_at_rest && held_count <= HELD_MOST);
    CHECK_EQ_U64(test, lines_of(row), row->always_lines);
    CHECK(test, next_order_switches());
}

static void t_every_place_passes_when_it_fails_once(ctest_t *test) {
    for (size_t index = 0; index < RETRY_PLACE_COUNT; index++) check_once_row(test, &places[index]);
}

static void t_every_place_waits_when_it_fails_always(ctest_t *test) {
    for (size_t index = 0; index < RETRY_PLACE_COUNT; index++) check_always_row(test, &places[index]);
}

static void t_three_failures_across_places_end_in_waits(ctest_t *test) {
    CHECK(test, setup_place(&places[RETRY_PLACE_CREDENTIALS], true) && advance_until_done(SOME_TURNS, true, 0));
    clear_fault_now();
    simclock_advance(&fx_clock, FIRST_WAIT_MS);
    active_place = RETRY_PLACE_BESIDE_OPEN;
    fault_active = true;
    CHECK(test, advance_until_done(SOME_TURNS, true, 0));
    clear_fault_now();
    simclock_advance(&fx_clock, SECOND_WAIT_MS);
    active_place = RETRY_PLACE_BEGINS;
    fault_active = true;
    fault_once = false;
    CHECK(test, advance_until_done(SOME_TURNS, true, 0));
    CHECK(test, plan.answer.state == ROOTANSWER_WAITS && held_count <= HELD_MOST && fx_line_count() <= LINES_MOST);
    clear_fault_now();
}

static void t_a_stale_beside_result_is_not_retried(ctest_t *test) {
    CHECK(test, setup_place(&places[RETRY_PLACE_BESIDE_FOLD], true));
    fault_active = false;
    arm_stale_result = true;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.ends == 1 && swap_kit.end == ROOTSWAP_REFUSED && swap_kit_running() == 0);
    clear_fault_now();
}

static bool busy_forever(const void *self) {
    (void)self;
    return true;
}

static const drv_ops busy_forever_ops = {.take = retry_take, .idle_ms = retry_idle,
                                         .turn = retry_turn, .busy = busy_forever};

static bool pause_clears_try(retry_place place) {
    if (!setup_place(&places[place], true)) return false;
    for (uint32_t step = 0; step < SOME_TURNS && !fault_fired; step++) {
        if (swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
        simclock_advance(&fx_clock, STEP_MS);
    }
    if (swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    if (!fault_fired || fx_data_has("application.try")) return false;
    clear_fault_now();
    return true;
}

static void t_pause_removes_try_mark(ctest_t *test) {
    static const retry_place pause_places[] = {RETRY_PLACE_CREDENTIALS, RETRY_PLACE_BESIDE_OPEN, RETRY_PLACE_BESIDE_FOLD, RETRY_PLACE_SIGNIN,
                                               RETRY_PLACE_TAIL_READ};
    for (size_t index = 0; index < sizeof pause_places / sizeof pause_places[0]; index++) {
        CHECK(test, pause_clears_try(pause_places[index]));
    }
}

static void t_a_recovered_error_before_no_quiet_is_refused(ctest_t *test) {
    CHECK(test, setup_place(&places[RETRY_PLACE_BESIDE_FOLD], true));
    CHECK(test, advance_until_done(SOME_TURNS, true, 0) && fault_fired);
    clear_fault_now();
    saved_driver_ops = rootswap_one.running.memory->loop.drivers[0].ops;
    rootswap_one.running.memory->loop.drivers[0].ops = &busy_forever_ops;
    CHECK(test, advance_until_done(FAR_MS / STEP_MS, false, 0));
    CHECK(test, swap_kit.ends == 1 && swap_kit.end == ROOTSWAP_REFUSED && fx_said("no quiet moment for the new application"));
}

CTEST_SUITE("rootswap_retry",
            {"every_place_passes_when_it_fails_once", t_every_place_passes_when_it_fails_once},
            {"every_place_waits_when_it_fails_always", t_every_place_waits_when_it_fails_always},
            {"three_failures_across_places_end_in_waits", t_three_failures_across_places_end_in_waits},
            {"a_stale_beside_result_is_not_retried", t_a_stale_beside_result_is_not_retried},
            {"pause_removes_try_mark", t_pause_removes_try_mark},
            {"a_recovered_error_before_no_quiet_is_refused", t_a_recovered_error_before_no_quiet_is_refused})
