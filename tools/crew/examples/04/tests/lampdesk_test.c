#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "tools/crew/examples/02/lamp_catalog.h"
#include "tools/crew/examples/03/lampbook.h"
#include "tools/crew/examples/04/lampdesk.h"

static evtest_kit kit;
static lampbook_state book;
static _Alignas(8) unsigned char area[4096];
static _Alignas(8) unsigned char journal[8192];
static const ev_instance instances[] = {{.module = &lampbook_module, .state = &book, .state_bytes = sizeof book}, {.module = &lampdesk_module}};
static const ev_subsystem subsystem = {.name = "lamp", .catalog = &lamp_catalog, .instances = instances, .instance_count = 2};

static bool open_kit(void) {
    evtest_config config = {.system_name = "example", .subsystem = &subsystem, .module = "lamp.desk", .area = area, .area_bytes = sizeof area};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static bool turn(uint32_t lamp, uint32_t state) {
    lamp_turned turned = {.lamp = lamp, .state = state};
    evtest_event event = {.kind = LAMP_TURNED, .len = sizeof turned, .payload = &turned, .time_us = 1000};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

static bool is_answered(uint64_t lamp, uint64_t state) {
    lamp_asked asked = {.ticket = 41, .lamp = lamp};
    lamp_told told = {.ticket = 41, .lamp = lamp, .state = state};
    evtest_event event = {.kind = LAMP_ASKED, .len = sizeof asked, .payload = &asked, .time_us = 2000};
    evtest_expect expected = {.kind = LAMP_TOLD, .len = sizeof told, .payload = &told};
    return evtest_kit_deliver(&kit, &event) == EVTEST_OK && evtest_only_output(&kit.bench, &expected);
}

static void t_the_answer_is_the_state_of_that_lamp(ctest_t *test) {
    CHECK(test, open_kit() && turn(1, LAMP_ON) && turn(8, LAMP_OFF));
    CHECK(test, is_answered(1, LAMP_ON));
    CHECK(test, is_answered(8, LAMP_OFF));
}

static void t_a_question_that_nobody_can_answer_gets_an_answer(ctest_t *test) {
    CHECK(test, open_kit() && turn(1, LAMP_ON));
    CHECK(test, is_answered(2, LAMP_UNKNOWN));
    CHECK(test, is_answered(0, LAMP_UNKNOWN));
    CHECK(test, is_answered(9, LAMP_UNKNOWN));
    CHECK(test, is_answered(UINT64_MAX, LAMP_UNKNOWN));
}

CTEST_SUITE("lampdesk",
            {"the_answer_is_the_state_of_that_lamp", t_the_answer_is_the_state_of_that_lamp},
            {"a_question_that_nobody_can_answer_gets_an_answer", t_a_question_that_nobody_can_answer_gets_an_answer})
