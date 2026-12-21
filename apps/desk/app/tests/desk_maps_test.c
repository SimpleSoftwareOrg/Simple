#include <stdint.h>
#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "ctest/ctest.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"

static desk_app_shim maps_shim;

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
    CHECK_EQ_U64(test, GUEST_KEY_MAX, 73u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_BACKSPACE], 52u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_ESCAPE], 51u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_SHIFT], 62u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_CTRL], 63u);
    CHECK_EQ_U64(test, desk_app_key_map[GUEST_KEY_ALT], 64u);
    for (uint16_t code = 0u; code <= GUEST_KEY_MAX; code++) {
        CHECK(test, desk_maps_row_matches_qcode(code));
    }
    CHECK(test, !desk_app_map_key(74u, &mapped));
    CHECK(test, !desk_app_map_key(GUEST_KEY_TAB, NULL));
}

static void t_desk_app_shim_validates_and_drains_driver_events(ctest_t *test) {
    evhost *host;
    guestmon_done done = {.request_num = 7u, .cmd_id = 3u};
    consolelock_locked locked = {.probe_num = 2u, .reason = CONSOLELOCK_REASON_HELD};
    evhost_input input = {.system = 0u, .kind = DESK_APP_SHIM_DONE, .len = sizeof done, .payload = &done};
    evhost_input bad = {.system = 0u, .kind = DESK_APP_SHIM_DONE, .len = 4u, .payload = &done};
    evinbox_entry entry = {0};
    CHECK(test, desk_app_shim_init(&maps_shim));
    host = desk_app_shim_host(&maps_shim);
    CHECK(test, host != NULL);
    CHECK_EQ_I64(test, evhost_push(host, &bad), EVHOST_INVALID);
    CHECK_EQ_I64(test, evhost_push(host, &input), EVHOST_OK);
    input.kind = DESK_APP_SHIM_CL_LOCKED;
    input.len = sizeof locked;
    input.payload = &locked;
    CHECK_EQ_I64(test, evhost_push(host, &input), EVHOST_OK);
    CHECK(test, desk_app_shim_pop(&maps_shim, &entry));
    CHECK_EQ_U64(test, entry.kind, DESK_APP_SHIM_DONE);
    desk_app_shim_clear(&maps_shim);
    CHECK(test, desk_app_shim_pop(&maps_shim, &entry));
    CHECK_EQ_U64(test, entry.kind, DESK_APP_SHIM_CL_LOCKED);
    desk_app_shim_clear(&maps_shim);
    CHECK(test, !desk_app_shim_pop(&maps_shim, &entry));
}

CTEST_SUITE("desk_maps",
            {"desk_app_scale_coord_endpoints_and_bounds", t_desk_app_scale_coord_endpoints_and_bounds},
            {"desk_app_key_map_closed_and_divergent_codes", t_desk_app_key_map_closed_and_divergent_codes},
            {"desk_app_shim_validates_and_drains_driver_events", t_desk_app_shim_validates_and_drains_driver_events})
