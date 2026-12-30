#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "lib/drv/guestmon/src/guestmon_internal.h"

static const char *const guestmon_key_table[GUESTMON_KEY_CODE_MAX] = {
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m",
    "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "minus", "equal", "bracket_left", "bracket_right", "backslash", "semicolon",
    "apostrophe", "grave_accent", "comma", "dot", "slash", "spc",
    "ret", "tab", "esc", "backspace", "delete",
    "up", "down", "left", "right", "home", "end", "pgup", "pgdn",
    "shift", "ctrl", "alt", "alt_r",
};

static const uint32_t guestmon_backoff_table[GUESTMON_BACKOFF_STEPS] = {
    250u, 500u, 1000u, 2000u, 4000u, 8000u, 16000u, 30000u,
};

static const char guestmon_shot_ending[] = ".png";

enum {
    SHOT_DIGITS = sizeof(uint64_t) * CORE_HEX_SIGNS_OF_BYTE,
    SHOT_ENDING_AT = GUESTMON_SHOT_PREFIX_BYTES + SHOT_DIGITS,
    SHOT_ENDING_BYTES = sizeof guestmon_shot_ending - 1
};

_Static_assert(SHOT_ENDING_AT + SHOT_ENDING_BYTES == GUESTMON_SHOT_NAME_BYTES, "a shot is named by its number");

const char *guestmon_key_qcode(uint16_t key_code) {
    if (key_code == 0u || key_code > GUESTMON_KEY_CODE_MAX) {
        return NULL;
    }
    return guestmon_key_table[key_code - 1u];
}

bool guestmon_button_to_qmp(uint8_t button, qmp_button *out_button) {
    if (out_button == NULL) {
        return false;
    }
    if (button == GUESTMON_BTN_LEFT) {
        *out_button = QMP_BTN_LEFT;
        return true;
    }
    if (button == GUESTMON_BTN_MIDDLE) {
        *out_button = QMP_BTN_MIDDLE;
        return true;
    }
    if (button == GUESTMON_BTN_RIGHT) {
        *out_button = QMP_BTN_RIGHT;
        return true;
    }
    return false;
}

uint32_t guestmon_backoff_delay(uint32_t step) {
    if (step >= GUESTMON_BACKOFF_STEPS) {
        return guestmon_backoff_table[GUESTMON_BACKOFF_STEPS - 1u];
    }
    return guestmon_backoff_table[step];
}

void guestmon_sat_inc(uint64_t *counter) {
    if (*counter < UINT64_MAX) {
        (*counter)++;
    }
}

uint64_t guestmon_next_id(guestmon *driver) {
    driver->next_cmd_id++;
    if (driver->next_cmd_id == 0u) {
        driver->next_cmd_id = 1u;
    }
    return driver->next_cmd_id;
}

uint64_t guestmon_now_ms(guestmon *driver) {
    uint64_t reading = driver->config.mono.ops->now_ms(driver->config.mono.ctx);
    if (reading > driver->last_now_ms) {
        driver->last_now_ms = reading;
    }
    return driver->last_now_ms;
}

uint64_t guestmon_deadline(uint64_t now_ms, uint32_t span_ms) {
    if (span_ms > UINT64_MAX - now_ms) {
        return UINT64_MAX;
    }
    return now_ms + span_ms;
}

uint32_t guestmon_wait_left(uint64_t now_ms, uint64_t deadline_ms) {
    if (now_ms >= deadline_ms) {
        return 0u;
    }
    uint64_t left = deadline_ms - now_ms;
    if (left > UINT32_MAX) {
        return UINT32_MAX;
    }
    return left & UINT32_MAX;
}

bool guestmon_zero_bytes(const uint8_t *bytes, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (bytes[idx] != 0u) {
            return false;
        }
    }
    return true;
}

bool guestmon_valid_socket_path(core_str_t path) {
    if (path.ptr == NULL || path.len == 0u || path.len > QMP_SOCKET_PATH_MAX) {
        return false;
    }
    for (size_t idx = 0u; idx < path.len; idx++) {
        if (path.ptr[idx] == '\0') {
            return false;
        }
    }
    return true;
}

static bool guestmon_dir_byte_ok(unsigned char byte) {
    return !core_ascii_control(byte) && byte != '"' && byte != '\\';
}

bool guestmon_valid_shots_dir(core_str_t dir) {
    if (dir.ptr == NULL || dir.len == 0u || dir.len > GUESTMON_DIR_MAX) {
        return false;
    }
    if (dir.len > 1u && dir.ptr[dir.len - 1u] == '/') {
        return false;
    }
    for (size_t idx = 0u; idx < dir.len; idx++) {
        if (!guestmon_dir_byte_ok((unsigned char)dir.ptr[idx])) {
            return false;
        }
    }
    return true;
}

void guestmon_format_shot_name(uint64_t counter, char *out_name) {
    unsigned char number[sizeof counter];
    core_store_be64(number, counter);
    memcpy(out_name, "shot-", GUESTMON_SHOT_PREFIX_BYTES);
    core_hex_write(out_name + GUESTMON_SHOT_PREFIX_BYTES, number, sizeof number);
    memcpy(out_name + SHOT_ENDING_AT, guestmon_shot_ending, sizeof guestmon_shot_ending);
}

static bool guestmon_is_lower_hex(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

bool guestmon_is_shot_name(const char *name, size_t len) {
    if (len != GUESTMON_SHOT_NAME_BYTES || memcmp(name, "shot-", GUESTMON_SHOT_PREFIX_BYTES) != 0) {
        return false;
    }
    if (memcmp(name + SHOT_ENDING_AT, guestmon_shot_ending, SHOT_ENDING_BYTES) != 0) {
        return false;
    }
    for (size_t idx = GUESTMON_SHOT_PREFIX_BYTES; idx < SHOT_ENDING_AT; idx++) {
        if (!guestmon_is_lower_hex((unsigned char)name[idx])) {
            return false;
        }
    }
    return true;
}

bool guestmon_build_shot_path(const guestmon *driver, const char *shot_name, char *out_path, size_t *out_len) {
    size_t pos = driver->shots_dir_len;
    if (pos == 0u || pos > GUESTMON_DIR_MAX) {
        return false;
    }
    memcpy(out_path, driver->shots_dir, pos);
    if (out_path[pos - 1u] != '/') {
        out_path[pos] = '/';
        pos++;
    }
    memcpy(out_path + pos, shot_name, GUESTMON_SHOT_NAME_BYTES);
    pos += GUESTMON_SHOT_NAME_BYTES;
    out_path[pos] = '\0';
    *out_len = pos;
    return true;
}
