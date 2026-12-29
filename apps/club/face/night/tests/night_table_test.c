#include <stdbool.h>
#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

static night_kit_buf table_cal;
static night_kit_buf table_shifts;
static night_kit_buf table_out;

static void t_every_column_is_a_fact_of_the_open_class(ctest_t *test) {
    static const uint32_t shapes[7] = {1, 2, 3, 4, 5, 6, 7};
    CHECK(test, rows_table_sound(&night_table));
    CHECK(test, rows_table_told(&night_table));
    CHECK(test, rows_table_facts(&night_table));
    for (uint32_t index = 0; index < night_table.column_count; index++) {
        CHECK_EQ_U64(test, night_table.columns[index].class, ROWS_CLASS_OPEN);
        CHECK(test, (night_table.columns[index].kind == ROWS_COLUMN_STATE) == (night_table.columns[index].states != NULL));
    }
    for (uint32_t index = 0; index < 7; index++) CHECK(test, rows_table_ids(&night_table, shapes[index]));
}

static void table_fill_marked_cal(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("MARK_CAL_ROOT_ID"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, 20791);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ev-mark"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr("ShownTitle"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_START, 13371337);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_END, 24482448);
    rows_text_data(builder, CALENDAR_VIEW_KEY_STATE_WORDS, core_str_from_cstr("MARK_STATE_WORDS"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TEXTS, core_str_from_cstr("MARK_TEXTS"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, 0);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_TICKET);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("tk-mark"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_NAME, core_str_from_cstr("ShownTicket"));
    rows_cents_data(builder, CALENDAR_VIEW_KEY_PRICE, 987654);
}

static void table_fill_marked_shifts(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("sh-mark"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("ev-mark"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_TITLE, core_str_from_cstr("MARK_SHIFT_TITLE"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_DAY_WORDS, core_str_from_cstr("MARK_SHIFT_DAY"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_TIME_WORDS, core_str_from_cstr("MARK_SHIFT_TIME"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_POSITION, core_str_from_cstr("MARK_POSITION"));
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT_DAY, 20791);
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_START, 35593559);
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_END, 46604660);
    rows_text_data(builder, VIEW_SHIFTS_KEY_TO, core_str_from_cstr("MARK_SHIFT_TO"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, core_str_from_cstr("MARK_SHIFT_WORK"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_POSITION_NAME, core_str_from_cstr("ShownWork"));
}

static bool table_run_marked(void) {
    rows_reply cal_reply = {.fill = table_fill_marked_cal};
    rows_reply shift_reply = {.fill = table_fill_marked_shifts};
    rows_data cal_data;
    rows_data shift_data;
    if (!rows_collect(&cal_reply, table_cal.place, sizeof table_cal.place, &table_cal.bytes)) return false;
    if (!rows_collect(&shift_reply, table_shifts.place, sizeof table_shifts.place, &table_shifts.bytes)) return false;
    if (!night_kit_open_cal(&table_cal, &cal_data) || !night_kit_open_shifts(&table_shifts, &shift_data)) return false;
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .calendar_state = NIGHT_READ,
                     .shifts_state = NIGHT_READ, .one_night = false};
    return night_kit_run_join(&ask, &table_out) && night_kit_check_sound(&table_out);
}

static bool table_has_u64_le(const night_kit_buf *buf, uint64_t value) {
    unsigned char needle[8];
    for (uint32_t index = 0; index < 8; index++) {
        needle[index] = (unsigned char)((value >> (index * 8u)) & 0xFFu);
    }
    if (buf->bytes < sizeof needle) return false;
    for (uint32_t offset = 0; offset + sizeof needle <= buf->bytes; offset++) {
        if (memcmp(buf->place + offset, needle, sizeof needle) == 0) return true;
    }
    return false;
}

static void t_dropped_source_cells_are_nowhere_in_bytes(ctest_t *test) {
    static const char *const forbidden[9] = {
        "MARK_CAL_ROOT_ID", "MARK_STATE_WORDS", "MARK_TEXTS", "MARK_SHIFT_TITLE", "MARK_SHIFT_DAY",
        "MARK_SHIFT_TIME", "MARK_POSITION", "MARK_SHIFT_TO", "MARK_SHIFT_WORK"
    };
    static const uint64_t marks[4] = {13371337, 24482448, 35593559, 46604660};
    CHECK(test, table_run_marked());
    for (uint32_t index = 0; index < 9; index++) {
        CHECK(test, !night_kit_bytes_contain(&table_out, forbidden[index]));
    }
    for (uint32_t index = 0; index < 4; index++) {
        CHECK(test, !table_has_u64_le(&table_out, marks[index]));
    }
    CHECK(test, night_kit_bytes_contain(&table_out, "ShownTitle"));
    CHECK(test, night_kit_bytes_contain(&table_out, "ShownTicket") && table_has_u64_le(&table_out, 987654));
    CHECK(test, night_kit_bytes_contain(&table_out, "ShownWork"));
}

static void table_check_bytes(ctest_t *test, const char *said, const char *wanted) {
    size_t same = 0;
    while (said[same] != '\0' && said[same] == wanted[same]) same++;
    CHECK_EQ_STR(test, said + same, wanted + same);
}

static void t_tonight_keeps_every_byte(ctest_t *test) {
    static const char expected[] =
        "[{\"id\":\"night\",\"night_day\":\"2026-12-04\",\"events_count\":1,\"left_out_count\":0,\"next_title\":null,\"next_day\":null,"
        "\"next_other_year\":null,\"next_in_days_count\":null,\"to_next\":null,\"earlier_day\":null,\"later_day\":null,"
        "\"to_earlier\":null,\"to_later\":null,\"troubles\":[],\"lead\":[{\"id\":\"lead\",\"what\":\"event\",\"title\":\"Velvet\","
        "\"start_at\":\"2026-12-04T22:00\",\"end_at\":\"2026-12-05T06:00\",\"night_day\":\"2026-12-04\",\"other_year\":false,"
        "\"to_night\":\"night:2026-12-04\",\"from_before\":false,\"begun\":false,\"wait_hours_count\":10,\"wait_minutes_count\":0,"
        "\"my_state\":\"planned\",\"my_position\":\"barman\",\"my_position_number\":1,\"my_start_at\":\"2026-12-04T22:00\","
        "\"my_end_at\":\"2026-12-05T06:00\",\"more_count\":0,\"over_count\":0,\"wait_days_count\":null,\"cancelled_title\":null,"
        "\"my_event_title\":null,\"cancelled\":[]}],\"events\":[{\"id\":\"e1000000-0000-0000-0000-000000000001\","
        "\"title\":\"Velvet\",\"start_at\":\"2026-12-04T22:00\",\"end_at\":\"2026-12-05T06:00\",\"state\":\"open\",\"kind\":\"party\","
        "\"what\":\"coming\",\"first\":true,\"leads\":true,\"night_day\":\"2026-12-04\",\"other_year\":false,"
        "\"to_night\":\"night:2026-12-04\",\"series\":null,\"line_up\":null,\"line_up_more_count\":null,\"about\":null,"
        "\"dress\":null,\"tickets\":[],\"mine\":[{\"id\":\"e1000000-0000-0000-0000-000000000001.1.1\",\"position_name\":\"barman\","
        "\"position_number\":1,\"start_at\":\"2026-12-04T22:00\",\"end_at\":\"2026-12-05T06:00\",\"state\":\"planned\","
        "\"overlap\":false,\"leads\":true,\"overlap_title\":null,\"overlap_start_at\":null,\"overlap_end_at\":null}]}]}]";
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Velvet", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    rows_data cal_data;
    rows_data shift_data;
    night_kit_reset();
    (void)night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &table_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &table_shifts));
    CHECK(test, night_kit_open_cal(&table_cal, &cal_data) && night_kit_open_shifts(&table_shifts, &shift_data));
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .calendar_state = NIGHT_READ,
                     .shifts_state = NIGHT_READ,
                     .now_utc = night_kit_local("2026-12-04 12:00:00")};
    CHECK(test, night_kit_run_join(&ask, &table_out) && night_kit_check_sound(&table_out));
    table_check_bytes(test, night_kit_to_json(&table_out), expected);
}

CTEST_SUITE("night_table",
            {"every_column_is_a_fact_of_the_open_class", t_every_column_is_a_fact_of_the_open_class},
            {"dropped_source_cells_nowhere", t_dropped_source_cells_are_nowhere_in_bytes},
            {"tonight_keeps_every_byte", t_tonight_keeps_every_byte})
