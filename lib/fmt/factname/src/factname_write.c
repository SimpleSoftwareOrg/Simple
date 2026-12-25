#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/factname/src/factname_internal.h"

enum { DIGITS_MOST = 20 };

static void put_number(core_buf_t *into, uint64_t value, uint32_t base) {
    static const char letters[] = "0123456789abcdef";
    char digits[DIGITS_MOST];
    uint32_t count = 0;
    do {
        digits[count] = letters[value % base];
        value /= base;
        count++;
    } while (value > 0u);
    while (count > 0u) {
        count--;
        core_buf_put_char(into, digits[count]);
    }
}

static void put_part(core_buf_t *into, uint32_t part, uint64_t value) {
    core_buf_put_str(into, core_str_from_cstr(factname_rows[part].mark));
    put_number(into, value, factname_rows[part].base);
}

static void put_line(core_buf_t *into, const factname_values *values) {
    if (values->line == FACTNAME_CHANGE) {
        put_part(into, FACTNAME_LINE, values->part[FACTNAME_LINE]);
        return;
    }
    core_buf_put_str(into, core_str_from_cstr(values->line == FACTNAME_GOOD ? ".good" : ".latest"));
}

static bool write_parts(char text[FACTNAME_TEXT_BYTES], const factname_values *values, factname_part last) {
    core_buf_t into;
    if (!core_buf_init(&into, text, FACTNAME_TEXT_BYTES) || !factname_sound(values, last)) return false;
    for (uint32_t part = FACTNAME_CLUSTER; part <= (uint32_t)last; part++) {
        if (part == FACTNAME_LINE) {
            put_line(&into, values);
        } else {
            put_part(&into, part, values->part[part]);
        }
    }
    return true;
}

bool factname_event_write(char text[FACTNAME_TEXT_BYTES], const factname_event *event) {
    const factname_values values = factname_event_values(event);
    return write_parts(text, &values, FACTNAME_NUMBER);
}

bool factname_run_write(char text[FACTNAME_TEXT_BYTES], const factname_run *run) {
    const factname_values values = factname_run_values(run);
    return write_parts(text, &values, FACTNAME_BOOT);
}
