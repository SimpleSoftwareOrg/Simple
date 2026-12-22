#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

enum { KEYSERVE_HEX_BASE = 16 };

static const char KEYSERVE_HEX[] = "0123456789abcdef";

void keyserve_hex(const uint8_t *bytes, size_t count, char *out) {
    for (size_t index = 0; index < count; index++) {
        out[index * 2u] = KEYSERVE_HEX[bytes[index] / KEYSERVE_HEX_BASE];
        out[index * 2u + 1u] = KEYSERVE_HEX[bytes[index] % KEYSERVE_HEX_BASE];
    }
}

void keyserve_say(const keyserve *driver, uint32_t number, bool error, const char *what) {
    const keyserve_sink *sink = &driver->config.sink;
    const keybook_rule *rule = keyserve_rule(driver, number);
    char storage[KEYSERVE_LINE_BYTES];
    core_buf_t line;
    if (sink->say == NULL || !core_buf_init(&line, storage, sizeof storage)) return;
    core_buf_put_str(&line, core_str_from_cstr("keyserve: "));
    if (rule != NULL) {
        core_buf_put_str(&line, core_str_from_cstr(rule->name));
        core_buf_put_str(&line, core_str_from_cstr(": "));
    }
    core_buf_put_str(&line, core_str_from_cstr(what));
    sink->say(sink->context, error, core_buf_str(&line));
}
