#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "tools/crew/examples/03/lampbook.h"

static evtest_kit kit;
static lampbook_state book;
static _Alignas(8) unsigned char area[4096];
static _Alignas(8) unsigned char journal[8192];
static const ev_instance instances[] = {{.module = &lampbook_module, .state = &book, .state_bytes = sizeof book}};
static const ev_subsystem subsystem = {.name = "lamp", .catalog = &lamp_catalog, .instances = instances, .instance_count = 1};

static bool open_kit(void) {
    evtest_config config = {.system_name = "example", .subsystem = &subsystem, .module = "lamp.book", .area = area, .area_bytes = sizeof area};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_rc turn(uint32_t lamp, uint32_t state, bool stored) {
    lamp_turned turned = {.lamp = lamp, .state = state};
    evtest_event event = {.kind = LAMP_TURNED, .len = sizeof turned, .payload = &turned, .time_us = 1000, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

static bool lights_are(const lamp_lights *expected) {
    uint32_t bytes = 0;
    const lamp_lights *lights = evtest_state(&kit.bench, "lamp.lights", &bytes);
    return lights != NULL && bytes == sizeof *expected && memcmp(lights, expected, sizeof *expected) == 0;
}

static void t_the_last_turn_of_each_lamp_stays(ctest_t *test) {
    const lamp_lights expected = {.state = {LAMP_OFF, 0, 0, 0, 0, 0, 0, LAMP_ON}, .turns = 3};
    CHECK(test, open_kit());
    CHECK_EQ_I64(test, turn(1, LAMP_ON, false), EVTEST_OK);
    CHECK_EQ_I64(test, turn(8, LAMP_ON, false), EVTEST_OK);
    CHECK_EQ_I64(test, turn(1, LAMP_OFF, false), EVTEST_OK);
    CHECK(test, lights_are(&expected));
}

static void t_a_stored_lamp_outside_the_house_changes_nothing(ctest_t *test) {
    const lamp_lights empty = {.turns = 0};
    CHECK(test, open_kit());
    CHECK_EQ_I64(test, turn(9, LAMP_ON, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, turn(9, LAMP_ON, true), EVTEST_OK);
    CHECK_EQ_I64(test, turn(0, LAMP_ON, true), EVTEST_OK);
    CHECK_EQ_I64(test, turn(UINT32_MAX, LAMP_ON, true), EVTEST_OK);
    CHECK(test, lights_are(&empty));
}

static void t_a_stored_state_nobody_knows_changes_nothing(ctest_t *test) {
    const lamp_lights empty = {.turns = 0};
    CHECK(test, open_kit());
    CHECK_EQ_I64(test, turn(1, LAMP_UNKNOWN, true), EVTEST_OK);
    CHECK_EQ_I64(test, turn(1, 77, true), EVTEST_OK);
    CHECK(test, lights_are(&empty));
}

static void t_the_log_read_again_gives_the_same_state(ctest_t *test) {
    const lamp_lights expected = {.state = {0, LAMP_ON}, .turns = 1};
    CHECK(test, open_kit());
    CHECK_EQ_I64(test, turn(2, LAMP_ON, false), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK(test, lights_are(&expected));
}

CTEST_SUITE("lampbook",
            {"the_last_turn_of_each_lamp_stays", t_the_last_turn_of_each_lamp_stays},
            {"a_stored_lamp_outside_the_house_changes_nothing", t_a_stored_lamp_outside_the_house_changes_nothing},
            {"a_stored_state_nobody_knows_changes_nothing", t_a_stored_state_nobody_knows_changes_nothing},
            {"the_log_read_again_gives_the_same_state", t_the_log_read_again_gives_the_same_state})
