#include <stdbool.h>
#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

typedef struct night_expected_col {
    uint16_t shape;
    uint8_t kind;
    uint8_t rank;
    uint8_t class;
    uint8_t reserved[3];
    const char *name;
    const char *label;
} night_expected_col;

static const night_expected_col expected_cols[47] = {
    {1, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {1, ROWS_COLUMN_DAY, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "night", "Night"},
    {1, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "day_words", "Day"},
    {1, ROWS_COLUMN_NUMBER, ROWS_RANK_WIDE, ROWS_CLASS_OPEN, {0}, "count", "Events"},
    {1, ROWS_COLUMN_LINK, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "earlier", "Night before"},
    {1, ROWS_COLUMN_LINK, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "later", "Night after"},
    {1, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "earlier_words", "Night before"},
    {1, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "later_words", "Night after"},
    {2, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "No event"},
    {3, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {3, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "Note"},
    {4, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {4, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "title", "Event"},
    {4, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "time_words", "Time"},
    {14, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "title", "Event"},
    {14, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "time_words", "Time"},
    {15, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "Line-up"},
    {4, ROWS_COLUMN_LINK, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "to", "Open"},
    {12, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {12, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "text", "Your work"},
    {5, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {5, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "title", "Event"},
    {5, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "time_words", "Time"},
    {16, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "title", "Event"},
    {16, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "time_words", "Time"},
    {17, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "label", "Label"},
    {17, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "About"},
    {18, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "Line-up"},
    {19, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "About"},
    {5, ROWS_COLUMN_LINK, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "to", "Open"},
    {6, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {6, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "name", "Ticket"},
    {6, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "price_words", "Price"},
    {7, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "Note"},
    {8, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "text", "Status"},
    {9, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {9, ROWS_COLUMN_WORDS, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "text", "Your work"},
    {10, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "Note"},
    {11, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {11, ROWS_COLUMN_LINK, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "to", "Open"},
    {13, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {20, ROWS_COLUMN_IDENTITY, ROWS_RANK_THING, ROWS_CLASS_OPEN, {0}, "id", "Number"},
    {20, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "when", "When"},
    {20, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "title", "Event"},
    {20, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "opens", "Opens"},
    {20, ROWS_COLUMN_LINK, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "to", "Open"},
    {21, ROWS_COLUMN_WORDS, ROWS_RANK_ALWAYS, ROWS_CLASS_OPEN, {0}, "text", "About"},
};

static night_kit_buf table_cal;
static night_kit_buf table_shifts;
static night_kit_buf table_out;

static bool table_col_matches(const rows_field *actual, const night_expected_col *expected) {
    if (actual->shape != expected->shape || actual->kind != expected->kind) return false;
    if (actual->rank != expected->rank || actual->class != expected->class) return false;
    return strcmp(actual->name, expected->name) == 0 && strcmp(actual->label, expected->label) == 0;
}

static bool table_has_all_ids(void) {
    static const uint32_t shapes[8] = {1, 3, 4, 5, 6, 9, 11, 12};
    for (uint32_t index = 0; index < 8; index++) {
        if (!rows_table_ids(&night_table, shapes[index])) return false;
    }
    return true;
}

static void t_table_is_sound_told_and_matches_literals(ctest_t *test) {
    CHECK(test, rows_table_sound(&night_table));
    CHECK(test, rows_table_told(&night_table));
    CHECK_EQ_U64(test, night_table.column_count, 47);
    CHECK_EQ_U64(test, night_table.list_count, 20);
    for (uint32_t index = 0; index < 47; index++) {
        CHECK(test, table_col_matches(&night_table.columns[index], &expected_cols[index]));
    }
    CHECK(test, table_has_all_ids());
}

static void table_fill_marked_cal(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("MARK_CAL_ROOT_ID"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, 20791);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ev-mark"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr("ShownTitle"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_START, 13371337);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_END, 24482448);
    rows_text_data(builder, CALENDAR_VIEW_KEY_KIND, core_str_from_cstr("MARK_KIND"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_SERIES, core_str_from_cstr("MARK_SERIES"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr("MARK_STATE"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, 0);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_TICKET);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("tk-mark"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_NAME, core_str_from_cstr("ShownTicket"));
    rows_cents_data(builder, CALENDAR_VIEW_KEY_PRICE, 987654);
    rows_text_data(builder, CALENDAR_VIEW_KEY_PRICE_WORDS, core_str_from_cstr("ShownPrice"));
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
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT, 20791);
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_START, 35593559);
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_END, 46604660);
    rows_text_data(builder, VIEW_SHIFTS_KEY_STATE, core_str_from_cstr("MARK_SHIFT_STATE"));
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_OVERLAP, 57715771);
    rows_text_data(builder, VIEW_SHIFTS_KEY_TO, core_str_from_cstr("MARK_SHIFT_TO"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, core_str_from_cstr("ShownWork"));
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
    static const char *const forbidden[11] = {
        "MARK_CAL_ROOT_ID", "MARK_KIND", "MARK_SERIES", "MARK_STATE",
        "MARK_SHIFT_TITLE", "MARK_SHIFT_DAY", "MARK_SHIFT_TIME",
        "MARK_POSITION", "MARK_SHIFT_STATE", "MARK_SHIFT_TO", "987654"
    };
    static const uint64_t marks[6] = {987654, 13371337, 24482448, 35593559, 46604660, 57715771};
    CHECK(test, table_run_marked());
    for (uint32_t index = 0; index < 11; index++) {
        CHECK(test, !night_kit_bytes_contain(&table_out, forbidden[index]));
    }
    for (uint32_t index = 0; index < 6; index++) {
        CHECK(test, !table_has_u64_le(&table_out, marks[index]));
    }
    CHECK(test, night_kit_bytes_contain(&table_out, "ShownTitle"));
    CHECK(test, night_kit_bytes_contain(&table_out, "ShownTicket") && night_kit_bytes_contain(&table_out, "ShownPrice"));
    CHECK(test, night_kit_bytes_contain(&table_out, "ShownWork"));
}

static void table_check_bytes(ctest_t *test, const char *said, const char *wanted) {
    size_t same = 0;
    while (said[same] != '\0' && said[same] == wanted[same]) same++;
    CHECK_EQ_STR(test, said + same, wanted + same);
}

static void t_tonight_keeps_every_byte(ctest_t *test) {
    static const char expected[] =
        "[{\"id\":\"night\",\"night\":20791,\"day_words\":\"Today, Fri 4 Dec\",\"count\":1,"
        "\"earlier\":\"night:2026-12-03\",\"later\":\"night:2026-12-05\","
        "\"earlier_words\":\"Thu 3 Dec\",\"later_words\":\"Sat 5 Dec\","
        "\"calm\":[],\"troubles\":[],\"before\":[],"
        "\"events\":[{\"id\":\"e1000000-0000-0000-0000-000000000001\","
        "\"to\":\"event:e1000000-0000-0000-0000-000000000001\","
        "\"head\":[],\"facts\":[],\"miss\":[],\"about\":[],\"tickets\":[],\"notes\":[],\"state_rows\":[],"
        "\"mine\":[],\"mine_notes\":[]}],"
        "\"ways\":[{\"id\":\"night\",\"to\":\"night:2026-12-04\"}],"
        "\"lead\":[{\"id\":\"lead\",\"open_rows\":[{\"id\":\"open\",\"to\":\"night:2026-12-04\","
        "\"when\":\"Friday 4 December, 22:00 to 06:00\",\"title\":\"Velvet\",\"opens\":\"Opens in 10 h\"}],"
        "\"lines\":[{\"text\":\"You: barman, 22:00 to 06:00.\"}]}]}]";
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
                     .shifts_state = NIGHT_READ, .has_lead_now = true,
                     .lead_now_utc = night_kit_local("2026-12-04 12:00:00")};
    CHECK(test, night_kit_run_join(&ask, &table_out) && night_kit_check_sound(&table_out));
    table_check_bytes(test, night_kit_to_json(&table_out), expected);
}

CTEST_SUITE("night_table",
            {"table_sound_told_and_literals", t_table_is_sound_told_and_matches_literals},
            {"dropped_source_cells_nowhere", t_dropped_source_cells_are_nowhere_in_bytes},
            {"tonight_keeps_every_byte", t_tonight_keeps_every_byte})
