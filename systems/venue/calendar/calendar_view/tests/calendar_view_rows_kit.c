#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"

enum { KIT_JSON_BYTES = 262144, KIT_CLEAN_BYTES = 1024, KIT_HOUR = 3600, KIT_MINUTE = 60 };

static char kit_json[KIT_JSON_BYTES];
static char kit_clean[KIT_CLEAN_BYTES];

static int32_t kit_digit(char digit) {
    static const char digits[] = "0123456789";
    for (int32_t value = 0; value < 10; value++) {
        if (digits[value] == digit) return value;
    }
    return 0;
}

static int32_t kit_pair(const char *digits) {
    return kit_digit(digits[0]) * 10 + kit_digit(digits[1]);
}

int64_t calendar_view_kit_local(const char *text) {
    int32_t day = 0;
    int32_t second = kit_pair(text + 11) * KIT_HOUR + kit_pair(text + 14) * KIT_MINUTE + kit_pair(text + 17);
    if (!eutime_day_from_text((core_str_t){text, 10}, &day)) return 0;
    return eutime_local_to_utc(day, second, VENUE_CALENDAR_UTC_OFFSET_S);
}

static core_str_t kit_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool kit_rows_json(const rows_data *data, json_writer_t *writer) {
    face_words plain = {.base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S};
    rows_words words = {.place = kit_clean, .capacity = sizeof kit_clean, .shown = kit_shown, .context = &plain,
                        .broken = core_str_from_cstr("?"), .plain = face_words_plain};
    rows_place place = {0};
    bool written = true;
    json_w_begin_array(writer);
    while (written && rows_data_next(data, &place)) written = rows_data_write(data, place, &words, writer);
    json_w_end_array(writer);
    return written && json_w_ok(writer);
}

static bool kit_named(const rows_data *data) {
    rows_place unnamed;
    rows_place idless;
    return !rows_data_unnamed(data, &unnamed) && !rows_data_idless(data, &idless);
}

const char *calendar_view_kit_written(const calendar_view_kit_reply *reply, const rows_table *table) {
    rows_data data;
    json_writer_t writer;
    core_buf_t out;
    if (!rows_table_told(table) || !rows_data_open(&data, reply->place, reply->bytes, table)) return "not open";
    if (!kit_named(&data)) return "a cell without a name or a row without an id";
    if (!core_buf_init(&out, kit_json, sizeof kit_json) || !json_w_init(&writer, &out)) return "no writer";
    if (!kit_rows_json(&data, &writer)) return "not written";
    kit_json[core_buf_str(&out).len] = 0;
    return kit_json;
}

bool calendar_view_kit_holds(const char *json, const char *part) {
    return strstr(json, part) != NULL;
}
