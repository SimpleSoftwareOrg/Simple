#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { FULL_TEXT_BYTES = 23764, CALENDAR_NIGHTS = 200, BOOKED = 704, ID_TEXT = 40 };

static const uint64_t full_text_hash = 11345157737949305845u;

static const char golden_columns[] =
    "[{\"event\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"title\":\"Velvet Friday\",\"day_words\":\"Tomorrow, Fri"
    " 4 Dec\",\"time_words\":\"21:00 to 06:00\",\"position\":\"barman\",\"id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c"
    "33.1.1\",\"night\":20791,\"start\":1260,\"end\":360,\"state\":\"planned\",\"overlap\":true,\"to\":\"night:2026"
    "-12-04\",\"work_words\":\"You work: barman, 21:00 to 06:00\",\"event_title\":\"Velvet Friday\",\"position_name"
    "\":\"barman\",\"position_number\":1,\"near\":\"tomorrow\",\"from_before\":false,\"night_day\":20791,\"start_at"
    "\":1796410800,\"end_at\":1796443200,\"to_night\":\"night:2026-12-04\",\"overlap_start_at\":1796412600,\"overla"
    "p_end_at\":1796439600,\"leads\":true,\"overlap_title\":null,\"notes\":[{\"text\":\"This shift overlaps another"
    " one of yours.\"}]},{\"event\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"title\":\"Velvet Friday\",\"day_word"
    "s\":\"Tomorrow, Fri 4 Dec\",\"time_words\":\"21:30 to 05:00\",\"position\":\"host\",\"id\":\"6b0f3c1e-4a2d-4c8"
    "e-9f10-2b7d5e8a1c33.2.1\",\"night\":20791,\"start\":1290,\"end\":300,\"state\":\"planned\",\"overlap\":true,\""
    "to\":\"night:2026-12-04\",\"work_words\":\"You work: host, 21:30 to 05:00\",\"event_title\":\"Velvet Friday\","
    "\"position_name\":\"host\",\"position_number\":2,\"near\":\"tomorrow\",\"from_before\":false,\"night_day\":207"
    "91,\"start_at\":1796412600,\"end_at\":1796439600,\"to_night\":\"night:2026-12-04\",\"overlap_start_at\":179641"
    "0800,\"overlap_end_at\":1796443200,\"leads\":false,\"overlap_title\":null,\"notes\":[{\"text\":\"This shift ov"
    "erlaps another one of yours.\"}]},{\"event\":\"3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99\",\"title\":\"Late Lounge "
    "(cancelled)\",\"day_words\":\"Tomorrow, Fri 4 Dec\",\"time_words\":\"23:00 to 03:00\",\"position\":\"door\",\""
    "id\":\"3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99.4.1\",\"night\":20791,\"start\":1380,\"end\":180,\"state\":\"cance"
    "lled\",\"overlap\":true,\"to\":\"night:2026-12-04\",\"work_words\":\"You work: door, 23:00 to 03:00\",\"event_"
    "title\":\"Late Lounge\",\"position_name\":\"door\",\"position_number\":4,\"near\":\"tomorrow\",\"from_before\""
    ":false,\"night_day\":20791,\"start_at\":1796418000,\"end_at\":1796432400,\"to_night\":\"night:2026-12-04\",\"o"
    "verlap_title\":\"Velvet Friday\",\"overlap_start_at\":1796410800,\"overlap_end_at\":1796443200,\"leads\":false"
    ",\"notes\":[{\"text\":\"This event is cancelled.\"},{\"text\":\"Overlaps Velvet Friday, until 06:00.\"}]},{\"e"
    "vent\":\"0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\",\"title\":\"Quiet Sunday\",\"day_words\":\"Sun 6 Dec\",\"time_"
    "words\":\"18:00 to 22:00\",\"position\":\"security\",\"id\":\"0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00.3.1\",\"nig"
    "ht\":20793,\"start\":1080,\"end\":1320,\"state\":\"planned\",\"overlap\":false,\"to\":\"night:2026-12-06\",\"w"
    "ork_words\":\"You work: security, 18:00 to 22:00\",\"event_title\":\"Quiet Sunday\",\"position_name\":\"securi"
    "ty\",\"position_number\":3,\"near\":\"other\",\"from_before\":false,\"night_day\":20793,\"start_at\":179657280"
    "0,\"end_at\":1796587200,\"to_night\":\"night:2026-12-06\",\"leads\":false,\"overlap_title\":null,\"overlap_sta"
    "rt_at\":null,\"overlap_end_at\":null,\"notes\":[]},{\"event\":\"7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\",\"title"
    "\":\"(removed from the calendar)\",\"day_words\":\"(no date)\",\"time_words\":\"no times\",\"position\":\"barm"
    "an\",\"id\":\"7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10.1.1\",\"state\":\"gone\",\"overlap\":false,\"work_words\":"
    "\"You work: barman\",\"position_name\":\"barman\",\"position_number\":1,\"near\":\"other\",\"from_before\":fal"
    "se,\"leads\":false,\"event_title\":null,\"night_day\":null,\"start_at\":null,\"end_at\":null,\"overlap_title\""
    ":null,\"overlap_start_at\":null,\"overlap_end_at\":null,\"to_night\":null,\"notes\":[{\"text\":\"This event is"
    " no longer in the calendar. Ask who plans the shifts.\"}]}]";

static const char golden_mine[] =
    "4 upcoming shifts for Sam Sample (#2).\n"
    "2026-12-04 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 70.00"
    " | overlaps\n"
    "2026-12-04 Fri 21:30-05:00 | host 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 65.00 |"
    " note: guest list | overlaps\n"
    "2026-12-04 Fri 23:00-03:00 | door 1 | Late Lounge (cancelled) | event 3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 | E"
    "UR 60.00 | overlaps\n"
    "2026-12-06 Sun 18:00-22:00 | security 1 | Quiet Sunday | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00 | no pay\n"
    "1 more on events no longer in the calendar:\n"
    "(no date) | barman 1 | (removed from the calendar) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | EUR 70.00\n";

static bool cancelled_lounge(void) {
    vb_event_spec lounge = {VB_LOUNGE, "2026-12-04", 23, 0, 240, "Late Lounge", NULL, 3};
    return view_shifts_vb_event(&lounge);
}

static bool crew(void) {
    vb_row_spec barman = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_row_spec host = {VB_FRI, VB_HOST, 1, 0, VB_SAM};
    vb_row_spec door = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    vb_row_spec guard = {VB_SUN, VB_SECURITY, 1, STAFF_ROW_ADDED, VB_SAM};
    vb_row_spec gone = {VB_FRI2, VB_BARMAN, 1, 0, VB_SAM};
    return vb_scene() && vb_row(&barman) && vb_row(&host) && vb_note(VB_FRI, VB_HOST, 1, "guest list") &&
           vb_row(&door) && vb_row(&guard) && vb_row(&gone) && vb_drop_event(VB_FRI2) &&
           cancelled_lounge() && vb_publish();
}

static uint64_t hash_of(const char *text) {
    uint64_t hash = 1469598103934665603u;
    for (size_t place = 0; text[place] != 0; place++) hash = (hash ^ (unsigned char)text[place]) * 1099511628211u;
    return hash;
}

static bool full_book(void) {
    char text[ID_TEXT];
    if (!vb_scene()) return false;
    for (unsigned number = 1; number <= BOOKED; number++) {
        vb_event_spec event = {text, "2027-01-05", 22, 0, 420, "A night with a rather long name that fills it", VB_VELVET, 0};
        vb_row_spec row = {text, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
        (void)snprintf(text, sizeof text, "d1000000-0000-4000-8000-000000000%03u", number);
        if (number <= CALENDAR_NIGHTS && !view_shifts_vb_event(&event)) return false;
        if (!vb_row(&row)) return false;
    }
    return vb_publish();
}

static staff_answered_shifts mine_of(uint32_t caller) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_MY_SHIFTS, STAFF_OUTCOME_READ);
    answered.call.ticket.person = caller;
    return answered;
}

static void t_the_text_of_my_shifts_is_unchanged(ctest_t *test) {
    staff_answered_shifts answered = mine_of(VB_SAM);
    bool is_error = true;
    CHECK(test, crew());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    CHECK_EQ_STR(test, vb_text(&is_error), golden_mine);
    CHECK(test, !is_error);
}

static void t_the_text_of_a_full_book_is_unchanged(ctest_t *test) {
    staff_answered_shifts answered = mine_of(VB_SAM);
    bool is_error = true;
    CHECK(test, full_book());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    CHECK_EQ_U64(test, strlen(vb_text(&is_error)), FULL_TEXT_BYTES);
    CHECK_EQ_U64(test, hash_of(vb_text(&is_error)), full_text_hash);
}

enum { ROWS_ASKED = 10, PLACE_BYTES = 65488, JSON_BYTES = 65536, CLEAN_BYTES = 512, ROUNDS = 50, NANOS = 1000000000 };

static unsigned char mine_place[PLACE_BYTES];
static uint32_t mine_bytes;
static char mine_json[JSON_BYTES];
static char mine_clean[CLEAN_BYTES];

static core_str_t mine_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static view_shifts_overlaps mine_overlaps;

static view_shifts_mine_read mine_read(uint32_t person, int64_t now_utc) {
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(),
                                  .now_utc = now_utc, .person = person, .rows = ROWS_ASKED,
                                  .overlaps = &mine_overlaps};
    read.scratch = vb_view_scratch();
    return read;
}

static bool mine_collect_at(uint32_t person, int64_t now_utc) {
    view_shifts_mine_read read = mine_read(person, now_utc);
    return view_shifts_mine_collect(&read, mine_place, sizeof mine_place, &mine_bytes);
}

static bool mine_collect(uint32_t person) {
    return mine_collect_at(person, vb_local("2026-12-03", 12, 0));
}

static bool mine_rows_json(const rows_data *data, json_writer_t *writer) {
    rows_words words = {.place = mine_clean, .capacity = sizeof mine_clean, .shown = mine_shown,
                        .broken = core_str_from_cstr("?")};
    rows_place place = {0};
    bool written = true;
    json_w_begin_array(writer);
    while (written && rows_data_next(data, &place)) written = rows_data_write(data, place, &words, writer);
    json_w_end_array(writer);
    return written && json_w_ok(writer);
}

static const char *mine_written(void) {
    rows_data data;
    json_writer_t writer;
    core_buf_t out;
    rows_place unnamed;
    if (!rows_data_open(&data, mine_place, mine_bytes, &view_shifts_mine_table)) return "not open";
    if (rows_data_unnamed(&data, &unnamed)) return "unnamed";
    if (!core_buf_init(&out, mine_json, sizeof mine_json) || !json_w_init(&writer, &out)) return "no writer";
    if (!mine_rows_json(&data, &writer)) return "not written";
    mine_json[core_buf_str(&out).len] = 0;
    return mine_json;
}

static void t_my_shifts_gives_named_columns(ctest_t *test) {
    CHECK(test, crew() && mine_collect(VB_SAM));
    CHECK_EQ_STR(test, mine_written(), golden_columns);
}

static bool mine_holds(const char *part) {
    return strstr(mine_json, part) != NULL;
}

static void t_a_shift_of_this_evening_is_tonight(ctest_t *test) {
    CHECK(test, crew() && mine_collect_at(VB_SAM, vb_local("2026-12-04", 7, 0)));
    CHECK(test, strstr(mine_written(), "\"day_words\":\"Tonight, Fri 4 Dec\"") != NULL);
    CHECK(test, mine_collect_at(VB_SAM, vb_local("2026-12-04", 6, 59)));
    CHECK(test, strstr(mine_written(), "\"day_words\":\"Tomorrow, Fri 4 Dec\"") != NULL);
}

static bool mine_only(const vb_event_spec *event) {
    vb_row_spec door = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    return vb_scene() && view_shifts_vb_event(event) && vb_row(&door) && vb_publish();
}

static bool mine_says_at(int64_t now_utc, const char *words) {
    return mine_collect_at(VB_SAM, now_utc) && strstr(mine_written(), words) != NULL;
}

static void t_a_shift_has_the_day_of_its_night_until_it_ends(ctest_t *test) {
    vb_event_spec night = {VB_LOUNGE, "2026-12-04", 22, 0, 660, "Long night", NULL, 1};
    vb_event_spec brunch = {VB_LOUNGE, "2026-12-04", 11, 0, 240, "Brunch", NULL, 1};
    CHECK(test, mine_only(&night));
    CHECK(test, mine_says_at(vb_local("2026-12-05", 7, 0), "\"day_words\":\"Tonight, Fri 4 Dec\""));
    CHECK(test, mine_says_at(vb_local("2026-12-05", 8, 59), "\"day_words\":\"Tonight, Fri 4 Dec\""));
    CHECK(test, mine_only(&brunch));
    CHECK(test, mine_says_at(vb_local("2026-12-03", 18, 0), "\"day_words\":\"Tomorrow, Fri 4 Dec\""));
    CHECK(test, mine_says_at(vb_local("2026-12-04", 7, 0), "\"day_words\":\"Today, Fri 4 Dec\""));
}

typedef struct mine_named {
    const char *name;
    uint8_t status;
    const char *shown;
} mine_named;

static const mine_named mine_long_names[] = {
    {"Slow Music and Long Letters: an evening for everybody wh", 1,
     "\"title\":\"Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6\""},
    {"Slow Music and Long Letters: an evening for everybody wh", 3,
     "\"title\":\"Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6 (cancelled)\""},
    {"\320\222\320\265\321\207\320\265\321\200 \320\275\320\260 \320\261\320\260\320\262\320\275\320\260 \320\274\321\203\320\267\320\270\320\272\320\260 "
        "\320\270 "
     "\320\264\321\212\320\273\320\263\320\270 \320\277",
     1, "\"title\":\"\320\222\320\265\321\207\320\265\321\200 \320\275\320\260 \320\261\320\260\320\262\320\275\320\260 \320\274\321\203\320\267\320\270"
         "\320\272\320\260 \320\270 "
        "\320\264\321\212\320\273\320\263\320\270\xE2\x80\xA6\""},
    {"a\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234"
        "\320\234\320\234"
     "\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320",
     1, "\"title\":\"a\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320"
         "\234\320\234\320\234"
        "\320\234\320\234\320\234\320\234\320\234\320\234\320\234\320\234\xE2\x80\xA6\""},
    {"Masks and Mirrors: an evening for everybody who stays!!!", 1,
     "\"title\":\"Masks and Mirrors: an evening for everybody who\xE2\x80\xA6\""},
    {"Masks and Mirrors: an evening for everybody who stays!!", 1,
     "\"title\":\"Masks and Mirrors: an evening for everybody who stays!!\""}};

static void t_a_name_that_fills_its_field_ends_after_a_word(ctest_t *test) {
    for (size_t index = 0; index < sizeof mine_long_names / sizeof mine_long_names[0]; index++) {
        const mine_named *row = &mine_long_names[index];
        vb_event_spec event = {VB_LOUNGE, "2026-12-04", 23, 0, 240, row->name, NULL, row->status};
        CHECK(test, mine_only(&event) && mine_collect(VB_SAM));
        CHECK_EQ_STR(test, strstr(mine_written(), row->shown) != NULL ? "" : mine_json, "");
    }
}

static void t_the_name_of_an_overlapping_night_is_shortened_too(ctest_t *test) {
    vb_event_spec lounge = {VB_LOUNGE, "2026-12-04", 23, 0, 240, mine_long_names[0].name, NULL, 1};
    vb_row_spec barman = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_row_spec door = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    CHECK(test, vb_scene() && view_shifts_vb_event(&lounge) && vb_row(&barman) && vb_row(&door) && vb_publish());
    CHECK(test, mine_collect(VB_SAM));
    CHECK(test, strstr(mine_written(), "Overlaps Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6, from 23:00.") != NULL);
}

static bool mine_column_is_safe(const char *name) {
    return strstr(name, "pay") == NULL && strstr(name, "note") == NULL && strstr(name, "money") == NULL;
}

static bool mine_has_no_money_column(void) {
    bool safe = view_shifts_mine_table.column_count > 0;
    for (uint16_t index = 0; index < view_shifts_mine_table.column_count; index++) {
        safe = safe && mine_column_is_safe(view_shifts_mine_table.columns[index].name);
    }
    return safe;
}

static bool mine_bytes_hold(const char *part) {
    size_t length = strlen(part);
    for (size_t place = 0; place + length <= mine_bytes; place++) {
        if (memcmp(mine_place + place, part, length) == 0) return true;
    }
    return false;
}

static bool mine_json_is_clean(void) {
    static const char *const parts[] = {"EUR", "70.00", "65.00", "no pay", "guest list", "\"note\"", "note:"};
    bool clean = true;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) clean = clean && !mine_holds(parts[index]);
    return clean;
}

static bool mine_tail_is_clean(void) {
    return !mine_bytes_hold("EUR") && !mine_bytes_hold("guest list") && !mine_bytes_hold("70.00");
}

static void t_neither_pay_nor_a_note_reaches_a_column(ctest_t *test) {
    CHECK(test, crew() && mine_collect(VB_SAM));
    CHECK(test, strcmp(mine_written(), "[]") != 0);
    CHECK(test, mine_json_is_clean());
    CHECK(test, mine_tail_is_clean());
    CHECK(test, mine_has_no_money_column());
}

static void t_a_person_sees_only_their_own_rows(ctest_t *test) {
    CHECK(test, crew() && mine_collect(VB_KIM));
    CHECK_EQ_STR(test, mine_written(), "[]");
}

static int64_t mine_nanos(void) {
    struct timespec now;
    (void)timespec_get(&now, TIME_UTC);
    return (int64_t)now.tv_sec * NANOS + now.tv_nsec;
}

static void t_a_full_book_is_collected_and_measured(ctest_t *test) {
    CHECK(test, full_book());
    int64_t before = mine_nanos();
    bool collected = true;
    for (int round = 0; round < ROUNDS; round++) collected = collected && mine_collect(VB_SAM);
    fprintf(stderr, "MEASURE shifts.mine: %lld us each, %u bytes\n", (long long)((mine_nanos() - before) / ROUNDS / 1000),
            mine_bytes);
    CHECK(test, collected);
    CHECK(test, mine_written()[0] == '[' && mine_holds("A night with a rather long name"));
}

CTEST_SUITE("view_shifts_mine_rows", {"the_text_of_my_shifts_is_unchanged", t_the_text_of_my_shifts_is_unchanged},
            {"the_text_of_a_full_book_is_unchanged", t_the_text_of_a_full_book_is_unchanged},
            {"a_name_that_fills_its_field_ends_after_a_word", t_a_name_that_fills_its_field_ends_after_a_word},
            {"the_name_of_an_overlapping_night_is_shortened_too", t_the_name_of_an_overlapping_night_is_shortened_too},
            {"my_shifts_gives_named_columns", t_my_shifts_gives_named_columns},
            {"a_shift_of_this_evening_is_tonight", t_a_shift_of_this_evening_is_tonight},
            {"a_shift_has_the_day_of_its_night_until_it_ends", t_a_shift_has_the_day_of_its_night_until_it_ends},
            {"neither_pay_nor_a_note_reaches_a_column", t_neither_pay_nor_a_note_reaches_a_column},
            {"a_person_sees_only_their_own_rows", t_a_person_sees_only_their_own_rows},
            {"a_full_book_is_collected_and_measured", t_a_full_book_is_collected_and_measured})
