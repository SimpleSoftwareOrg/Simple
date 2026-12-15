#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum {
    MICROS = 1000000,
    DAY_SECONDS = 86400,
    HOUR_SECONDS = 3600,
    MINUTE_SECONDS = 60,
    TENS = 10,
    CLOCK_BYTES = 6,
    DAY_ROOM = 16
};

static const char digits[] = "0123456789";

void knowhow_ask_put_plain(rows *builder, core_str_t text) {
    rows_text_masked(builder, KNOWHOW_ASK_KEY_TEXT, text, ROWS_MASK_SPACE);
}

void knowhow_ask_fill_line(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_text(builder, KNOWHOW_ASK_KEY_TEXT, *text);
    rows_literal(builder, "\n");
}

void knowhow_ask_put_name(rows *builder, const house_roles_book *roles, uint32_t person) {
    core_str_t name = house_roles_name(roles, person);
    if (name.len > 0u) {
        knowhow_ask_put_plain(builder, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, person);
}

static void two_digits(char *out, uint32_t value) {
    out[0] = digits[(value / TENS) % TENS];
    out[1] = digits[value % TENS];
}

void knowhow_ask_put_time(rows *builder, int64_t time_us) {
    int64_t utc = time_us / MICROS;
    int64_t local = utc + eutime_offset_s(utc, KNOWHOW_ASK_UTC_OFFSET_S);
    int64_t within = ((local % DAY_SECONDS) + DAY_SECONDS) % DAY_SECONDS;
    uint32_t second = within & UINT32_MAX;
    char day[DAY_ROOM] = {0};
    char clock[CLOCK_BYTES] = {0};
    size_t day_bytes = eutime_day_to_text(eutime_local_day(utc, KNOWHOW_ASK_UTC_OFFSET_S), day, sizeof day);
    two_digits(clock, second / HOUR_SECONDS);
    clock[2] = ':';
    two_digits(clock + 3, (second % HOUR_SECONDS) / MINUTE_SECONDS);
    rows_text(builder, KNOWHOW_ASK_KEY_TEXT, (core_str_t){day, day_bytes});
    rows_literal(builder, " ");
    rows_text(builder, KNOWHOW_ASK_KEY_TEXT, (core_str_t){clock, CLOCK_BYTES - 1u});
}

void knowhow_ask_put_access(rows *builder, uint8_t access) {
    rows_literal(builder, access == KNOWHOW_ACCESS_OWNERS ? "owners only" : "staff");
}

const char *knowhow_ask_store_state(const knowhow_book *book, const knowhow_keep_version *version, int64_t now_us) {
    if (version->stored == KNOWHOW_KEEP_STORED) return "stored";
    if (version->starts == book->starts && now_us >= version->time_us && now_us - version->time_us <= KNOWHOW_ASK_WAIT_US) {
        return "being stored";
    }
    return "not stored";
}

bool knowhow_ask_split(const knowhow_keep_version *version, const unsigned char *bytes, uint32_t length,
                       knowhow_keep_parts *parts) {
    uint32_t place = 0;
    if (bytes == NULL || length != knowhow_keep_total(version->sizes)) return false;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        parts->parts[part] = (core_str_t){(const char *)bytes + place, version->sizes[part]};
        if (!knowhow_ask_text_holds(parts->parts[part], part == KNOWHOW_PART_BODY || part == KNOWHOW_PART_STEPS)) return false;
        place += version->sizes[part];
    }
    return true;
}
