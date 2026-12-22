#include "apps/factory/root/tests/ui_tap.h"

#include <string.h>

void ui_tap_open(ui_tap *tap, uint32_t client) {
    tap->client = client;
    tap->len = 0;
}

static bool take(hostsim_unix *twin, ui_tap *tap) {
    const hostsim_unix_client *client = hostsim_unix_client_of(twin, tap->client);
    uint32_t held = client == NULL ? 0 : client->answer_len;
    if (client == NULL || held > UI_TAP_BYTES - tap->len) return false;
    memcpy(tap->bytes + tap->len, client->answer, held);
    tap->len += held;
    return hostsim_unix_client_drain(twin, tap->client, held) == held;
}

bool ui_tap_run(const ui_tap_world *world, ui_tap *taps, uint32_t count, uint64_t millis) {
    for (uint64_t passed = 0; passed < millis; passed += UI_TAP_STEP_MS) {
        if (hostsim_run_for(world->host, UI_TAP_STEP_MS) != HOSTSIM_RUNNING) return false;
        for (uint32_t index = 0; index < count; index++) {
            if (!take(world->twin, &taps[index])) return false;
        }
    }
    return true;
}

core_str_t ui_tap_text(const ui_tap *tap) {
    return (core_str_t){.ptr = tap->bytes, .len = tap->len};
}

bool ui_tap_follows(const ui_tap *tap, const char *const *parts, uint32_t count) {
    core_str_t rest = ui_tap_text(tap);
    for (uint32_t index = 0; index < count; index++) {
        core_str_t part = core_str_from_cstr(parts[index]);
        size_t place = core_str_find(rest, part);
        if (place == CORE_NPOS) return false;
        rest.ptr += place + part.len;
        rest.len -= place + part.len;
    }
    return true;
}
