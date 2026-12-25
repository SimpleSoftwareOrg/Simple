#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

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

void knowhow_ask_put_time(rows *builder, int64_t time_us) {
    knowhow_columns_put_time(builder, KNOWHOW_ASK_KEY_TEXT, time_us);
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
