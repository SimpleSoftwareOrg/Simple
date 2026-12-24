#include <stdint.h>
#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "ctest/ctest.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "lib/rt/evcat/evcat.h"

static bool desk_maps_check_scale_ok(uint32_t pos, uint32_t dim, uint16_t expected) {
    uint16_t scaled = 0u;
    return desk_app_scale_coord(pos, dim, &scaled) && scaled == expected;
}

static void t_desk_app_scale_coord_endpoints_and_bounds(ctest_t *test) {
    static const uint16_t valid[6][3] = {
        {0u, 1280u, 0u}, {1279u, 1280u, 32767u}, {799u, 800u, 32767u},
        {920u, 1280u, 23569u}, {660u, 800u, 27066u}, {0u, 1u, 0u},
    };
    static const uint32_t bad[3][2] = {{1280u, 1280u}, {0u, 0u}, {0u, 16385u}};
    uint16_t scaled = 0u;
    for (size_t idx = 0u; idx < 6u; idx++) {
        CHECK(test, desk_maps_check_scale_ok(valid[idx][0], valid[idx][1], valid[idx][2]));
    }
    for (size_t idx = 0u; idx < 3u; idx++) {
        CHECK(test, !desk_app_scale_coord(bad[idx][0], bad[idx][1], &scaled));
    }
    CHECK(test, !desk_app_scale_coord(0u, 1280u, NULL));
}

static const char *const desk_maps_expected_qcodes[GUEST_KEY_MAX + 1u] = {
    NULL,
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m",
    "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "minus", "equal", "bracket_left", "bracket_right", "backslash", "semicolon",
    "apostrophe", "grave_accent", "comma", "dot", "slash", "spc",
    "ret", "tab", "backspace", "esc", "delete",
    "up", "down", "left", "right",
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    "shift", "ctrl", "alt", NULL,
    "alt_r", "home",
};

static bool desk_maps_row_matches_qcode(uint16_t desk_key) {
    uint16_t mapped = 0u;
    const char *want = desk_maps_expected_qcodes[desk_key];
    const char *got;
    if (want == NULL) return !desk_app_map_key(desk_key, &mapped) && desk_app_key_map[desk_key] == 0u;
    if (!desk_app_map_key(desk_key, &mapped)) return false;
    got = guestmon_key_qcode(mapped);
    return got != NULL && strcmp(got, want) == 0;
}

static void t_desk_app_key_map_closed_and_divergent_codes(ctest_t *test) {
    uint16_t mapped = 0u;
    CHECK_EQ_U64(test, GUEST_KEY_MAX, 75u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_BACKSPACE], 52u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_ESCAPE], 51u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_SHIFT], 62u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_CTRL], 63u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_ALT], 64u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_ALT_RIGHT], 65u);
    for (uint16_t code = 0u; code <= GUEST_KEY_MAX; code++) {
        CHECK(test, desk_maps_row_matches_qcode(code));
    }
    CHECK(test, !desk_app_map_key(76u, &mapped));
    CHECK(test, !desk_app_map_key(GUEST_KEY_TAB, NULL));
}

static bool desk_maps_has_ref(const ev_kind_ref *refs, uint16_t count, uint16_t kind) {
    for (uint16_t idx = 0u; idx < count; idx++) {
        if (refs[idx].kind == kind) return true;
    }
    return false;
}

static void t_desk_app_driver_entries_are_bound_in_system(ctest_t *test) {
    guestmon_done done = {.request_num = 7u, .cmd_id = 3u};
    consolelock_locked locked = {.probe_num = 2u, .reason = CONSOLELOCK_REASON_HELD};
    unsigned char raw_done[16];
    unsigned char raw_locked[16];
    memcpy(raw_done, &done, sizeof done);
    memcpy(raw_locked, &locked, sizeof locked);
    CHECK_EQ_U64(test, GUEST_GUESTMON_DONE, 4142);
    CHECK_EQ_U64(test, GUEST_CONSOLELOCK_LOCKED, 4149);
    CHECK(test, desk_maps_has_ref(desk_system.inputs, desk_system.input_count, GUEST_GUESTMON_DONE));
    CHECK(test, desk_maps_has_ref(desk_system.outlets, desk_system.outlet_count, GUEST_GUESTMON_DONE));
    CHECK(test, desk_maps_has_ref(desk_system.inputs, desk_system.input_count, GUEST_CONSOLELOCK_LOCKED));
    CHECK(test, desk_maps_has_ref(desk_system.outlets, desk_system.outlet_count, GUEST_CONSOLELOCK_LOCKED));
    CHECK(test, guest_catalog.entries[42] == &guestmon_pointer_move_entry);
    CHECK(test, guest_catalog.entries[54] == &consolelock_unlocked_entry);
    CHECK_EQ_I64(test, evcat_layout(&guestmon_done_entry, raw_done, 4u), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&guestmon_done_entry, raw_done, 16u), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&consolelock_locked_entry, raw_locked, 16u), EVCAT_VALID);
    locked.reason = 9u;
    memcpy(raw_locked, &locked, sizeof locked);
    CHECK_EQ_I64(test, evcat_values(&consolelock_locked_entry, raw_locked, 16u), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("desk_maps",
            {"desk_app_scale_coord_endpoints_and_bounds", t_desk_app_scale_coord_endpoints_and_bounds},
            {"desk_app_key_map_closed_and_divergent_codes", t_desk_app_key_map_closed_and_divergent_codes},
            {"desk_app_driver_entries_are_bound_in_system", t_desk_app_driver_entries_are_bound_in_system})
