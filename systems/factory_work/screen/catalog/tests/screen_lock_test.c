#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/catalog/screen_lock.h"

static unsigned char room[SCREEN_PRESSED_BYTES + 1];

static evcat_validity pressed_values(uint8_t button) {
    screen_pressed pressed = {.conn = 5, .button = button};
    memcpy(room, &pressed, sizeof pressed);
    return evcat_values(&screen_pressed_entry, room, SCREEN_PRESSED_BYTES);
}

static void t_screen_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&factory_screen_catalog, &report), EVCAT_OK);
}

static void t_screen_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&factory_screen_catalog, factory_screen_lock, factory_screen_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_pressed_values_hold(ctest_t *test) {
    screen_pressed pressed = {.conn = 5, .button = SCREEN_BUTTON_ADD};
    CHECK_EQ_I64(test, pressed_values(SCREEN_BUTTON_ADD), EVCAT_VALID);
    CHECK_EQ_I64(test, pressed_values(0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pressed_values(2), EVCAT_OUT_OF_RANGE);
    pressed.reserved[6] = 1;
    memcpy(room, &pressed, sizeof pressed);
    CHECK_EQ_I64(test, evcat_layout(&screen_pressed_entry, room, SCREEN_PRESSED_BYTES), EVCAT_NOT_ZERO);
    pressed.reserved[6] = 0;
    memcpy(room, &pressed, sizeof pressed);
    CHECK_EQ_I64(test, evcat_layout(&screen_pressed_entry, room, SCREEN_PRESSED_BYTES), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&screen_pressed_entry, room, SCREEN_PRESSED_BYTES + 1), EVCAT_LONG);
}

CTEST_SUITE("factory_screen_lock",
            {"screen_catalog_layout_holds", t_screen_catalog_layout_holds},
            {"screen_lock_matches_catalog", t_screen_lock_matches_catalog},
            {"pressed_values_hold", t_pressed_values_hold})
