#include "apps/club/face/system/system_card.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/io/reqtime/row/timerow.h"

enum { CARD_BYTES = 65488, CARD_JSON = 65536, CARD_WORDS = 512, FIRST_DAY = 20810, NOW_S = 1798000000, DAY_S = 86400 };

typedef void (*card_fill)(rows *builder, const system_card_facts *facts);

typedef struct card_ask {
    card_fill fill;
    const system_card_facts *facts;
} card_ask;

static unsigned char card_out[CARD_BYTES];
static char card_json[CARD_JSON];
static char card_words[CARD_WORDS];
static system_card_facts facts;
static watchbook_state book;

static void fill(rows *builder, const void *subject) {
    const card_ask *ask = subject;
    ask->fill(builder, ask->facts);
}

static core_str_t shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool write_rows(const rows_data *data) {
    const rows_words words = {.place = card_words, .capacity = sizeof card_words, .shown = shown, .broken = core_str_from_cstr("?")};
    rows_place place = {0};
    core_buf_t out;
    json_writer_t writer;
    memset(card_json, 0, sizeof card_json);
    if (!core_buf_init(&out, card_json, sizeof card_json - 1u) || !json_w_init(&writer, &out)) return false;
    json_w_begin_array(&writer);
    while (rows_data_next(data, &place)) (void)rows_data_write(data, place, &words, &writer);
    json_w_end_array(&writer);
    return json_w_ok(&writer);
}

static const char *run(card_fill filled, const rows_table *table) {
    const card_ask ask = {.fill = filled, .facts = &facts};
    const rows_reply reply = {.fill = fill, .subject = &ask};
    uint32_t bytes = 0;
    rows_data data;
    rows_place found;
    if (!rows_collect(&reply, card_out, sizeof card_out, &bytes)) return "not collected";
    if (!rows_data_open(&data, card_out, bytes, table)) return "not open";
    if (rows_data_unnamed(&data, &found)) return "a cell has no name";
    if (rows_data_idless(&data, &found)) return "a row has no number of its own";
    return write_rows(&data) ? card_json : "not written";
}

static bool says(const char *text, const char *wanted) { return strstr(text, wanted) != NULL; }

static void start(void) {
    memset(&facts, 0, sizeof facts);
    memset(&book, 0, sizeof book);
    facts.alarms = &book;
    facts.away_ms = facts.away_most_ms = facts.unread_day = SYSTEM_CARD_NOT_KNOWN;
    facts.typical_us = facts.most_us = SYSTEM_CARD_NOT_KNOWN;
    facts.file_bytes = facts.grown_bytes = SYSTEM_CARD_NOT_KNOWN;
    for (int32_t index = 0; index < SYSTEM_CARD_DAYS; index++) {
        facts.days[index] = (system_card_day){.day = FIRST_DAY + index, .count = SYSTEM_CARD_NOT_KNOWN, .most_us = SYSTEM_CARD_NOT_KNOWN,
                                              .grown_bytes = SYSTEM_CARD_NOT_KNOWN};
    }
    for (uint32_t index = 0; index < SYSTEM_CARD_SERVICES; index++) facts.services[index].silent_s = SYSTEM_CARD_NOT_KNOWN;
}

static void t_the_tables_are_sound(ctest_t *test) {
    const rows_table *const tables[] = {&system_card_now_table,  &system_card_requests_table, &system_card_slowest_table,
                                        &system_card_outside_table, &system_card_room_table, &system_card_tables_table};
    for (size_t index = 0; index < sizeof tables / sizeof tables[0]; index++) {
        CHECK(test, rows_table_sound(tables[index]));
        CHECK(test, rows_table_told(tables[index]));
        CHECK(test, rows_table_facts(tables[index]));
    }
}

static void t_nothing_known_is_never_a_zero(ctest_t *test) {
    const char *text;
    start();
    facts.alarms = NULL;
    text = run(system_card_now, &system_card_now_table);
    CHECK_EQ_STR(test, text, "[{\"id\":\"now\",\"since_at\":null,\"day_began_at\":null,\"unread_day\":null,\"unread_count\":null,"
                             "\"away_ms_count\":null,\"away_most_ms_count\":null,\"open_count\":null,\"alarms\":[],\"last\":[]}]");
    text = run(system_card_requests, &system_card_requests_table);
    CHECK(test, says(text, "\"day_state\":\"unknown\"") && says(text, "\"today_count\":null") && says(text, "\"days\":[]"));
    text = run(system_card_outside, &system_card_outside_table);
    CHECK(test, says(text, "\"hour_ms_count\":null") && says(text, "\"answer\":\"unknown\",\"answered_at\":null,\"silent_minutes_count\":null"));
    text = run(system_card_room, &system_card_room_table);
    CHECK(test, says(text, "\"file_bytes_count\":null,\"today_bytes_count\":null,\"counted_at\":null,\"tables_count\":null"));
}

static void t_an_open_alarm_says_what_it_is_about(ctest_t *test) {
    const char *text;
    start();
    book.open_count = 1;
    book.open[0] = (watchbook_row){.began_us = NOW_S * INT64_C(1000000), .value = 83, .limit = 80, .rule = NOTIFY_WATCH_ROOM, .subject_bytes = 23};
    memcpy(book.open[0].subject, "editorial.posts entries", 23);
    facts.since_utc = NOW_S;
    facts.away_ms = 2000;
    facts.day_began_utc = NOW_S - NOW_S % DAY_S;
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"day_began_at\":1797984000"));
    CHECK(test, says(text, "\"away_ms_count\":2000,\"open_count\":1") && says(text, "\"away_most_ms_count\":null"));
    CHECK(test, says(text, "\"rule\":\"room\",\"value_count\":83,\"limit_count\":80,\"subject\":\"editorial.posts entries\",\"thing\":\"posts\""));
    CHECK(test, says(text, "\"last\":[]"));
}

static void t_an_alarm_of_a_group_names_the_fullest_table_and_the_others(ctest_t *test) {
    static const char *const names[] = {"pos.menu items", "endpoints.table menu.families", "endpoints.table menus", "endpoints.table menu.tools"};
    const char *text;
    start();
    book.open_count = 1;
    book.open[0] = (watchbook_row){.began_us = NOW_S * INT64_C(1000000), .value = 81, .limit = 80, .rule = NOTIFY_WATCH_ROOM, .subject_bytes = 20};
    memcpy(book.open[0].subject, "endpoints.table menu", 20);
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"thing\":\"menu\",") && says(text, "\"fullest\":null,\"others\":null"));
    facts.table_count = 4;
    for (int32_t index = 0; index < 4; index++) facts.tables[index] = (system_card_table){.name = core_str_from_cstr(names[index]), .percent = 90 - index};
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"fullest\":\"endpoints.table menu.families\",\"others\":\"endpoints.table menu.tools 87 %\""));
    facts.table_count = 1;
    facts.tables[0] = (system_card_table){.name = core_str_from_cstr(names[1]), .percent = SYSTEM_CARD_NOT_KNOWN};
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"fullest\":null,\"others\":null"));
    facts.table_count = 2;
    facts.tables[1] = (system_card_table){.name = core_str_from_cstr(names[3]), .percent = 87};
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"fullest\":\"endpoints.table menu.tools\"") && says(text, "\"others\":null"));
}

static void t_only_the_last_alarm_of_the_past_is_told(ctest_t *test) {
    const char *text;
    start();
    for (uint32_t index = 0; index < WATCHBOOK_PAST; index++) {
        book.past[index] = (watchbook_row){.began_us = 5000000, .over_us = 9000000, .value = index, .rule = NOTIFY_WATCH_OUTSIDE};
    }
    book.past_count = WATCHBOOK_PAST;
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"id\":\"alarm0\",\"rule\":\"outside\",\"value_count\":0") && says(text, "\"began_at\":5,\"ended_at\":9"));
    CHECK(test, !says(text, "\"id\":\"alarm1\""));
}

static void t_only_a_whole_day_has_figures(ctest_t *test) {
    const char *text;
    start();
    facts.sums_known = true;
    facts.count = 214;
    facts.failed = 2;
    facts.left = 4;
    facts.by_itself = 30;
    facts.by_itself_failed = 1;
    facts.typical_us = 95600;
    facts.most_us = 640000;
    facts.days[5] = (system_card_day){.day = FIRST_DAY + 5, .count = 90, .most_us = 1000, .grown_bytes = 7000};
    facts.days[6] = (system_card_day){.day = FIRST_DAY + 6, .whole = true, .count = 311, .most_us = 480400, .grown_bytes = 52000000};
    text = run(system_card_requests, &system_card_requests_table);
    CHECK(test, says(text, "\"day_state\":\"running\",\"today_count\":214,\"failed_count\":2,\"left_count\":4,"));
    CHECK(test, says(text, "\"by_itself_count\":30,\"by_itself_failed_count\":1,\"typical_ms_count\":96,\"most_ms_count\":640"));
    CHECK(test, says(text, "\"day\":20814,\"day_state\":\"unknown\",\"request_count\":null"));
    CHECK(test, says(text, "\"day\":20815,\"day_state\":\"part\",\"request_count\":null,\"most_ms_count\":null"));
    CHECK(test, says(text, "\"day\":20816,\"day_state\":\"whole\",\"request_count\":311,\"most_ms_count\":480"));
    text = run(system_card_room, &system_card_room_table);
    CHECK(test, says(text, "\"day_state\":\"part\",\"grown_bytes_count\":null") && says(text, "\"grown_bytes_count\":52000000"));
}

static void t_a_day_that_cannot_be_read_is_named(ctest_t *test) {
    const char *text;
    start();
    facts.unread_day = FIRST_DAY + 6;
    facts.unread_count = 2;
    CHECK(test, says(run(system_card_now, &system_card_now_table), "\"unread_day\":20816,\"unread_count\":2"));
    facts.days[6].count = 311;
    facts.days[6].whole = true;
    text = run(system_card_requests, &system_card_requests_table);
    CHECK(test, says(text, "\"day_state\":\"unread\",") && says(text, "\"request_count\":311") && says(text, "\"today_count\":null"));
}

static void t_a_part_without_time_is_left_out(ctest_t *test) {
    const char *text;
    start();
    facts.sums_known = true;
    facts.parts[SYSTEM_CARD_OWN] = 61;
    facts.parts[SYSTEM_CARD_SERVICE] = 39;
    text = run(system_card_requests, &system_card_requests_table);
    CHECK(test, says(text, "\"parts\":[{\"id\":\"own\",\"part\":\"own\",\"share_count\":61},{\"id\":\"services\",\"part\":\"services\",\"share_count\":39}]"));
}

static void t_the_slowest_have_their_title(ctest_t *test) {
    const char *text;
    start();
    facts.sums_known = true;
    facts.slowest_count = 2;
    facts.slowest[0] = (system_card_slow){.name = core_str_from_cstr("posting.list"), .title = core_str_from_cstr("Posting, list"),
                                          .count = 9, .worst_us = 2400000, .kind = TIMEROW_CALL};
    facts.slowest[1] = (system_card_slow){.name = core_str_from_cstr("other"), .count = 1, .worst_us = 5, .kind = TIMEROW_KINDS};
    text = run(system_card_slowest, &system_card_slowest_table);
    CHECK(test, says(text, "\"kind\":\"call\",\"name\":\"posting.list\",\"title\":\"Posting, list\",\"times_count\":9,\"worst_ms_count\":2400"));
    CHECK(test, says(text, "\"kind\":\"other\",\"name\":\"other\",\"times_count\":1"));
    CHECK(test, says(text, "\"title\":null}"));
}

static void t_a_late_service_says_for_how_long(ctest_t *test) {
    const char *text;
    start();
    facts.sums_known = true;
    facts.outside_hour_ms = 18400;
    facts.services[3] = (system_card_service){.answered_utc = NOW_S, .silent_s = 5399, .answer = SYSTEM_CARD_LATE};
    text = run(system_card_outside, &system_card_outside_table);
    CHECK(test, says(text, "\"hour_ms_count\":18400,\"today_ms_count\":0,\"worst_ms_count\":0"));
    CHECK(test, says(text, "\"service\":\"cards\",\"answer\":\"late\",\"answered_at\":1798000000,\"silent_minutes_count\":89"));
}

static void t_the_tables_keep_their_order(ctest_t *test) {
    const char *text;
    start();
    facts.counted_utc = NOW_S;
    facts.tables_counted = 147;
    facts.table_count = 2;
    facts.tables[0] = (system_card_table){.name = core_str_from_cstr("editorial.posts entries"), .used = 53, .places = 64, .percent = 83};
    facts.tables[1] = (system_card_table){.name = core_str_from_cstr("knowhow.text used"), .used = 7, .places = 10, .percent = 70};
    CHECK(test, says(run(system_card_room, &system_card_room_table), "\"tables_count\":147"));
    text = run(system_card_tables, &system_card_tables_table);
    CHECK(test, says(text, "\"id\":\"table0\",\"thing\":\"posts\",\"name\":\"editorial.posts entries\","));
    CHECK(test, says(text, "\"used_count\":53,\"places_count\":64,\"percent_count\":83"));
    CHECK(test, says(text, "\"id\":\"table1\",\"thing\":\"other\",\"name\":\"knowhow.text used\""));
}

static void t_an_unknown_percent_is_not_a_zero(ctest_t *test) {
    const char *text;
    start();
    facts.counted_utc = NOW_S;
    facts.tables_counted = 1;
    facts.table_count = 2;
    facts.tables[0] = (system_card_table){.name = core_str_from_cstr("pos.menu items"), .used = 0, .places = 10, .percent = 0};
    facts.tables[1] = (system_card_table){.name = core_str_from_cstr("editorial.posts entries"), .used = 1, .places = 10, .percent = SYSTEM_CARD_NOT_KNOWN};
    text = run(system_card_tables, &system_card_tables_table);
    CHECK(test, says(text, "\"percent_count\":0") && says(text, "\"percent_count\":null"));
    facts.services[0].answer = SYSTEM_CARD_NOT_YET;
    text = run(system_card_outside, &system_card_outside_table);
    CHECK(test, says(text, "\"service\":\"till\",\"answer\":\"not_yet\"") && says(text, "\"service\":\"sign_in\",\"answer\":\"unknown\""));
}

static void t_growth_alarm_carries_its_usual_value_from_parts(ctest_t *test) {
    const char *text;
    start();
    book.open_count = 1;
    book.open[0] = (watchbook_row){.began_us = NOW_S * INT64_C(1000000), .value = 90000000, .limit = 80000000, .rule = NOTIFY_WATCH_GROWTH};
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"rule\":\"growth\",\"value_count\":90000000,\"limit_count\":80000000") && says(text, "\"usual_count\":null"));
    facts.growth_usual_parts = 5;
    facts.growth_begins_parts = 8;
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"rule\":\"growth\",\"value_count\":90000000,\"limit_count\":80000000") && says(text, "\"usual_count\":50000000"));
    book.open[0].limit = 112000000;
    text = run(system_card_now, &system_card_now_table);
    CHECK(test, says(text, "\"limit_count\":112000000") && says(text, "\"usual_count\":70000000"));
}

CTEST_SUITE("system_card",
            {"growth_alarm_carries_its_usual_value_from_parts", t_growth_alarm_carries_its_usual_value_from_parts},
            {"an_unknown_percent_is_not_a_zero", t_an_unknown_percent_is_not_a_zero},
            {"an_alarm_of_a_group_names_the_fullest_table_and_the_others", t_an_alarm_of_a_group_names_the_fullest_table_and_the_others},
            {"the_tables_are_sound", t_the_tables_are_sound},
            {"nothing_known_is_never_a_zero", t_nothing_known_is_never_a_zero},
            {"an_open_alarm_says_what_it_is_about", t_an_open_alarm_says_what_it_is_about},
            {"only_the_last_alarm_of_the_past_is_told", t_only_the_last_alarm_of_the_past_is_told},
            {"only_a_whole_day_has_figures", t_only_a_whole_day_has_figures},
            {"a_day_that_cannot_be_read_is_named", t_a_day_that_cannot_be_read_is_named},
            {"a_part_without_time_is_left_out", t_a_part_without_time_is_left_out},
            {"the_slowest_have_their_title", t_the_slowest_have_their_title},
            {"a_late_service_says_for_how_long", t_a_late_service_says_for_how_long},
            {"the_tables_keep_their_order", t_the_tables_keep_their_order})
