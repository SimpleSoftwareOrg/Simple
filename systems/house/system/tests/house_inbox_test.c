#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/upload/catalog/upload_catalog.h"
#include "lib/rt/evinbox/evinbox.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/system/house_system.h"
#include "systems/house/system/tests/house_bench.h"

enum { MEDIA_EVENTS = 2, FINISHED_BYTES = UPLOAD_FINISHED_BYTES + UPLOAD_PARTS_MAX * UPLOAD_HASH_BYTES };

static house_bench bench;
static evwire_report report;
static _Alignas(8) unsigned char ring[HOUSE_INBOX_BYTES];
static _Alignas(8) unsigned char finished[FINISHED_BYTES];
static evinbox inbox;

static bool ready(void) {
    upload_finished largest = {.starts = 1, .conn = 7, .bytes = 1, .upload = 3, .outcome = 1, .parts = UPLOAD_PARTS_MAX, .type = 1};
    memset(ring, 0, sizeof ring);
    memset(finished, 0, sizeof finished);
    memcpy(finished, &largest, sizeof largest);
    house_bench_describe(&bench);
    if (house_bench_build(&bench, EVWIRE_STRICT, &report) != EVPLAN_OK) return false;
    return evinbox_init(&inbox, &bench.plan, HOUSE_BENCH_HOUSE, ring);
}

static evinbox_rc finish(void) {
    evinbox_entry entry = {.kind = CASES_UPLOAD_FINISHED, .len = sizeof finished, .payload = finished};
    return evinbox_push(&inbox, &entry);
}

static evinbox_rc tick(uint16_t kind) {
    clock_tick event = {.at_s = 1796983200, .asked_s = 1796983200};
    evinbox_entry entry = {.kind = kind, .len = sizeof event, .payload = (const unsigned char *)&event};
    return evinbox_push(&inbox, &entry);
}

static void t_both_ticks_fit_behind_the_two_largest_media_events(ctest_t *test) {
    CHECK(test, ready());
    for (uint32_t index = 0; index < MEDIA_EVENTS; index++) CHECK_EQ_I64(test, finish(), EVINBOX_OK);
    CHECK_EQ_I64(test, tick(KNOWHOW_CLOCK_TICK), EVINBOX_OK);
    CHECK_EQ_I64(test, tick(CASES_CLOCK_TICK), EVINBOX_OK);
    CHECK_EQ_U64(test, evinbox_count(&inbox), HOUSE_INBOX_INPUTS);
    CHECK_EQ_I64(test, finish(), EVINBOX_FULL);
    CHECK(test, evinbox_sound(&inbox));
}

static void t_the_ticks_still_fit_when_the_ring_has_turned(ctest_t *test) {
    CHECK(test, ready());
    for (uint32_t round = 0; round < 64u; round++) {
        for (uint32_t index = 0; index < MEDIA_EVENTS; index++) CHECK_EQ_I64(test, finish(), EVINBOX_OK);
        CHECK_EQ_I64(test, tick(round % 2u == 0u ? KNOWHOW_CLOCK_TICK : CASES_CLOCK_TICK), EVINBOX_OK);
        CHECK_EQ_I64(test, tick(round % 2u == 0u ? CASES_CLOCK_TICK : KNOWHOW_CLOCK_TICK), EVINBOX_OK);
        while (evinbox_count(&inbox) > 0u) evinbox_take(&inbox);
    }
    CHECK(test, evinbox_sound(&inbox));
}

static void t_a_full_inbox_lets_a_waiting_call_go_every_second_step(ctest_t *test) {
    CHECK(test, ready());
    for (uint32_t index = 0; index < MEDIA_EVENTS; index++) CHECK_EQ_I64(test, finish(), EVINBOX_OK);
    CHECK(test, evinbox_first(&inbox, true));
    evinbox_take(&inbox);
    CHECK(test, !evinbox_first(&inbox, true));
    evinbox_link_taken(&inbox);
    CHECK(test, evinbox_first(&inbox, true));
}

CTEST_SUITE("house_inbox", {"both_ticks_fit_behind_the_two_largest_media_events", t_both_ticks_fit_behind_the_two_largest_media_events},
            {"the_ticks_still_fit_when_the_ring_has_turned", t_the_ticks_still_fit_when_the_ring_has_turned},
            {"a_full_inbox_lets_a_waiting_call_go_every_second_step", t_a_full_inbox_lets_a_waiting_call_go_every_second_step})
