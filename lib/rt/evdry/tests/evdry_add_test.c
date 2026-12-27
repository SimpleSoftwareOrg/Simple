#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdry/evdry.h"
#include "lib/rt/evdry/tests/evdry_demo.h"
#include "lib/rt/evdry/tests/evdry_kit.h"

typedef evdry_rc (*add_way)(evdry *dry, const rawfile_record *record);

static evdry_kit_room add_room;
static evdry_report add_report;
static rawfile_record add_record;
static unsigned char add_before[EVDRY_KIT_VIEW_BYTES];
static unsigned char add_bytes[256];

static bool add_open(void) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    return evdry_kit_open_copy(&add_room, &opts, &add_report) == EVDRY_OK;
}

static bool make_ask(uint64_t seq) {
    evdry_demo_ask ask = {.request = 5, .amount = 100};
    evdry_kit_event spec = {.system = 1, .head = {.len = sizeof ask, .kind = EVDRY_DEMO_DESK_ASK, .seq = seq, .time_us = 100}, .payload = &ask};
    uint32_t len = evdry_kit_seal_event(add_bytes, sizeof add_bytes, &spec);
    return len > 0 && evdry_kit_parse(add_bytes, len, &add_record);
}

static bool make_added(uint16_t from) {
    evdry_demo_added added = {.request = 5, .total = 7};
    rawfile_origin origin = {.system = 2, .seq = 9, .offset = 64};
    evdry_kit_event spec = {.system = 1, .origin = &origin, .payload = &added,
                            .head = {.len = sizeof added, .kind = EVDRY_DEMO_FOREIGN_ADDED, .seq = 1, .time_us = 100}};
    uint32_t len = evdry_kit_seal_event(add_bytes, sizeof add_bytes, &spec);
    bool good = len > 0 && evdry_kit_parse(add_bytes, len, &add_record);
    add_record.origin.system = from;
    return good;
}

static bool state_moved(void) {
    return memcmp(add_before, evdry_kit_true(&add_room), sizeof add_before) != 0;
}

static void t_a_skipped_record_moves_the_number_only(ctest_t *test) {
    CHECK(test, add_open() && make_ask(1));
    memcpy(add_before, evdry_kit_true(&add_room), sizeof add_before);
    CHECK_EQ_I64(test, evdry_skip(&add_room.dry, &add_record), EVDRY_OK);
    CHECK_EQ_U64(test, evdry_next_seq(&add_room.dry), 2);
    CHECK(test, !state_moved());
    CHECK_EQ_I64(test, evdry_skip(&add_room.dry, &add_record), EVDRY_SEQUENCE);
    CHECK_EQ_U64(test, evdry_next_seq(&add_room.dry), 2);
    CHECK(test, make_ask(2));
    CHECK_EQ_I64(test, evdry_take(&add_room.dry, &add_record), EVDRY_OK);
    evdry_kit_close(&add_room);
}

static void t_an_added_record_moves_the_state_only(ctest_t *test) {
    CHECK(test, add_open() && make_ask(77));
    memcpy(add_before, evdry_kit_true(&add_room), sizeof add_before);
    CHECK_EQ_I64(test, evdry_add(&add_room.dry, &add_record), EVDRY_OK);
    CHECK_EQ_U64(test, evdry_next_seq(&add_room.dry), 1);
    CHECK(test, state_moved());
    memcpy(add_before, evdry_kit_true(&add_room), sizeof add_before);
    CHECK_EQ_I64(test, evdry_clear(&add_room.dry), EVDRY_OK);
    CHECK(test, make_ask(1));
    CHECK_EQ_I64(test, evdry_take(&add_room.dry, &add_record), EVDRY_OK);
    CHECK(test, !state_moved());
    evdry_kit_close(&add_room);
}

static void check_both_refuse(ctest_t *test, add_way way) {
    CHECK(test, add_open() && make_ask(1));
    memcpy(add_before, evdry_kit_true(&add_room), sizeof add_before);
    CHECK_EQ_I64(test, way(NULL, &add_record), EVDRY_ARG);
    CHECK_EQ_I64(test, way(&add_room.dry, NULL), EVDRY_ARG);
    add_record.system = 2;
    CHECK_EQ_I64(test, way(&add_room.dry, &add_record), EVDRY_SYSTEM);
    add_record.system = 1;
    add_record.type = RAWFILE_COMMIT;
    CHECK_EQ_I64(test, way(&add_room.dry, &add_record), EVDRY_RECORD_TYPE);
    CHECK(test, make_added(0));
    CHECK_EQ_I64(test, way(&add_room.dry, &add_record), EVDRY_ARG);
    CHECK(test, make_added(1));
    CHECK_EQ_I64(test, way(&add_room.dry, &add_record), EVDRY_ARG);
    CHECK_EQ_U64(test, evdry_next_seq(&add_room.dry), 1);
    CHECK(test, !state_moved());
    evdry_kit_close(&add_room);
    CHECK_EQ_I64(test, way(&add_room.dry, &add_record), EVDRY_ARG);
}

static void t_both_refuse_what_is_no_record_of_the_system(ctest_t *test) {
    check_both_refuse(test, evdry_skip);
    check_both_refuse(test, evdry_add);
}

static void t_an_added_record_must_fit_its_kind(ctest_t *test) {
    CHECK(test, add_open() && make_ask(1));
    memcpy(add_before, evdry_kit_true(&add_room), sizeof add_before);
    add_record.head.kind = EV_SCOPE_KINDS + 99;
    CHECK_EQ_I64(test, evdry_add(&add_room.dry, &add_record), EVDRY_UNKNOWN_KIND);
    add_record.head.kind = EVDRY_DEMO_DESK_ASK;
    add_record.head.len = 1;
    CHECK_EQ_I64(test, evdry_add(&add_room.dry, &add_record), EVDRY_INVALID);
    CHECK(test, !state_moved());
    evdry_kit_close(&add_room);
}

CTEST_SUITE("evdry_add", {"a_skipped_record_moves_the_number_only", t_a_skipped_record_moves_the_number_only},
            {"an_added_record_moves_the_state_only", t_an_added_record_moves_the_state_only},
            {"both_refuse_what_is_no_record_of_the_system", t_both_refuse_what_is_no_record_of_the_system},
            {"an_added_record_must_fit_its_kind", t_an_added_record_must_fit_its_kind})
