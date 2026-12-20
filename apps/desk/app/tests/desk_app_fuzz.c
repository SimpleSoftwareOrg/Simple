#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/desk/app/desk_app.h"

static uint16_t desk_app_fuzz_u16(const uint8_t *data, size_t size, size_t offset) {
    uint16_t out = 0u;
    if (offset + 2u <= size) {
        memcpy(&out, data + offset, 2u);
    }
    return out;
}

static uint32_t desk_app_fuzz_u32(const uint8_t *data, size_t size, size_t offset) {
    uint32_t out = 0u;
    if (offset + 4u <= size) {
        memcpy(&out, data + offset, 4u);
    }
    return out;
}

static desk_app_queued desk_app_fuzz_queued;

static void desk_app_fuzz_invariants(uint16_t key_val, uint32_t pos, uint32_t dim) {
    uint16_t mapped = 0u;
    uint16_t scaled = 0u;
    if (desk_app_is_external_input(GUEST_INPUT_MOVE_WANTED) ||
        desk_app_is_external_input(GUEST_INPUT_CLICK_WANTED) ||
        desk_app_is_external_input(GUEST_INPUT_TYPE_WANTED) ||
        desk_app_is_external_input(GUEST_INPUT_KEY_WANTED)) {
        abort();
    }
    if (desk_app_map_key(key_val, &mapped) && (mapped == 0u || mapped > GUESTMON_KEY_CODE_MAX)) abort();
    if (desk_app_scale_coord(pos, dim, &scaled) && scaled > GUESTMON_AXIS_MAX) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint16_t kind = desk_app_fuzz_u16(data, size, 0u);
    desk_app_fuzz_invariants(desk_app_fuzz_u16(data, size, 2u),
                             desk_app_fuzz_u32(data, size, 4u),
                             desk_app_fuzz_u32(data, size, 8u));
    if (size > 12u) {
        size_t tail_len = size - 12u;
        uint32_t len32 = tail_len > DESK_APP_QUEUE_PAYLOAD_MAX ? DESK_APP_QUEUE_PAYLOAD_MAX : (uint32_t)tail_len;
        (void)desk_app_translate_bridge(kind, data + 12u, len32, &desk_app_fuzz_queued);
        (void)desk_app_secret_name_ok((core_str_t){(const char *)(data + 12u), len32});
    }
    return 0;
}
