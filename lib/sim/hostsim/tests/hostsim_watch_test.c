#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootwatch/rootwatch.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/sim/hostsim/tests/j1.h"
#include "lib/sim/hostsim/tests/times_kit.h"

enum { MINUTES = 5, MINUTE_MS = 60000, MORE_MS = 2000, THREE = 3, FILLED = 0xA5, WRITES_EVERY_TURN_US = 4000000 };

static uint32_t looks;
static uint32_t pieces;
static uint32_t to_say;
static uint32_t length_said;
static bool state_seen;
static bool known_seen;
static int64_t time_seen;
static core_str_t program_seen;
static bool room_was_empty;
static bool room_is_one;

static bool all_are(const unsigned char *room, unsigned char wanted) {
    for (uint32_t place = 0; place < ROOT_WATCH_ROOM_BYTES; place++) {
        if (room[place] != wanted) return false;
    }
    return true;
}

static void count_piece(void *room, const evhost *host, int64_t now_us) {
    if (pieces == 0) {
        room_was_empty = all_are(room, 0);
        memset(room, FILLED, ROOT_WATCH_ROOM_BYTES);
    }
    if (evhost_is_open(host) && now_us > 0) pieces++;
}

static bool say_some(root_watch_look *look) {
    static const char HOST[] = "sign-in.example.com";
    const signin_issuer issuer = {.host_bytes = sizeof HOST - 1u};
    looks++;
    state_seen = look->state != NULL;
    room_is_one = all_are(look->room, FILLED);
    known_seen = look->sums_known;
    time_seen = look->now_us;
    program_seen = look->program;
    if (to_say == 0 || look->capacity < sizeof issuer + sizeof HOST) return false;
    to_say--;
    memcpy(look->payload, &issuer, sizeof issuer);
    memcpy(look->payload + sizeof issuer, HOST, sizeof HOST - 1u);
    look->length = length_said > 0 ? length_said : (uint32_t)(sizeof issuer + sizeof HOST - 1u);
    look->kind = J1_ISSUER;
    return true;
}

static root_watch_plan plan = {.selector = "signin.keys", .state_bytes = sizeof(signin_store), .piece = count_piece, .next = say_some};

static bool prepared(bool times) {
    if (!j1_init() || !times_kit_ready(&j1_sim)) return false;
    j1_root.request_times = times;
    j1_root.watch = &plan;
    plan.state_bytes = sizeof(signin_store);
    looks = 0;
    pieces = 0;
    to_say = 0;
    length_said = 0;
    state_seen = false;
    known_seen = false;
    room_was_empty = false;
    room_is_one = false;
    memset(j1_sim.memory.watch.room, FILLED, sizeof j1_sim.memory.watch.room);
    return true;
}

static bool ready(bool times) {
    return prepared(times) && hostsim_start(&j1_sim) == HOSTSIM_RUNNING && hostsim_settle(&j1_sim) == HOSTSIM_RUNNING;
}

static bool ended(void) { return hostsim_stop(&j1_sim) == ROOT_EXIT_OK && times_kit_end(); }

static bool run(uint32_t millis) { return hostsim_run_for(&j1_sim, millis) == HOSTSIM_RUNNING && hostsim_settle(&j1_sim) == HOSTSIM_RUNNING; }

static uint32_t kept_after_saying(uint32_t count, uint32_t length) {
    if (!ready(true) || !run(MINUTE_MS)) return UINT32_MAX;
    looks = 0;
    to_say = count;
    length_said = length;
    if (!run(MINUTE_MS + MORE_MS) || !ended()) return UINT32_MAX;
    return j1_kinds_in_file(J1_FRONT, J1_ISSUER);
}

static void check_what_was_seen(ctest_t *test) {
    CHECK(test, looks >= MINUTES - 1u && looks <= MINUTES + 1u);
    CHECK(test, pieces > looks);
    CHECK(test, state_seen && known_seen);
    CHECK(test, time_seen > 0);
}

static void t_the_application_is_asked_once_a_minute(ctest_t *test) {
    const bool ran = ready(true) && run(MINUTES * MINUTE_MS);
    CHECK(test, ran);
    check_what_was_seen(test);
    CHECK(test, core_str_eq(program_seen, core_str_from_cstr("0123456789ab")));
    CHECK(test, ended());
}

static bool began_empty(uint32_t for_ms) {
    return ready(true) && run(for_ms) && room_was_empty && looks > 0 && room_is_one;
}

static void t_a_write_of_the_times_takes_no_look_away(ctest_t *test) {
    CHECK(test, ready(true));
    times_kit_micros_a_look = WRITES_EVERY_TURN_US;
    CHECK(test, run(MINUTE_MS));
    looks = 0;
    CHECK(test, run(MINUTES * MINUTE_MS));
    CHECK(test, j1_sim.memory.times.times.store.writes > MINUTES);
    CHECK(test, looks >= MINUTES - 1u && known_seen);
    CHECK(test, ended());
}

static bool as_new(const root_watch *watch) {
    return watch->plan == &plan && watch->looked_ms == 0 && !watch->again && !watch->blind && !drv_inlet_holding(&watch->inlet);
}

static void t_a_new_application_finds_the_room_empty(ctest_t *test) {
    const root_crew crew = {.world = &j1_sim.world, .memory = &j1_sim.memory, .program = "hostsim"};
    root_watch *watch = &j1_sim.memory.watch;
    CHECK(test, began_empty(2 * MINUTE_MS));
    CHECK(test, all_are(watch->room, FILLED) && watch->looked_ms > 0);
    watch->again = watch->blind = true;
    root_watch_begin(&crew, &plan);
    CHECK(test, all_are(watch->room, 0));
    CHECK(test, as_new(watch));
    CHECK(test, ended());
}

static void t_the_room_is_empty_at_a_start_and_lasts(ctest_t *test) {
    CHECK(test, began_empty(2 * MINUTE_MS));
    CHECK(test, ended());
    CHECK(test, began_empty(2 * MINUTE_MS));
    CHECK(test, ended());
}

static void t_a_plan_that_needs_more_room_does_not_start(ctest_t *test) {
    plan.room_bytes = ROOT_WATCH_ROOM_BYTES + 1u;
    CHECK(test, !ready(true));
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, "the watch needs more room than this program has for it: signin.keys"), 1);
    plan.room_bytes = ROOT_WATCH_ROOM_BYTES;
    CHECK(test, times_kit_end());
    CHECK(test, ready(true) && ended());
}

static bool refused(const char *selector, uint32_t state_bytes) {
    bool stood = !prepared(true);
    plan.selector = selector;
    plan.state_bytes = state_bytes;
    stood = stood || hostsim_start(&j1_sim) == HOSTSIM_RUNNING;
    plan.selector = "signin.keys";
    return !stood && hostsim_said(&j1_sim, "the front system has no state of this name and size for the watch: signin.") == 1 && times_kit_end();
}

static void t_a_plan_whose_state_is_not_there_does_not_start(ctest_t *test) {
    CHECK(test, refused("signin.nobody", sizeof(signin_store)));
    CHECK(test, refused("signin.keys", sizeof(signin_store) - 1u));
}

static void t_a_program_without_a_plan_says_so(ctest_t *test) {
    CHECK(test, prepared(true));
    j1_root.watch = NULL;
    CHECK_EQ_I64(test, hostsim_start(&j1_sim), HOSTSIM_RUNNING);
    CHECK(test, run(2 * MINUTE_MS));
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, "no alarms: the application has no plan for the watch"), 1);
    CHECK_EQ_U64(test, looks, 0);
    CHECK(test, ended());
}

static void t_a_day_that_cannot_be_read_is_said_once(ctest_t *test) {
    static const char SAID[] = "the request times of a day cannot be read, until then only full tables raise an alarm: times-2027-01-14.rows";
    CHECK(test, prepared(true) && times_kit_unreadable("times-2027-01-14.rows"));
    CHECK_EQ_I64(test, hostsim_start(&j1_sim), HOSTSIM_RUNNING);
    CHECK(test, run(MINUTES * MINUTE_MS));
    CHECK(test, looks > 1 && !known_seen);
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, SAID), 1);
    CHECK(test, ended());
}

static void t_every_event_of_one_look_is_kept_at_once(ctest_t *test) {
    const uint32_t before = kept_after_saying(0, 0);
    CHECK(test, before < UINT32_MAX);
    CHECK_EQ_U64(test, kept_after_saying(THREE, 0), before + THREE);
    CHECK(test, looks >= THREE + 1u);
    CHECK_EQ_U64(test, to_say, 0);
}

static void t_too_long_an_event_is_not_told(ctest_t *test) {
    const uint32_t before = kept_after_saying(0, 0);
    CHECK(test, before < UINT32_MAX);
    CHECK_EQ_U64(test, kept_after_saying(1, ROOT_WATCH_BYTES + 1u), before);
    CHECK_EQ_U64(test, to_say, 0);
}

static void t_nobody_is_asked_without_times_or_without_the_state(ctest_t *test) {
    CHECK(test, ready(false) && run(2 * MINUTE_MS));
    CHECK_EQ_U64(test, looks, 0);
    CHECK_EQ_U64(test, pieces, 0);
    CHECK(test, ended());
    CHECK(test, ready(true));
    plan.state_bytes = 1;
    looks = 0;
    CHECK(test, run(2 * MINUTE_MS));
    CHECK_EQ_U64(test, looks, 0);
    CHECK(test, ended());
}

static void t_nobody_is_asked_while_the_disk_is_short_of_space(ctest_t *test) {
    CHECK(test, ready(true));
    hostsim_room(&j1_sim, j1_sim.memory.push_mark - 1u);
    CHECK(test, run(MINUTE_MS));
    looks = 0;
    CHECK(test, run(2 * MINUTE_MS));
    CHECK_EQ_U64(test, looks, 0);
    hostsim_room_back(&j1_sim);
    CHECK(test, run(2 * MINUTE_MS));
    CHECK(test, looks > 0);
    CHECK(test, ended());
}

CTEST_SUITE("hostsim_watch",
            {"the_application_is_asked_once_a_minute", t_the_application_is_asked_once_a_minute},
            {"the_room_is_empty_at_a_start_and_lasts", t_the_room_is_empty_at_a_start_and_lasts},
            {"a_plan_that_needs_more_room_does_not_start", t_a_plan_that_needs_more_room_does_not_start},
            {"a_plan_whose_state_is_not_there_does_not_start", t_a_plan_whose_state_is_not_there_does_not_start},
            {"a_program_without_a_plan_says_so", t_a_program_without_a_plan_says_so},
            {"a_day_that_cannot_be_read_is_said_once", t_a_day_that_cannot_be_read_is_said_once},
            {"a_write_of_the_times_takes_no_look_away", t_a_write_of_the_times_takes_no_look_away},
            {"a_new_application_finds_the_room_empty", t_a_new_application_finds_the_room_empty},
            {"every_event_of_one_look_is_kept_at_once", t_every_event_of_one_look_is_kept_at_once},
            {"too_long_an_event_is_not_told", t_too_long_an_event_is_not_told},
            {"nobody_is_asked_without_times_or_without_the_state", t_nobody_is_asked_without_times_or_without_the_state},
            {"nobody_is_asked_while_the_disk_is_short_of_space", t_nobody_is_asked_while_the_disk_is_short_of_space})
