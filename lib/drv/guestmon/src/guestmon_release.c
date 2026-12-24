#include "lib/drv/guestmon/src/guestmon_internal.h"

typedef struct guestmon_chunk {
    core_str_t keys[GUESTMON_RELEASE_CHUNK];
    qmp_button buttons[GUESTMON_BUTTONS];
    size_t key_count;
    size_t button_count;
} guestmon_chunk;

static void guestmon_chunk_add(guestmon_chunk *chunk, uint16_t place, bool keep_space) {
    if (place < GUESTMON_KEY_CODE_MAX) {
        uint16_t code = (uint16_t)(place + 1u);
        if (keep_space && code == GUESTMON_KEY_SPACE) return;
        chunk->keys[chunk->key_count++] = core_str_from_cstr(guestmon_key_qcode(code));
        return;
    }
    uint8_t button = (uint8_t)(place - GUESTMON_KEY_CODE_MAX + GUESTMON_BTN_LEFT);
    if (guestmon_button_to_qmp(button, &chunk->buttons[chunk->button_count])) chunk->button_count++;
}

static size_t guestmon_release_step_away(guestmon *driver) {
    core_buf_t out;
    (void)core_buf_init(&out, driver->tx_buf, sizeof driver->tx_buf);
    driver->flight.moved_away = true;
    qmp_codec_rc status = qmp_cmd_abs_move(&out, guestmon_next_id(driver), GUESTMON_NEUTRAL_X, GUESTMON_NEUTRAL_Y);
    return status == QMP_CODEC_OK ? core_buf_len(&out) : 0u;
}

static size_t guestmon_release_encode(guestmon *driver) {
    if (!driver->flight.moved_away) return guestmon_release_step_away(driver);
    guestmon_chunk chunk = {.key_count = 0u, .button_count = 0u};
    core_buf_t out;
    uint16_t place = driver->flight.released;
    while (place < GUESTMON_RELEASE_TOTAL && chunk.key_count + chunk.button_count < GUESTMON_RELEASE_CHUNK) {
        guestmon_chunk_add(&chunk, place++, driver->flight.keep_space);
    }
    driver->flight.released = place;
    (void)core_buf_init(&out, driver->tx_buf, sizeof driver->tx_buf);
    qmp_codec_rc status = qmp_cmd_ups(&out, guestmon_next_id(driver), chunk.keys, chunk.key_count,
                                      chunk.buttons, chunk.button_count);
    return status == QMP_CODEC_OK ? core_buf_len(&out) : 0u;
}

size_t guestmon_release_begin(guestmon *driver, bool keep_space) {
    driver->flight.keep_space = keep_space;
    driver->flight.released = 0u;
    driver->flight.moved_away = false;
    driver->flight.send_at_ms = 0u;
    return guestmon_release_encode(driver);
}

bool guestmon_release_continue(guestmon *driver) {
    if (driver->flight.kind != GUESTMON_REQ_RELEASE || driver->flight.released >= GUESTMON_RELEASE_TOTAL) return false;
    uint64_t now_ms = driver->last_now_ms;
    size_t length = guestmon_release_encode(driver);
    if (length == 0u) return false;
    driver->tx_len = length;
    driver->tx_off = 0u;
    driver->flight.cmd_id = driver->next_cmd_id;
    driver->flight.send_at_ms = now_ms + GUESTMON_RELEASE_GAP_MS;
    driver->flight.deadline_ms = guestmon_deadline(now_ms, driver->timeout_ms);
    return true;
}
