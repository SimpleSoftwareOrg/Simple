#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pagelook/tests/pagelook_kit.h"

enum { COLUMNS_SMALL_ARENA = 300000, COLUMNS_FEW_LINES = 256 };

static const char columns_day[] = "{\"id\":\"night_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day_words\"},\"weight\":2}";
static const char columns_helpers[] =
    "{\"id\":\"night_day\",\"component\":\"Column\",\"children\":{\"path\":\"helpers\",\"componentId\":\"helper\"},\"weight\":2},"
    "{\"id\":\"helper\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}}";
static const char columns_rule[] = "{\"id\":\"night_rule\",\"component\":\"Divider\"}";
static const char columns_button[] =
    "{\"id\":\"night_rule\",\"component\":\"Button\",\"child\":\"night_open\",\"action\":{\"event\":{\"name\":\"diary.open\",\"context\":{\"event\":"
    "{\"@path\":\"event\"}}}}},{\"id\":\"night_open\",\"component\":\"Text\",\"text\":\"Open\"}";

static const char columns_helper_button[] =
    "{\"id\":\"night_day\",\"component\":\"Column\",\"children\":{\"path\":\"helpers\",\"componentId\":\"helper\"},\"weight\":2},"
    "{\"id\":\"helper\",\"component\":\"Button\",\"child\":\"helper_open\",\"action\":{\"event\":{\"name\":\"diary.open\",\"context\":{\"event\":"
    "{\"@path\":\"event\"}}}}},{\"id\":\"helper_open\",\"component\":\"Text\",\"text\":\"Open\"}";

static pagelook_words columns_words[KIT_READS];

static pagelook_turn columns_run(look_kit *kit) {
    return look_kit_run(kit, PAGELOOK_ARENA_BYTES);
}

static look_kit *columns_also(const char *const *also, uint32_t count) {
    look_kit *kit = pagelook_look_kit_begin();
    columns_words[KIT_NEXT] = look_kit_words[KIT_NEXT];
    columns_words[KIT_NIGHTS] = look_kit_words[KIT_NIGHTS];
    columns_words[KIT_NIGHTS].also = also;
    columns_words[KIT_NIGHTS].also_count = count;
    kit->page.words = columns_words;
    return kit;
}

static void t_only_the_columns_that_are_shown_leave(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && !look_kit_leaks());
    CHECK(test, look_kit_says("\"nights\":{\"rows\":[{\"title\":\"Lantern Night\",\"day_words\":\"Tonight, 22:00\"},{"));
    CHECK(test, look_kit_says("\"next\":{\"rows\":[{\"day_words\":\"Tomorrow, Sat 27 Dec\",\"time_words\":\"22:00 to 05:00\",\"position\":\"Bar 2\"}]"));
    CHECK(test, !look_kit_says("Winter Session") && !look_kit_says("helpers") && !look_kit_says("Fern"));
}

static look_kit *columns_only(uint32_t count) {
    static const char *const also[] = {"note", "event"};
    static const char *const only[] = {"title", "event", "no_such_column"};
    look_kit *kit = columns_also(also, 2);
    columns_words[KIT_NIGHTS].only = count > 0 ? only : NULL;
    columns_words[KIT_NIGHTS].only_count = count;
    return kit;
}

static void t_a_closed_list_keeps_every_other_column_back(ctest_t *test) {
    look_kit *kit = columns_only(0);
    CHECK(test, columns_run(kit) == PAGELOOK_DONE);
    CHECK(test, look_kit_leaks() && look_kit_says("day_words\":\"Tonight, 22:00"));
    kit = columns_only(3);
    CHECK(test, columns_run(kit) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("Lantern Night") && look_kit_says("\"event\":"));
    CHECK(test, !look_kit_leaks() && !look_kit_says("day_words\":\"Tonight, 22:00"));
    CHECK(test, look_kit_says("Tomorrow, Sat 27 Dec"));
}

static void t_an_empty_closed_list_opens_no_column(ctest_t *test) {
    look_kit *kit = columns_only(1);
    columns_words[KIT_NIGHTS].only_count = 0;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE);
    CHECK(test, !look_kit_leaks() && !look_kit_says("Lantern Night"));
}

static void t_a_failed_or_denied_source_tells_no_hidden_value(ctest_t *test) {
    static const pagelook_state states[] = {PAGELOOK_FAILED, PAGELOOK_DENIED};
    for (uint32_t index = 0; index < 2; index++) {
        look_kit *kit = pagelook_look_kit_begin();
        kit->reads[KIT_NEXT].state = states[index];
        kit->reads[KIT_NIGHTS].state = states[index];
        CHECK(test, columns_run(kit) == PAGELOOK_DONE && !look_kit_leaks());
    }
}

static void t_a_torn_or_shortened_or_broken_look_tells_no_hidden_value(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NEXT].torn = true;
    kit->reads[KIT_NIGHTS].torn = true;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("could not be read") && !look_kit_leaks());
    kit = pagelook_look_kit_begin();
    kit->reads[KIT_NIGHTS].count = 41;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("More nights.") && !look_kit_leaks());
    CHECK(test, look_kit_run(kit, COLUMNS_SMALL_ARENA) == PAGELOOK_BROKEN && !look_kit_leaks());
}

static void t_two_sources_of_one_read_do_not_borrow_columns(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    const char *document = look_kit_document("\"rota.mine\"", "\"diary.upcoming\"");
    kit->page.document = core_str_from_cstr(look_kit_edited(document, "${day_words}, ${time_words}, ${position}", "${note}"));
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_leaks());
    CHECK(test, look_kit_says("\"next\":{\"rows\":[{\"note\":\"ZQ-HIDDEN-MARK\"}]"));
    CHECK_EQ_U64(test, look_kit_count(look_kit_mark), 1);
    CHECK_EQ_U64(test, look_kit_count("\"title\":\"Lantern Night\""), 3);
}

static void t_a_list_inside_a_row_shows_only_its_own_columns(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->page.document = core_str_from_cstr(look_kit_document(columns_day, columns_helpers));
    kit->reads[KIT_NIGHTS].helpers = 2;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && !look_kit_leaks());
    CHECK(test, look_kit_says("{\"title\":\"Lantern Night\",\"helpers\":[{\"name\":\"Fern\"},{\"name\":\"Fern\"}]}"));
}

static void t_the_words_of_a_source_can_name_more_columns(ctest_t *test) {
    static const char *const also[] = {"event", "helpers/phone"};
    look_kit *kit = columns_also(also, 1);
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && !look_kit_leaks());
    CHECK(test, look_kit_says("{\"event\":0,\"title\":\"Lantern Night\",\"day_words\":\"Tonight, 22:00\"}"));
    kit = columns_also(also, 2);
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && !look_kit_leaks());
    kit->page.document = core_str_from_cstr(look_kit_document(columns_day, columns_helpers));
    CHECK(test, columns_run(kit) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("\"helpers\":[{\"name\":\"Fern\",\"phone\":\"ZQ-HIDDEN-MARK\"}]"));
}

static void t_a_name_that_is_no_column_is_refused_before_any_read(ctest_t *test) {
    static const char *const wrong[] = {"evnt", "helpers", "phone", "helper/phone", "helpers/phone/x", "", "/event"};
    for (uint32_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        look_kit *kit = columns_also(&wrong[index], 1);
        CHECK(test, columns_run(kit) == PAGELOOK_BROKEN && kit->reads[KIT_NEXT].calls == 0);
    }
    CHECK(test, columns_run(columns_also(NULL, 1)) == PAGELOOK_BROKEN);
    CHECK(test, columns_run(columns_also(NULL, 0)) == PAGELOOK_DONE);
}

static void t_a_button_in_rows_needs_its_id_named_in_the_words(ctest_t *test) {
    static const char *const also[] = {"id"};
    look_kit *kit = columns_also(NULL, 0);
    kit->page.document = core_str_from_cstr(look_kit_document(columns_rule, columns_button));
    CHECK(test, columns_run(kit) == PAGELOOK_BROKEN && kit->reads[KIT_NEXT].calls == 0);
    kit = columns_also(also, 1);
    kit->page.document = core_str_from_cstr(look_kit_document(columns_rule, columns_button));
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && !look_kit_leaks());
    CHECK(test, look_kit_says("{\"event\":0,\"title\":\"Lantern Night\",\"day_words\":\"Tonight, 22:00\",\"id\":\"n5\"}"));
}

static void t_a_button_in_a_list_inside_a_row_needs_both_ids(ctest_t *test) {
    static const char *const also[] = {"id", "helpers/id"};
    static const char *const outer[] = {"id"};
    const char *document = look_kit_document(columns_day, columns_helper_button);
    look_kit *kit = columns_also(outer, 1);
    kit->page.document = core_str_from_cstr(document);
    CHECK(test, columns_run(kit) == PAGELOOK_BROKEN);
    kit = columns_also(&also[1], 1);
    kit->page.document = core_str_from_cstr(document);
    CHECK(test, columns_run(kit) == PAGELOOK_BROKEN);
    kit = columns_also(also, 2);
    kit->page.document = core_str_from_cstr(document);
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && !look_kit_leaks());
    CHECK(test, look_kit_says("\"id\":\"n5\",\"helpers\":[{\"event\":0,\"id\":900}]}"));
}

static void t_a_button_nobody_answers_is_on_no_page(ctest_t *test) {
    static const char *const also[] = {"id"};
    look_kit *kit = columns_also(also, 1);
    kit->reads[KIT_NIGHTS].count = 12;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("\"id\":\"n5\""));
    CHECK(test, look_kit_says("\"2 more nights. Ask Claude for the whole list.\""));
    CHECK(test, !look_kit_says("_next") && !look_kit_says("Show the next ones") && !look_kit_says("after__"));
    kit->page.next_answered = true;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("\"2 more nights.\"") && look_kit_says("\"name\":\"_next\""));
}

static look_kit *columns_after(const char *source, const char *after) {
    static const char *const also[] = {"id"};
    look_kit *kit = columns_also(also, 1);
    kit->page.next_answered = true;
    kit->ask.after_source = core_str_from_cstr(source);
    kit->ask.after = core_str_from_cstr(after);
    kit->reads[KIT_NIGHTS].before = 10;
    kit->reads[KIT_NEXT].before = 10;
    kit->reads[KIT_NEXT].gone = true;
    return kit;
}

static void columns_hide(ctest_t *test, const char *const *words) {
    for (uint32_t index = 0; words[index] != NULL; index++) CHECK_EQ_STR(test, look_kit_says(words[index]) ? words[index] : "", "");
}

static void t_a_list_goes_on_behind_the_row_that_was_named(ctest_t *test) {
    static const char *const hidden[] = {"has changed", "\"name\":\"_next\"", NULL};
    look_kit *kit = columns_after("nights", "n5");
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && !look_kit_leaks());
    CHECK(test, core_str_eq(kit->reads[KIT_NIGHTS].after, core_str_from_cstr("n5")));
    CHECK_EQ_U64(test, kit->reads[KIT_NEXT].after.len, 0);
    CHECK(test, look_kit_says("\"You see 11 to 13 of 13.\"") && look_kit_says("\"name\":\"_first\""));
    CHECK_EQ_U64(test, look_kit_count("You see"), 1);
    columns_hide(test, hidden);
}

static void t_a_list_nobody_asked_to_go_on_starts_at_the_first_row(ctest_t *test) {
    static const char *const hidden[] = {"has changed", "You see", "_first", NULL};
    look_kit *kit = columns_after("", "");
    kit->reads[KIT_NIGHTS].gone = true;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && kit->reads[KIT_NIGHTS].after.len == 0);
    columns_hide(test, hidden);
}

static void t_a_list_whose_row_is_gone_says_that_it_starts_anew(ctest_t *test) {
    look_kit *kit = columns_after("nights", "n4");
    kit->reads[KIT_NIGHTS].before = 0;
    kit->reads[KIT_NIGHTS].gone = true;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE);
    CHECK(test, look_kit_says("This list has changed, so it starts at the first one again. You see 1 to 3 of 3.") && !look_kit_says("_first"));
}

static void t_a_place_in_no_list_of_the_page_is_refused_before_any_read(ctest_t *test) {
    static const char *const wrong[][2] = {{"night", "n5"}, {"next", "n5"}, {"nights", ""}, {"", "n5"}};
    for (uint32_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        look_kit *kit = columns_after(wrong[index][0], wrong[index][1]);
        CHECK(test, columns_run(kit) == PAGELOOK_BROKEN);
        CHECK_EQ_U64(test, kit->reads[KIT_NEXT].calls + kit->reads[KIT_NIGHTS].calls, 0);
    }
}

static void t_a_source_with_only_fixed_words_sends_empty_rows(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->page.document = core_str_from_cstr(look_kit_document("${day_words}, ${time_words}, ${position}", "soon"));
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("\"next\":{\"rows\":[{}]"));
}

static void columns_values(look_kit *kit, uint32_t rows, uint32_t helpers) {
    kit->page.document = core_str_from_cstr(look_kit_document(columns_day, columns_helpers));
    kit->reads[KIT_NIGHTS].count = rows;
    kit->reads[KIT_NIGHTS].helpers = helpers;
}

static void t_a_source_of_1000_values_is_whole_and_of_1001_loses_a_row(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    columns_values(kit, 27, 17);
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("\"17 more nights. Ask Claude for the whole list.\""));
    CHECK_EQ_U64(test, look_kit_count("\"title\":\"Lantern Night\""), 10);
    kit = pagelook_look_kit_begin();
    columns_values(kit, 40, 11);
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("\"More nights. Ask Claude for the whole list.\""));
    CHECK_EQ_U64(test, look_kit_count("\"title\":\"Lantern Night\""), 10);
    CHECK(test, !look_kit_says("could not be read"));
}

static void t_a_first_row_past_the_values_could_not_be_read(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    columns_values(kit, 1, 499);
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("The coming nights could not be read just now."));
    CHECK(test, !look_kit_says("No nights are planned") && look_kit_says("Bar 2"));
}

static void t_a_row_that_is_not_whole_spoils_its_source(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->page.document = core_str_from_cstr(look_kit_document("{\"@path\":\"title\"}", "{\"@path\":\"open\"}"));
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_count("\"open\":true") == 3);
    kit->reads[KIT_NIGHTS].odd = true;
    CHECK(test, columns_run(kit) == PAGELOOK_DONE && look_kit_says("The coming nights could not be read just now."));
    CHECK(test, !look_kit_says("\"open\":true") && !look_kit_says("More nights") && !look_kit_leaks());
}

static void t_a_page_that_breaks_while_it_is_written_leaves_no_line(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    pagelook *look = look_kit_look(PAGELOOK_ARENA_BYTES);
    char few[COLUMNS_FEW_LINES] = {0};
    pagelook_turn turn = PAGELOOK_MORE;
    CHECK(test, core_buf_init(&kit->lines, few, sizeof few) && pagelook_begin(look, &kit->page, &kit->ask, &kit->asks));
    while (turn == PAGELOOK_MORE) turn = pagelook_step(look, &kit->lines);
    CHECK(test, turn == PAGELOOK_BROKEN && core_buf_overflow(&kit->lines));
    CHECK(test, core_buf_len(&kit->lines) == 0 && few[0] == '\0' && few[1] == '"');
}

CTEST_SUITE("pagelook_columns", {"only_the_columns_that_are_shown_leave", t_only_the_columns_that_are_shown_leave},
            {"a_closed_list_keeps_every_other_column_back", t_a_closed_list_keeps_every_other_column_back},
            {"an_empty_closed_list_opens_no_column", t_an_empty_closed_list_opens_no_column},
            {"a_failed_or_denied_source_tells_no_hidden_value", t_a_failed_or_denied_source_tells_no_hidden_value},
            {"a_torn_or_shortened_or_broken_look_tells_no_hidden_value", t_a_torn_or_shortened_or_broken_look_tells_no_hidden_value},
            {"two_sources_of_one_read_do_not_borrow_columns", t_two_sources_of_one_read_do_not_borrow_columns},
            {"a_list_inside_a_row_shows_only_its_own_columns", t_a_list_inside_a_row_shows_only_its_own_columns},
            {"the_words_of_a_source_can_name_more_columns", t_the_words_of_a_source_can_name_more_columns},
            {"a_name_that_is_no_column_is_refused_before_any_read", t_a_name_that_is_no_column_is_refused_before_any_read},
            {"a_button_in_rows_needs_its_id_named_in_the_words", t_a_button_in_rows_needs_its_id_named_in_the_words},
            {"a_button_in_a_list_inside_a_row_needs_both_ids", t_a_button_in_a_list_inside_a_row_needs_both_ids},
            {"a_button_nobody_answers_is_on_no_page", t_a_button_nobody_answers_is_on_no_page},
            {"a_list_goes_on_behind_the_row_that_was_named", t_a_list_goes_on_behind_the_row_that_was_named},
            {"a_list_nobody_asked_to_go_on_starts_at_the_first_row", t_a_list_nobody_asked_to_go_on_starts_at_the_first_row},
            {"a_list_whose_row_is_gone_says_that_it_starts_anew", t_a_list_whose_row_is_gone_says_that_it_starts_anew},
            {"a_place_in_no_list_of_the_page_is_refused_before_any_read", t_a_place_in_no_list_of_the_page_is_refused_before_any_read},
            {"a_source_with_only_fixed_words_sends_empty_rows", t_a_source_with_only_fixed_words_sends_empty_rows},
            {"a_source_of_1000_values_is_whole_and_of_1001_loses_a_row", t_a_source_of_1000_values_is_whole_and_of_1001_loses_a_row},
            {"a_first_row_past_the_values_could_not_be_read", t_a_first_row_past_the_values_could_not_be_read},
            {"a_row_that_is_not_whole_spoils_its_source", t_a_row_that_is_not_whole_spoils_its_source},
            {"a_page_that_breaks_while_it_is_written_leaves_no_line", t_a_page_that_breaks_while_it_is_written_leaves_no_line})
