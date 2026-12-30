#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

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
