#include <string.h>

#include "apps/desk/maps/desk_maps.h"

const uint16_t desk_app_key_map[GUEST_KEY_MAX + 1u] = {
    0u,
    GUESTMON_KEY_A, GUESTMON_KEY_B, GUESTMON_KEY_C, GUESTMON_KEY_D, GUESTMON_KEY_E,
    GUESTMON_KEY_F, GUESTMON_KEY_G, GUESTMON_KEY_H, GUESTMON_KEY_I, GUESTMON_KEY_J,
    GUESTMON_KEY_K, GUESTMON_KEY_L, GUESTMON_KEY_M, GUESTMON_KEY_N, GUESTMON_KEY_O,
    GUESTMON_KEY_P, GUESTMON_KEY_Q, GUESTMON_KEY_R, GUESTMON_KEY_S, GUESTMON_KEY_T,
    GUESTMON_KEY_U, GUESTMON_KEY_V, GUESTMON_KEY_W, GUESTMON_KEY_X, GUESTMON_KEY_Y,
    GUESTMON_KEY_Z,
    GUESTMON_KEY_0, GUESTMON_KEY_1, GUESTMON_KEY_2, GUESTMON_KEY_3, GUESTMON_KEY_4,
    GUESTMON_KEY_5, GUESTMON_KEY_6, GUESTMON_KEY_7, GUESTMON_KEY_8, GUESTMON_KEY_9,
    GUESTMON_KEY_MINUS, GUESTMON_KEY_EQUAL, GUESTMON_KEY_LBRACKET, GUESTMON_KEY_RBRACKET,
    GUESTMON_KEY_BACKSLASH, GUESTMON_KEY_SEMICOLON, GUESTMON_KEY_APOSTROPHE, GUESTMON_KEY_GRAVE,
    GUESTMON_KEY_COMMA, GUESTMON_KEY_PERIOD, GUESTMON_KEY_SLASH, GUESTMON_KEY_SPACE,
    GUESTMON_KEY_ENTER, GUESTMON_KEY_TAB, GUESTMON_KEY_BACKSPACE, GUESTMON_KEY_ESCAPE,
    GUESTMON_KEY_DELETE,
    GUESTMON_KEY_UP, GUESTMON_KEY_DOWN, GUESTMON_KEY_LEFT, GUESTMON_KEY_RIGHT,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    GUESTMON_KEY_SHIFT, GUESTMON_KEY_CTRL, GUESTMON_KEY_ALT, 0u,
    GUESTMON_KEY_ALT_RIGHT, GUESTMON_KEY_HOME,
};

static bool desk_app_secret_byte_ok(unsigned char byte) {
    if (byte >= 'A' && byte <= 'Z') return true;
    if (byte >= 'a' && byte <= 'z') return true;
    return (byte >= '0' && byte <= '9') || byte == '_' || byte == '-' || byte == '.';
}

bool desk_app_secret_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len == 0u || name.len > DESK_APP_SECRET_NAME_MAX) {
        return false;
    }
    for (size_t idx = 0u; idx < name.len; idx++) {
        if (!desk_app_secret_byte_ok((unsigned char)name.ptr[idx])) {
            return false;
        }
    }
    return true;
}

bool desk_app_scale_coord(uint32_t pos, uint32_t dim, uint16_t *out_scaled) {
    uint64_t scaled = 0u;
    uint16_t narrowed = 0u;
    if (out_scaled == NULL || dim == 0u || dim > GUEST_FRAME_DIM_MAX || pos >= dim) {
        return false;
    }
    if (dim > 1u) {
        scaled = ((uint64_t)pos * (uint64_t)GUESTMON_AXIS_MAX) / (uint64_t)(dim - 1u);
    }
    if (scaled > GUESTMON_AXIS_MAX) {
        return false;
    }
    memcpy(&narrowed, &scaled, sizeof narrowed);
    *out_scaled = narrowed;
    return true;
}

bool desk_app_map_key(uint16_t desk_key, uint16_t *out_driver_key) {
    uint16_t mapped;
    if (out_driver_key == NULL || desk_key == 0u || desk_key > GUEST_KEY_MAX) {
        return false;
    }
    mapped = desk_app_key_map[desk_key];
    if (mapped == 0u) {
        return false;
    }
    *out_driver_key = mapped;
    return true;
}
