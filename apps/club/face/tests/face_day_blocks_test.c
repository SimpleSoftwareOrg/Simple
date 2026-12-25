#include <stdio.h>
#include <string.h>

#include "apps/club/face/face_hours.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/invented/invented.h"
#include "ctest/ctest.h"
#include "lib/view/screenweight/screenweight.h"

enum { TEST_WIDTHS = 4, TEST_ARENA_BYTES = 1048576, TEST_WORDS_BYTES = 4096, TEST_COLUMN_BYTES = 256,
       TEST_FAR_NIGHTS = 28, TEST_SAID_BYTES = 64, TEST_STEP = 5, TEST_COMING = 22, TEST_KEPT_STEP = 64 };

static const uint32_t test_widths[TEST_WIDTHS] = {320, 390, 768, 1280};
static const char *const test_blocks[] = {"tonight", "night_plan", "my_shifts", "coming", "links"};
enum { TEST_BLOCKS = sizeof test_blocks / sizeof test_blocks[0] };
static const char test_night[] =
    "{\"night\":{\"none\":[],\"rows\":[{\"calm\":[{},{},{}],\"troubles\":[{},{},{}],\"over\":[{},{},{}],\"ways\":[{}],\"events\":["
    "{\"state_rows\":[{}],\"mine\":[{},{},{}],\"mine_notes\":[{},{},{}],\"tickets\":[{},{},{}],\"notes\":[{},{},{}]},"
    "{\"state_rows\":[{}],\"mine\":[{},{},{}],\"mine_notes\":[{},{},{}],\"tickets\":[{},{},{}],\"notes\":[{},{},{}]},"
    "{\"state_rows\":[{}],\"mine\":[{},{},{}],\"mine_notes\":[{},{},{}],\"tickets\":[{},{},{}],\"notes\":[{},{},{}]}"
    "]}]}}";
static const char *const test_three[TEST_BLOCKS] = {
    test_night, test_night,
    "{\"shifts\":{\"none\":[],\"rows\":[{\"notes\":[{},{},{}]},{\"notes\":[{},{},{}]},{\"notes\":[{},{},{}]}]}}", "{\"nights\":{\"none\":[],\"rows\":[{},{},{}]}}", "{}"};
static const char test_sheet[] = "Some shifts may be missing here. The shift sheet is the one that counts.";

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char test_bytes[TEST_ARENA_BYTES];
static core_arena_t test_arena;
static screendoc test_doc;
static char test_reasons[SCREENDOC_REASONS_BYTES];
static char test_words[TEST_WORDS_BYTES];
static char test_columns[TEST_COLUMN_BYTES];

static const screendoc *test_checked(const char *block) {
    const screenblock_drawn *drawn = face_day_kit_drawn(block);
    core_buf_t reasons;
    if (drawn == NULL || !core_arena_init(&test_arena, test_bytes, sizeof test_bytes)) return NULL;
    memset(test_reasons, 0, sizeof test_reasons);
    if (!core_buf_init(&reasons, test_reasons, sizeof test_reasons - 1)) return NULL;
    screendoc_input input = {.text = core_str_from_cstr(drawn->document), .screen = core_str_from_cstr(drawn->name),
                             .rules = &face_day_kit_documents, .arena = &test_arena};
    return screendoc_check(&test_doc, &input, &reasons) ? &test_doc : NULL;
}

static const char *test_shown(const char *block, uint32_t place) {
    const screendoc *doc = test_checked(block);
    size_t used = 0;
    memset(test_columns, 0, sizeof test_columns);
    if (doc == NULL || place >= doc->source_count) return test_reasons;
    const rows_table *table = doc->sources[place].read->table;
    for (uint32_t index = 0; index < table->column_count && used < sizeof test_columns; index++) {
        if (!screendoc_shows_column(&doc->sources[place], index)) continue;
        used += (size_t)snprintf(test_columns + used, sizeof test_columns - used, "%s ", table->columns[index].name);
    }
    return test_columns;
}

static bool test_sound(const face_day_kit *kit) {
    const char *lines = face_day_kit_lines();
    return face_day_kit_bound(kit) && strlen(lines) > 0 && !face_day_kit_says("(not readable)") && !face_day_kit_says("cannot be shown");
}

static bool test_says_one_of(const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (face_day_kit_says(words[index])) return true;
    }
    return false;
}

static void t_every_document_is_accepted_and_small(ctest_t *test) {
    (void)face_day_kit_begin("links");
    CHECK(test, screendoc_rules_sound(&face_day_kit_documents));
    for (uint32_t index = 0; index < TEST_BLOCKS; index++) {
        const screenblock_drawn *drawn = face_day_kit_drawn(test_blocks[index]);
        const screendoc *doc = test_checked(test_blocks[index]);
        CHECK_EQ_STR(test, test_reasons, "");
        CHECK(test, doc != NULL && doc->part_count <= PAGEBLOCKS_DOCUMENT_PARTS);
        CHECK(test, strlen(drawn->document) <= PAGEBLOCKS_DOCUMENT_BYTES);
        CHECK_EQ_U64(test, screenblock_halves_check(face_day_kit_row(test_blocks[index]), drawn), SCREENBLOCK_SOUND);
    }
}

static uint32_t test_rounded(size_t count, uint32_t step) {
    return (uint32_t)((count + step - 1) / step * step & UINT16_MAX);
}

static void t_the_weight_of_every_block_is_true(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_BLOCKS; index++) {
        char said[TEST_SAID_BYTES];
        char wanted[TEST_SAID_BYTES];
        screenweight weight = {0};
        const json_value_t *data = NULL;
        const screenblock_weight *own = &face_day_kit_row(test_blocks[index])->weight;
        const screendoc *doc = test_checked(test_blocks[index]);
        CHECK(test, doc != NULL && json_parse(&test_arena, core_str_from_cstr(test_three[index]), NULL, &data, NULL) == JSON_OK);
        const screendoc_feed feed = {.data = data, .rows = {3, 3, 3}};
        for (uint32_t part = 0; doc != NULL && part < doc->part_count; part++) CHECK(test, screenweight_add(&weight, doc->parts[part].value));
        (void)snprintf(wanted, sizeof wanted, "%u %u %u", test_rounded(test_doc.part_count, TEST_STEP), test_rounded(weight.kept, TEST_KEPT_STEP),
                       test_rounded(screendoc_drawn(&test_doc, &feed), TEST_STEP));
        (void)snprintf(said, sizeof said, "%u %u %u", own->parts, own->kept, own->drawn);
        CHECK_EQ_STR(test, said, wanted);
    }
}

static void t_my_shifts_shows_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("my_shifts", 0), "title day_words time_words position to text ");
}

static void t_a_night_shows_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("tonight", 0), "text text title time_words line_up work_words title time_words line_up name price_words text text text to ");
    CHECK_EQ_STR(test, test_shown("night_plan", 0),
                 "text text title time_words line_up work_words title time_words line_up beginning dress name price_words text text text text ");
}

static void t_tonight_shows_the_event_and_the_own_shift(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("tonight");
        kit->ask.wide = test_widths[index];
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK(test, face_day_kit_says("Lantern Night"));
        CHECK(test, face_day_kit_says("You work: Bar, 22:00 to 04:00"));
        CHECK(test, face_day_kit_says("\"to\":\"/night/2027-01-15\""));
        CHECK(test, !face_day_kit_says("Velvet Hour"));
        CHECK(test, !face_day_kit_says("still running"));
    }
}

static void t_a_party_that_still_runs_after_seven_has_its_own_sentence(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Paper Moon is still running, until 09:00."), 1);
    CHECK(test, face_day_kit_says("You work: Bar, 22:00 to 09:00"));
    CHECK(test, face_day_kit_says("Lantern Night"));
    face_day_stage_remove(STAGE_YESTERDAY);
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, !face_day_kit_says("still running"));
    CHECK(test, !face_day_kit_says("22:00 to 09:00"));
}

static void t_an_event_that_is_over_is_said_and_not_left_out(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.now_utc = face_day_stage_utc("2027-01-16", 5);
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, face_day_kit_says("22:00 to 04:00, over"));
    CHECK(test, face_day_kit_says("Lantern Night"));
}

static void t_a_night_without_events_says_so(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan"};
    for (uint32_t index = 0; index < 2 * TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin(blocks[index / TEST_WIDTHS]);
        kit->ask.wide = test_widths[index % TEST_WIDTHS];
        kit->night = core_str_from_cstr("2027-01-18");
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK(test, face_day_kit_says("No event"));
        CHECK(test, !face_day_kit_says("/night/2027"));
    }
}

static void t_a_night_shows_all_its_events_and_the_own_shifts(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    kit->night = core_str_from_cstr("2027-01-16");
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, face_day_kit_says("Velvet Hour") && face_day_kit_says("Quiet Garden"));
    CHECK(test, face_day_kit_says("You work: Bar, 20:00 to 00:00") && face_day_kit_says("You work: Bar, 23:00 to 05:00"));
    CHECK(test, face_day_kit_says("Overlaps Quiet Garden, from 23:00.") && face_day_kit_says("Overlaps Velvet Hour, until 00:00."));
    CHECK(test, !face_day_kit_says("Lantern Night"));
}

static void t_without_the_right_to_the_team_one_sees_only_the_own_shift(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan"};
    static const char *const others[] = {"Door", "Boris", "90125"};
    static const char *const shifts[] = {"You work", "Bar", "shift"};
    for (uint32_t index = 0; index < 2; index++) {
        face_day_kit *kit = face_day_kit_begin(blocks[index]);
        kit->night = core_str_from_cstr("2027-01-16");
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK(test, face_day_kit_says("You work: Bar, 20:00 to 00:00"));
        CHECK(test, !test_says_one_of(others, 3));
        kit->person = (may_person){.person = STAGE_BORIS + 1, .flags = MAY_IS_ACTIVE};
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK(test, face_day_kit_says("Velvet Hour"));
        CHECK(test, !test_says_one_of(shifts, 3));
    }
}

static void t_a_night_that_cannot_be_read_says_so(ctest_t *test) {
    static const char *const states[] = {"venue.calendar", "staff.roster", "venue.people"};
    for (uint32_t index = 0; index < 2 * TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin(index < TEST_WIDTHS ? "tonight" : "night_plan");
        kit->ask.wide = test_widths[index % TEST_WIDTHS];
        kit->stage->without = states[0];
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("could not be read just now."));
        CHECK(test, !face_day_kit_says("No event") && !face_day_kit_says("Lantern Night"));
        kit->stage->without = states[1 + index % 2];
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("Your own shift could not be read just now."));
        CHECK(test, face_day_kit_says("Lantern Night"));
    }
}

static void t_a_shift_whose_event_is_removed_is_told_on_its_night(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, !face_day_kit_says("Lantern Night"));
    CHECK(test, face_day_kit_says("No event"));
}

static void t_the_next_shifts_stand_with_day_time_place_and_event(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = test_widths[index];
        kit->tonight_drawn = true;
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count("\"title\":\"Velvet Hour\""), 1);
        CHECK(test, face_day_kit_says("20:00 to 00:00"));
        CHECK(test, face_day_kit_says("Glass Harbour"));
        CHECK(test, !face_day_kit_says("Lantern Night"));
        CHECK(test, face_day_kit_says("\"to\":\"/night/2027-01-16\""));
        CHECK(test, face_day_kit_says("Overlaps Quiet Garden, from 23:00.") && face_day_kit_says("Overlaps Velvet Hour, until 00:00."));
        CHECK_EQ_U64(test, face_day_kit_count(test_sheet), 1);
    }
}

static void t_a_page_without_tonight_shows_the_shift_of_tonight(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Lantern Night"), 1);
    CHECK(test, face_day_kit_says("Tonight"));
}

static void t_no_shift_is_said_with_the_number_of_days(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = test_widths[index];
        memset(kit->stage->roster.event, 0, sizeof kit->stage->roster.event);
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK(test, face_day_kit_says("No shift for you in the next 14 days."));
        CHECK_EQ_U64(test, face_day_kit_count(test_sheet), 1);
        kit->tonight_drawn = true;
        kit->nights = 31;
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("No other shift in the next 31 days."));
    }
}

static void t_the_button_of_the_shift_sheet_stands_only_with_its_address(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, !face_day_kit_says("Open the shift sheet"));
    face_day_kit_all_links(kit);
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Open the shift sheet"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("https://club.example/outside"), 1);
}

static void t_a_cancelled_event_is_said(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    face_day_stage_cancel(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, face_day_kit_says("Glass Harbour (cancelled)"));
    CHECK(test, face_day_kit_says("This event is cancelled."));
    CHECK(test, !face_day_kit_says("no longer in the calendar"));
}

static void t_a_shift_of_a_removed_event_is_said_without_a_way(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    face_day_stage_remove(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, !face_day_kit_says("Glass Harbour"));
    CHECK(test, face_day_kit_says("This event is no longer in the calendar. Ask who plans the shifts."));
    CHECK(test, !face_day_kit_says("/night/2027-01-22"));
}

static void t_what_cannot_be_read_is_said_and_never_shown_as_nothing(ctest_t *test) {
    static const char *const states[] = {"venue.calendar", "venue.people", "staff.roster"};
    for (uint32_t index = 0; index < 3 * TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = test_widths[index % TEST_WIDTHS];
        kit->stage->without = states[index / TEST_WIDTHS];
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("Your shifts could not be read just now."));
        CHECK(test, !face_day_kit_says("No shift for you"));
        CHECK(test, !face_day_kit_says("Velvet Hour"));
    }
}

static void t_a_night_page_that_is_closed_leaves_words_and_no_link(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    kit->closed_page = "/night/{night}";
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, face_day_kit_says("Velvet Hour"));
    CHECK(test, !face_day_kit_says("/night/2027"));
    CHECK(test, !face_day_kit_says("night:2027"));
}

static void t_who_is_not_known_or_not_active_gets_no_shift(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    kit->person.flags = 0;
    (void)face_day_kit_run(kit);
    CHECK(test, !face_day_kit_says("Velvet Hour"));
    kit->person = (may_person){.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE};
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Velvet Hour"), 1);
    CHECK(test, face_day_kit_says("\"position\":\"Door\""));
    CHECK(test, !face_day_kit_says("\"position\":\"Bar\""));
    CHECK(test, !face_day_kit_says("Quiet Garden"));
}

static void t_what_the_block_does_not_show_is_not_sent(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, !face_day_kit_says("90125"));
    CHECK(test, !face_day_kit_says("You work:"));
    CHECK(test, !face_day_kit_says("\"overlap\""));
    CHECK(test, !face_day_kit_says("\"state\""));
    CHECK(test, !face_day_kit_says("\"event\":\"0"));
    CHECK(test, !face_day_kit_says("Boris"));
}

static void t_many_nights_fit_on_every_width_and_the_rest_is_counted(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = test_widths[index];
        kit->nights = 31;
        face_day_stage_nights(TEST_FAR_NIGHTS);
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK(test, face_day_kit_count("Open Table") >= 14);
        CHECK_EQ_U64(test, face_day_kit_count(test_sheet), 1);
        CHECK(test, face_day_kit_count("Open Table") >= TEST_FAR_NIGHTS || face_day_kit_says("more shift"));
    }
}

static void t_coming_shows_these_columns_and_no_other(ctest_t *test) {
    CHECK_EQ_STR(test, test_shown("coming", 0), "title day_words state_words to ");
}

static void t_the_coming_nights_stand_with_name_and_day(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("coming");
        kit->ask.wide = test_widths[index];
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK(test, face_day_kit_says("Velvet Hour") && face_day_kit_says("Tomorrow, 20:00"));
        CHECK(test, face_day_kit_says("Glass Harbour") && face_day_kit_says("Fri 22 Jan, 22:00"));
        CHECK(test, face_day_kit_says("\"to\":\"/night/2027-01-22\"") && !face_day_kit_says("Lantern Night"));
        CHECK_EQ_U64(test, face_day_kit_count("Events are changed on the website, not here."), 1);
        CHECK(test, !face_day_kit_says("More events.") && !face_day_kit_says("You work"));
    }
}

static void t_a_party_that_still_runs_is_no_coming_night(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, face_day_kit_says("Velvet Hour") && !face_day_kit_says("Paper Moon"));
    CHECK(test, !face_day_kit_says("Tonight"));
}

static void t_of_22_events_five_stand_and_the_next_are_one_press_away(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    face_day_stage_nights(TEST_COMING - (STAGE_EVENTS - STAGE_TOMORROW));
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"day_words\":"), 5);
    CHECK(test, face_day_kit_says("More events.") && face_day_kit_says("_next"));
    kit->rows = "40";
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"day_words\":"), TEST_COMING);
    CHECK(test, !face_day_kit_says("More events."));
}

static void t_sold_out_stands_only_when_true(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("Sold out"));
    face_day_stage_sell_out(STAGE_TOMORROW);
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"state_words\":\"Sold out\""), 1);
}

static void t_no_coming_event_and_a_calendar_that_cannot_be_read_differ(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("coming");
        kit->ask.wide = test_widths[index];
        for (uint32_t event = 0; event < STAGE_EVENTS; event++) face_day_stage_remove(event);
        CHECK(test, face_day_kit_run(kit) && test_sound(kit));
        CHECK(test, face_day_kit_says("No coming event in the calendar."));
        kit->stage->without = "venue.calendar";
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("The coming nights could not be read just now."));
        CHECK(test, !face_day_kit_says("No coming event"));
    }
}

static void t_the_sentence_of_the_sheet_stands_while_the_plan_is_elsewhere(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count(test_sheet), FACE_PLAN_IS_ELSEWHERE);
}

static core_str_t test_text(invented_words words, uint32_t number, uint32_t most) {
    core_buf_t room;
    memset(test_words, 0, sizeof test_words);
    if (!core_buf_init(&room, test_words, sizeof test_words - 1)) return (core_str_t){0};
    return words == INVENTED_HOSTILE ? invented_hostile(number, most, &room) : invented_sentence(words, most, &room);
}

static void t_long_and_hostile_words_stay_words(ctest_t *test) {
    for (uint32_t number = 0; number <= INVENTED_HOSTILES; number++) {
        invented_words words = number == 0 ? INVENTED_LONG : INVENTED_HOSTILE;
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = test_widths[number % TEST_WIDTHS];
        face_day_stage_call(STAGE_TOMORROW, test_text(words, number, VENUE_CALENDAR_TEXT));
        face_day_stage_position(STAGE_BAR, test_text(words, number, SHIFTS_NAME_BYTES));
        CHECK(test, face_day_kit_run(kit) && face_day_kit_bound(kit));
        CHECK(test, face_day_kit_says("20:00 to 00:00"));
        CHECK_EQ_U64(test, face_day_kit_count("\"componentId\":\"b1__shift\""), 1);
        CHECK(test, !face_day_kit_says("could not be read"));
    }
}

static void t_hostile_names_of_events_stay_words(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan", "coming"};
    static const char *const lists[] = {"\"componentId\":\"b1__event\"", "\"componentId\":\"b1__event\"", "\"componentId\":\"b1__night\""};
    for (uint32_t index = 0; index < 3 * (INVENTED_HOSTILES + 1); index++) {
        uint32_t number = index / 3;
        invented_words words = number == 0 ? INVENTED_LONG : INVENTED_HOSTILE;
        face_day_kit *kit = face_day_kit_begin(blocks[index % 3]);
        kit->ask.wide = test_widths[number % TEST_WIDTHS];
        face_day_stage_call(index % 3 == 2 ? STAGE_IN_A_WEEK : STAGE_TODAY, test_text(words, number, VENUE_CALENDAR_TEXT));
        face_day_stage_position(STAGE_BAR, test_text(words, number, SHIFTS_NAME_BYTES));
        CHECK(test, face_day_kit_run(kit) && face_day_kit_bound(kit));
        CHECK(test, face_day_kit_says("22:00") && !face_day_kit_says("could not be read"));
        CHECK_EQ_U64(test, face_day_kit_count(lists[index % 3]), 1);
    }
}

static void t_the_other_pages_are_the_ones_this_person_gets(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("links");
    face_day_kit_all_links(kit);
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Staff app: door and seating"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("Keys for posting"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("Our website"), 1);
    CHECK(test, !face_day_kit_says("shift sheet"));
    CHECK_EQ_U64(test, face_day_kit_count("https://club.example/outside"), 3);
    kit->link_count = 1;
    CHECK(test, face_day_kit_run(kit) && test_sound(kit));
    CHECK(test, face_day_kit_says("Staff app: door and seating"));
    CHECK(test, !face_day_kit_says("Keys for posting"));
    CHECK(test, !face_day_kit_says("Our website"));
}

CTEST_SUITE("face_day_blocks", {"a_shift_of_a_removed_event_is_said_without_a_way", t_a_shift_of_a_removed_event_is_said_without_a_way},
            {"hostile_names_of_events_stay_words", t_hostile_names_of_events_stay_words},
            {"coming_shows_these_columns_and_no_other", t_coming_shows_these_columns_and_no_other},
            {"a_party_that_still_runs_is_no_coming_night", t_a_party_that_still_runs_is_no_coming_night},
            {"the_coming_nights_stand_with_name_and_day", t_the_coming_nights_stand_with_name_and_day},
            {"of_22_events_five_stand_and_the_next_are_one_press_away", t_of_22_events_five_stand_and_the_next_are_one_press_away},
            {"sold_out_stands_only_when_true", t_sold_out_stands_only_when_true},
            {"no_coming_event_and_a_calendar_that_cannot_be_read_differ", t_no_coming_event_and_a_calendar_that_cannot_be_read_differ},
            {"the_sentence_of_the_sheet_stands_while_the_plan_is_elsewhere", t_the_sentence_of_the_sheet_stands_while_the_plan_is_elsewhere},
            {"a_night_shows_these_columns_and_no_other", t_a_night_shows_these_columns_and_no_other},
            {"tonight_shows_the_event_and_the_own_shift", t_tonight_shows_the_event_and_the_own_shift},
            {"a_party_that_still_runs_after_seven_has_its_own_sentence", t_a_party_that_still_runs_after_seven_has_its_own_sentence},
            {"an_event_that_is_over_is_said_and_not_left_out", t_an_event_that_is_over_is_said_and_not_left_out},
            {"a_night_without_events_says_so", t_a_night_without_events_says_so},
            {"a_night_shows_all_its_events_and_the_own_shifts", t_a_night_shows_all_its_events_and_the_own_shifts},
            {"without_the_right_to_the_team_one_sees_only_the_own_shift",
             t_without_the_right_to_the_team_one_sees_only_the_own_shift},
            {"a_night_that_cannot_be_read_says_so", t_a_night_that_cannot_be_read_says_so},
            {"a_shift_whose_event_is_removed_is_told_on_its_night", t_a_shift_whose_event_is_removed_is_told_on_its_night},
            {"every_document_is_accepted_and_small", t_every_document_is_accepted_and_small},
            {"the_weight_of_every_block_is_true", t_the_weight_of_every_block_is_true},
            {"my_shifts_shows_these_columns_and_no_other", t_my_shifts_shows_these_columns_and_no_other},
            {"the_next_shifts_stand_with_day_time_place_and_event", t_the_next_shifts_stand_with_day_time_place_and_event},
            {"a_page_without_tonight_shows_the_shift_of_tonight", t_a_page_without_tonight_shows_the_shift_of_tonight},
            {"no_shift_is_said_with_the_number_of_days", t_no_shift_is_said_with_the_number_of_days},
            {"the_button_of_the_shift_sheet_stands_only_with_its_address", t_the_button_of_the_shift_sheet_stands_only_with_its_address},
            {"a_cancelled_event_is_said", t_a_cancelled_event_is_said},
            {"what_cannot_be_read_is_said_and_never_shown_as_nothing", t_what_cannot_be_read_is_said_and_never_shown_as_nothing},
            {"a_night_page_that_is_closed_leaves_words_and_no_link", t_a_night_page_that_is_closed_leaves_words_and_no_link},
            {"who_is_not_known_or_not_active_gets_no_shift", t_who_is_not_known_or_not_active_gets_no_shift},
            {"what_the_block_does_not_show_is_not_sent", t_what_the_block_does_not_show_is_not_sent},
            {"many_nights_fit_on_every_width_and_the_rest_is_counted", t_many_nights_fit_on_every_width_and_the_rest_is_counted},
            {"long_and_hostile_words_stay_words", t_long_and_hostile_words_stay_words},
            {"the_other_pages_are_the_ones_this_person_gets", t_the_other_pages_are_the_ones_this_person_gets})
