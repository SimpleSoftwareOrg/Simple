#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/form_kit.h"
#include "apps/club/clubd/tests/kit.h"
#include "apps/club/clubd/watch/clubd_watch.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/times_kit.h"

enum { TRIAL_MS = 600000, TRIAL_LOOK_US = 40000 };

extern const rootapp_export simple_application;

static rootapp seated;
static clubd_watch_rooms linked_rooms;
static clubd_watch_rooms filed_rooms;
static root_config changed;
static root_watch_plan larger;

static bool prepared(const root_config *config) {
    hostsim_config given = {.root = config};
    if (!club_disk_ready(&given) || !hostsim_init(&clubd_kit_sim, &given)) return false;
    return times_kit_ready(&clubd_kit_sim) && hostsim_serve_keys(&clubd_kit_sim) == 1;
}

static bool counted_by(const root_config *config, clubd_watch_rooms *rooms) {
    if (!prepared(config) || hostsim_start(&clubd_kit_sim) != HOSTSIM_RUNNING || !clubd_kit_quiet()) return false;
    times_kit_micros_a_look = TRIAL_LOOK_US;
    if (hostsim_run_for(&clubd_kit_sim, TRIAL_MS) != HOSTSIM_RUNNING) return false;
    memcpy(rooms, clubd_kit_sim.memory.watch.room, sizeof *rooms);
    return true;
}

static const watchbook_row *alarm(void) {
    uint32_t bytes = 0;
    const watchbook_state *book = hostsim_state(&clubd_kit_sim, CLUB_FRONT, "notify.watch", &bytes);
    return bytes == sizeof *book ? watchbook_find(book, NOTIFY_WATCH_TURN, (core_str_t){NULL, 0}) : NULL;
}

static void check_rings(ctest_t *test, const root_config *config, clubd_watch_rooms *rooms) {
    CHECK(test, counted_by(config, rooms));
    CHECK(test, alarm() != NULL);
    CHECK(test, rooms->counted_us > 0 && rooms->group_count > 0);
    CHECK(test, clubd_kit_stopped() && times_kit_end());
}

static void check_same_rooms(ctest_t *test) {
    CHECK_EQ_U64(test, filed_rooms.count, linked_rooms.count);
    CHECK_EQ_U64(test, filed_rooms.group_count, linked_rooms.group_count);
    CHECK(test, memcmp(filed_rooms.used, linked_rooms.used, sizeof linked_rooms.used) == 0);
    CHECK(test, memcmp(filed_rooms.places, linked_rooms.places, sizeof linked_rooms.places) == 0);
    CHECK(test, memcmp(filed_rooms.names, linked_rooms.names, sizeof linked_rooms.names) == 0);
}

static void t_the_linked_form_rings_alone(ctest_t *test) { check_rings(test, &clubd_root_config, &linked_rooms); }

static void t_the_form_of_a_file_rings_alone(ctest_t *test) {
    CHECK_EQ_STR(test, form_kit_seat(&seated, &simple_application), "ready");
    check_rings(test, &seated.config, &filed_rooms);
}

static void t_both_forms_count_and_ring_the_same_in_both_orders(ctest_t *test) {
    CHECK_EQ_STR(test, form_kit_seat(&seated, &simple_application), "ready");
    check_rings(test, &clubd_root_config, &linked_rooms);
    check_rings(test, &seated.config, &filed_rooms);
    check_same_rooms(test);
    check_rings(test, &seated.config, &filed_rooms);
    check_rings(test, &clubd_root_config, &linked_rooms);
    check_same_rooms(test);
}

static void check_refused(ctest_t *test, const root_config *config) {
    changed = *config;
    larger = *config->watch;
    larger.room_bytes = ROOT_WATCH_ROOM_BYTES + 1u;
    changed.watch = &larger;
    CHECK(test, prepared(&changed));
    CHECK(test, hostsim_start(&clubd_kit_sim) != HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "the watch needs more room than this program has for it: notify.watch"), 1);
    CHECK(test, times_kit_end());
}

static void t_too_small_a_room_is_refused_in_both_forms(ctest_t *test) {
    check_refused(test, &clubd_root_config);
    CHECK_EQ_STR(test, form_kit_seat(&seated, &simple_application), "ready");
    check_refused(test, &seated.config);
}

CTEST_SUITE("watchform", {"the_linked_form_rings_alone", t_the_linked_form_rings_alone},
            {"the_form_of_a_file_rings_alone", t_the_form_of_a_file_rings_alone},
            {"both_forms_count_and_ring_the_same_in_both_orders", t_both_forms_count_and_ring_the_same_in_both_orders},
            {"too_small_a_room_is_refused_in_both_forms", t_too_small_a_room_is_refused_in_both_forms})
