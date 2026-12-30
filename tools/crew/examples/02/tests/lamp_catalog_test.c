#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "tools/crew/examples/02/lamp_catalog.h"
#include "tools/crew/examples/02/lamp_lock.h"

static evcat_validity turned(uint32_t lamp, uint32_t state) {
    lamp_turned event = {.lamp = lamp, .state = state};
    unsigned char payload[sizeof event];
    memcpy(payload, &event, sizeof event);
    return evcat_values(&lamp_turned_entry, payload, sizeof payload);
}

static void t_the_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&lamp_catalog, &report), EVCAT_OK);
}

static void t_the_lock_matches_the_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&lamp_catalog, lamp_lock, lamp_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_a_value_outside_its_range_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, turned(1, LAMP_OFF), EVCAT_VALID);
    CHECK_EQ_I64(test, turned(LAMP_COUNT, LAMP_ON), EVCAT_VALID);
    CHECK_EQ_I64(test, turned(0, LAMP_ON), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, turned(LAMP_COUNT + 1, LAMP_ON), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, turned(1, LAMP_UNKNOWN), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, turned(1, LAMP_ON + 1), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("lamp_catalog",
            {"the_layout_holds", t_the_layout_holds},
            {"the_lock_matches_the_catalog", t_the_lock_matches_the_catalog},
            {"a_value_outside_its_range_is_refused", t_a_value_outside_its_range_is_refused})
