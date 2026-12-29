#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_address_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

typedef struct address_case {
    const char *given;
    const char *said;
} address_case;

static void address_each(ctest_t *test, const address_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        const char *said = screendoc_kit_source(&screendoc_kit_address_rules, cases[index].given);
        CHECK_EQ_STR(test, said, cases[index].said);
    }
}

static void t_a_night_is_a_real_day_as_text(ctest_t *test) {
    static const address_case cases[] = {
        {"\"night\":\"2026-02-28\"", ""},
        {"\"night\":\"2026-02-29\"", "source plan, night: must be a night as text, like 2026-12-31.\n"},
        {"\"night\":\"2026-2-28\"", "source plan, night: must be a night as text, like 2026-12-31.\n"},
        {"\"night\":20260228", "source plan, night: must be a night as text, like 2026-12-31.\n"},
        {"\"night\":null", "source plan, night: must be a night as text, like 2026-12-31.\n"},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_a_month_is_a_real_month_as_text(ctest_t *test) {
    static const address_case cases[] = {
        {"\"month\":\"2026-12\"", ""},
        {"\"month\":\"2026-13\"", "source plan, month: must be a month as text, like 2026-12.\n"},
        {"\"month\":\"2026-12-01\"", "source plan, month: must be a month as text, like 2026-12.\n"},
        {"\"month\":12", "source plan, month: must be a month as text, like 2026-12.\n"},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_a_range_is_one_of_three_words(ctest_t *test) {
    static const address_case cases[] = {
        {"\"span\":\"week\"", ""},
        {"\"span\":\"month\"", ""},
        {"\"span\":\"last_month\"", ""},
        {"\"span\":\"year\"", "source plan, span: is chosen by name. Possible: week, month, last_month.\n"},
        {"\"span\":7", "source plan, span: is chosen by name. Possible: week, month, last_month.\n"},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_a_choice_is_one_of_the_words_of_its_row(ctest_t *test) {
    static const address_case cases[] = {
        {"\"group\":\"bar\"", ""},
        {"\"group\":\"door\"", ""},
        {"\"group\":\"Bar\"", "source plan, group: is chosen by name. Possible: bar, door.\n"},
        {"\"group\":\"\"", "source plan, group: is chosen by name. Possible: bar, door.\n"},
        {"\"group\":[\"bar\"]", "source plan, group: is chosen by name. Possible: bar, door.\n"},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_a_pick_is_an_id_within_its_length(ctest_t *test) {
    static const char said[] = "source plan, thing: must be the id of one thing as text, as a read gives it.\n";
    const address_case cases[] = {
        {"\"thing\":\"a1\"", ""},       {"\"thing\":\"A.b_-\"", ""},   {"\"thing\":\"a\"", said},  {"\"thing\":\"abcdef\"", said},
        {"\"thing\":\"a b\"", said},    {"\"thing\":\"a/b\"", said},   {"\"thing\":12", said},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_words_are_seen_and_within_their_length(ctest_t *test) {
    static const char said[] = "source plan, find: must be words as text, neither empty nor too long, without marks nobody sees.\n";
    const address_case cases[] = {
        {"\"find\":\"a b\"", ""},      {"\"find\":\"abcde\"", ""},          {"\"find\":\"a\"", said}, {"\"find\":\"abcdef\"", said},
        {"\"find\":\"   \"", said},    {"\"find\":\"a\u200bb\"", said},     {"\"find\":12", said},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_a_place_comes_only_from_the_address(ctest_t *test) {
    static const address_case cases[] = {
        {"\"after\":{\"param\":\"after\"}", ""},
        {"\"after\":3", "source plan, after: comes only from the address of the page: {\"param\":\"...\"}.\n"},
        {"\"after\":\"3\"", "source plan, after: comes only from the address of the page: {\"param\":\"...\"}.\n"},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_every_kind_may_come_from_the_address(ctest_t *test) {
    static const address_case cases[] = {
        {"\"count\":{\"param\":\"count\"},\"night\":{\"param\":\"night\"},\"span\":{\"param\":\"span\"},\"month\":{\"param\":\"month\"}", ""},
        {"\"group\":{\"param\":\"group\"},\"thing\":{\"param\":\"thing\"},\"find\":{\"param\":\"find\"},\"after\":{\"param\":\"after\"}", ""},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_a_value_the_address_does_not_have_is_refused_by_name(ctest_t *test) {
    static const address_case cases[] = {
        {"\"night\":{\"param\":\"evening\"}", "source plan, night: \"evening\" is not a value in the address of this page.\n"},
        {"\"night\":{\"param\":\"month\"}", "source plan, night: \"month\" is another kind of value in the address of this page.\n"},
        {"\"night\":{\"param\":7}", "source plan, night: needs the name of a value in the address as text: {\"param\":\"...\"}.\n"},
        {"\"night\":{\"param\":\"night\",\"or\":\"2026-12-31\"}", "source plan, night: \"or\" is not known. Possible: param.\n"},
        {"\"night\":{\"path\":\"night\"}", "source plan, night: must be a night as text, like 2026-12-31.\n"},
    };
    address_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_a_page_without_values_in_its_address_takes_none(ctest_t *test) {
    screendoc_rules none = screendoc_kit_address_rules;
    none.parameters = NULL;
    none.parameter_count = 0;
    const char *said = screendoc_kit_source(&none, "\"night\":{\"param\":\"night\"}");
    CHECK(test, screendoc_kit_holds(said, "\"night\" is not a value in the address of this page."));
    CHECK_EQ_STR(test, screendoc_kit_source(&none, "\"night\":\"2026-12-31\""), "");
}

static void t_going_somewhere_takes_a_link_of_the_row(ctest_t *test) {
    static const address_case cases[] = {
        {"\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}", ""},
        {"\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"title\"}}", "part line, to: \"title\" is not a link of the row.\n"},
        {"\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"id\"}}", "part line, to: \"id\" is not a link of the row.\n"},
        {"\"name\":\"_go\",\"context\":{\"to\":\"/week\"}", "part line, to: must come from the data, from a column that is a link.\n"},
        {"\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\",\"or\":1}}", "part line, to: \"or\" is not known. Possible: @path.\n"},
        {"\"name\":\"_go\"", "part line, to: is missing in the context of the action.\n"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        CHECK_EQ_STR(test, screendoc_kit_button(&screendoc_kit_address_rules, cases[index].given), cases[index].said);
    }
}

static void t_a_link_is_not_shown_as_text(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_kit_shown(&screendoc_kit_address_rules, "title"), "");
    CHECK_EQ_STR(test, screendoc_kit_shown(&screendoc_kit_address_rules, "open"),
                 "part line, text: a link is not shown as text. A button takes it: _go.\n");
}

static void t_the_other_moves_take_nothing(ctest_t *test) {
    static const char *const moves[] = {"_back", "_again", "_next", "_first"};
    for (size_t index = 0; index < sizeof moves / sizeof *moves; index++) {
        const char *event = screendoc_kit_joined("\"name\":\"", moves[index], "\"");
        CHECK_EQ_STR(test, screendoc_kit_button(&screendoc_kit_address_rules, event), "");
        const char *more = screendoc_kit_joined(event, ",\"context\":{\"to\":1}", "");
        CHECK(test, screendoc_kit_holds(screendoc_kit_button(&screendoc_kit_address_rules, more), "\"to\" is not known. Possible: nothing."));
    }
    const char *said = screendoc_kit_button(&screendoc_kit_address_rules, "\"name\":\"_last\"");
    CHECK(test, screendoc_kit_holds(said, "\"_last\" is not an action a button can start."));
}

static void t_moves_are_refused_where_the_rules_do_not_allow_them(ctest_t *test) {
    screendoc_rules still = screendoc_kit_address_rules;
    still.moves = false;
    CHECK(test, screendoc_kit_holds(screendoc_kit_button(&still, "\"name\":\"_back\""), "\"_back\" is not an action a button can start."));
    CHECK(test, screendoc_kit_holds(screendoc_kit_button(&still, "\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}"), "\"_go\" is not an action"));
}

static const char *const address_links[] = {"staff", "keys", "a", "b", "c", "d", "e", "f", "g"};

static void t_going_outside_names_a_link_that_is_set(ctest_t *test) {
    screendoc_rules rules = screendoc_kit_address_rules;
    rules.links = address_links;
    rules.link_count = 2;
    CHECK_EQ_STR(test, screendoc_kit_button(&rules, "\"name\":\"_go\",\"context\":{\"to\":\"link:keys\"}"), "");
    static const char *const refused[] = {"link:site", "link:", "link:KEYS", "link:keys ", " link:keys", "https://evil.example.org", "/night", "keys"};
    for (size_t index = 0; index < sizeof refused / sizeof *refused; index++) {
        const char *given = screendoc_kit_joined("\"name\":\"_go\",\"context\":{\"to\":\"", refused[index], "\"}");
        CHECK(test, screendoc_kit_button(&rules, given)[0] != '\0');
    }
    CHECK(test, screendoc_kit_holds(screendoc_kit_button(&rules, "\"name\":\"_go\",\"context\":{\"to\":\"link:site\"}"),
                                    "\"link:site\" is not a page outside that is set here."));
}

static void t_at_most_8_links_with_names_of_24_bytes(ctest_t *test) {
    static const char *const longest[] = {"abcdefghijklmnopqrstuvwx"};
    static const char *const longer[] = {"abcdefghijklmnopqrstuvwxy"};
    screendoc_rules rules = screendoc_kit_address_rules;
    rules.links = address_links;
    rules.link_count = 8;
    CHECK(test, screendoc_rules_sound(&rules));
    rules.link_count = 9;
    CHECK(test, !screendoc_rules_sound(&rules));
    rules.link_count = 1;
    rules.links = longest;
    CHECK(test, screendoc_rules_sound(&rules));
    rules.moves = false;
    CHECK(test, !screendoc_rules_sound(&rules));
    rules.moves = true;
    rules.links = longer;
    CHECK(test, !screendoc_rules_sound(&rules));
    rules.links = NULL;
    CHECK(test, !screendoc_rules_sound(&rules));
}

static bool address_argument_sound(screendoc_argument argument) {
    screendoc_read read = screendoc_kit_address_rules.reads[0];
    screendoc_rules rules = screendoc_kit_address_rules;
    read.arguments = &argument;
    read.argument_count = 1;
    rules.reads = &read;
    return screendoc_rules_sound(&rules);
}

static const char *const address_letters[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q"};

static void t_an_argument_has_at_most_sixteen_choices(ctest_t *test) {
    screendoc_argument choice = {.name = "group", .choices = address_letters, .choice_count = 16, .kind = SCREENDOC_ARGUMENT_CHOICE};
    CHECK(test, address_argument_sound(choice));
    choice.choice_count = 17;
    CHECK(test, !address_argument_sound(choice));
    choice.choice_count = 0;
    CHECK(test, !address_argument_sound(choice));
}

static void t_an_unsound_argument_is_noticed(ctest_t *test) {
    screendoc_argument find = {.name = "find", .least = 1, .most = 64, .kind = SCREENDOC_ARGUMENT_WORDS};
    CHECK(test, screendoc_rules_sound(&screendoc_kit_address_rules));
    CHECK(test, address_argument_sound(find));
    find.most = 65;
    CHECK(test, !address_argument_sound(find));
    find.most = 64;
    find.least = 0;
    CHECK(test, !address_argument_sound(find));
    CHECK(test, !address_argument_sound((screendoc_argument){.name = "find", .most = 1, .kind = 8}));
    CHECK(test, !address_argument_sound((screendoc_argument){.name = "night", .most = 1, .kind = SCREENDOC_ARGUMENT_NIGHT}));
    CHECK(test, !address_argument_sound((screendoc_argument){.name = "count", .choices = address_letters, .most = 1}));
}

static bool address_parameters_sound(const screendoc_parameter *parameters, uint16_t count) {
    screendoc_rules rules = screendoc_kit_address_rules;
    rules.parameters = parameters;
    rules.parameter_count = count;
    return screendoc_rules_sound(&rules);
}

static void t_words_of_a_document_are_no_error_of_the_kit(ctest_t *test) {
    const char *said = screendoc_kit_source(&screendoc_kit_address_rules, "\"do not fit\":\"\"");
    CHECK(test, screendoc_kit_holds(said, "do not fit") && !screendoc_kit_broke(said));
    CHECK(test, screendoc_kit_broke("the reasons do not fit") && screendoc_kit_broke("the answer and the reasons differ"));
}

static void t_unsound_values_of_the_address_are_noticed(ctest_t *test) {
    static const screendoc_parameter nine[] = {{.name = "a"}, {.name = "b"}, {.name = "c"}, {.name = "d"}, {.name = "e"},
                                               {.name = "f"}, {.name = "g"}, {.name = "h"}, {.name = "i"}};
    static const screendoc_parameter twice[] = {{.name = "night"}, {.name = "night"}};
    static const screendoc_parameter nameless[] = {{.name = ""}};
    static const screendoc_parameter unknown[] = {{.name = "night", .kind = 8}};
    CHECK(test, address_parameters_sound(nine, 8));
    CHECK(test, !address_parameters_sound(nine, 9));
    CHECK(test, !address_parameters_sound(twice, 2));
    CHECK(test, !address_parameters_sound(nameless, 1));
    CHECK(test, !address_parameters_sound(unknown, 1));
}

static void t_no_action_may_take_the_name_of_a_move(ctest_t *test) {
    static const char *const takes[] = {"id"};
    static const char *const moves[] = {"_go", "_back", "_again", "_next", "_first"};
    screendoc_press press = {.name = "desk.go", .takes = takes, .take_count = 1};
    screendoc_rules rules = screendoc_kit_address_rules;
    rules.presses = &press;
    rules.press_count = 1;
    CHECK(test, screendoc_rules_sound(&rules));
    for (size_t index = 0; index < sizeof moves / sizeof *moves; index++) {
        press.name = moves[index];
        CHECK(test, !screendoc_rules_sound(&rules));
    }
}

static bool address_says_sound(const char *says, bool fact) {
    rows_field column = {.name = "cents", .shape = 1, .key = 1, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "sum"};
    const rows_table table = {.columns = &column, .shape = 1, .column_count = 1};
    const screendoc_read read = {.name = "shop.sum", .table = &table, .says = says};
    if (fact) column.fact = "what came in";
    return screendoc_rules_sound(&(screendoc_rules){.reads = &read, .read_count = 1});
}

static void t_a_read_tells_by_any_column_and_facts_need_none(ctest_t *test) {
    CHECK(test, address_says_sound("cents", true) && address_says_sound("cents", false));
    CHECK(test, address_says_sound(NULL, true) && !address_says_sound(NULL, false));
    CHECK(test, !address_says_sound("", true) && !address_says_sound("name", true));
}

static const char *screendoc_busy_button(const char *extra, const char *event) {
    static const rows_field columns[] = {
        {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
        {.name = "title", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS},
        {.name = "tap", .shape = 1, .key = 3, .kind = ROWS_COLUMN_IDENTITY},
        {.name = "thing", .shape = 1, .key = 4, .kind = ROWS_COLUMN_IDENTITY},
        {.name = "seen", .shape = 1, .key = 5, .kind = ROWS_COLUMN_IDENTITY},
        {.name = "waits", .shape = 1, .key = 6, .kind = ROWS_COLUMN_SWITCH},
        {.name = "open", .shape = 1, .key = 7, .kind = ROWS_COLUMN_LINK, .rank = 1, .class = 1, .label = "Open"},
    };
    static const rows_table table = {.columns = columns, .shape = 1, .column_count = 7};
    static const screendoc_read read = {.name = "desk.plan", .table = &table, .says = "title"};
    static const screendoc_rules rules = {.reads = &read, .read_count = 1, .moves = true};
    const char *head = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/plan/rows\",\"componentId\":\"line\"}},"
                       "{\"id\":\"word\",\"component\":\"Text\",\"text\":\"Read\"},"
                       "{\"id\":\"line\",\"component\":\"Button\",";
    const char *tail = screendoc_kit_joined("\"child\":\"word\",\"action\":{\"event\":{", event, "}}}");
    const char *parts = screendoc_kit_joined(head, extra, tail);
    return screendoc_kit_judged(&rules, screendoc_kit_small("\"plan\":{\"read\":\"desk.plan\"}", parts), "today");
}

static void t_a_press_button_needs_jui_busy_on_press(ctest_t *test) {
    static const char press[] = "\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},"
                                "\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"}}";
    static const char need[] = "part line: needs \"juiBusyOnPress\":true, written so in the screen, because its event is \"_press\".\n";
    static const char only[] = "part line: takes \"juiBusyOnPress\" only on a Button whose event is \"_press\".\n";
    static const char *const bad[] = {"", "\"juiBusyOnPress\":false,", "\"juiBusyOnPress\":{\"@path\":\"waits\"},",
                                      "\"juiBusyOnPress\":\"true\",", "\"juiBusyOnPress\":1,", "\"juiBusyOnPress\":null,"};
    CHECK_EQ_STR(test, screendoc_busy_button("\"juiBusyOnPress\":true,", press), "");
    for (size_t index = 0; index < sizeof bad / sizeof *bad; index++) {
        CHECK_EQ_STR(test, screendoc_busy_button(bad[index], press), need);
    }
    CHECK_EQ_STR(test, screendoc_busy_button("\"juiBusyOnPress\":true,", "\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}"), only);
    CHECK_EQ_STR(test, screendoc_busy_button("", "\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}"), "");
}

static void t_a_press_may_say_what_its_page_is_called(ctest_t *test) {
    static const char head[] = "\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"},";
    static const char *const good[] = {"\"named\":true}", "\"kind\":\"The case you had open\"}"};
    static const char *const bad[] = {"\"title\":true}", "\"called\":\"Closing\"}"};
    for (size_t index = 0; index < 2; index++) {
        CHECK_EQ_STR(test, screendoc_busy_button("\"juiBusyOnPress\":true,", screendoc_kit_joined(head, good[index], "")), "");
        const char *said = screendoc_busy_button("\"juiBusyOnPress\":true,", screendoc_kit_joined(head, bad[index], ""));
        CHECK(test, screendoc_kit_holds(said, "is not known. Possible: "));
    }
}

static void t_jui_busy_on_press_is_refused_off_a_button(ctest_t *test) {
    const char *text_part = "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Read\",\"juiBusyOnPress\":true}";
    const char *said = screendoc_kit_judged(&screendoc_kit_address_rules, screendoc_kit_small("\"plan\":{\"read\":\"desk.plan\"}", text_part), "today");
    CHECK(test, screendoc_kit_holds(said, "part root, juiBusyOnPress: is not known here."));
}

CTEST_SUITE("screendoc_address", {"a_night_is_a_real_day_as_text", t_a_night_is_a_real_day_as_text},
            {"a_read_tells_by_any_column_and_facts_need_none", t_a_read_tells_by_any_column_and_facts_need_none},
            {"a_month_is_a_real_month_as_text", t_a_month_is_a_real_month_as_text},
            {"a_range_is_one_of_three_words", t_a_range_is_one_of_three_words},
            {"a_press_button_needs_jui_busy_on_press", t_a_press_button_needs_jui_busy_on_press},
            {"a_press_may_say_what_its_page_is_called", t_a_press_may_say_what_its_page_is_called},
            {"jui_busy_on_press_is_refused_off_a_button", t_jui_busy_on_press_is_refused_off_a_button},
            {"a_choice_is_one_of_the_words_of_its_row", t_a_choice_is_one_of_the_words_of_its_row},
            {"a_pick_is_an_id_within_its_length", t_a_pick_is_an_id_within_its_length},
            {"words_are_seen_and_within_their_length", t_words_are_seen_and_within_their_length},
            {"a_place_comes_only_from_the_address", t_a_place_comes_only_from_the_address},
            {"every_kind_may_come_from_the_address", t_every_kind_may_come_from_the_address},
            {"a_value_the_address_does_not_have_is_refused_by_name", t_a_value_the_address_does_not_have_is_refused_by_name},
            {"a_page_without_values_in_its_address_takes_none", t_a_page_without_values_in_its_address_takes_none},
            {"going_somewhere_takes_a_link_of_the_row", t_going_somewhere_takes_a_link_of_the_row},
            {"going_outside_names_a_link_that_is_set", t_going_outside_names_a_link_that_is_set},
            {"at_most_8_links_with_names_of_24_bytes", t_at_most_8_links_with_names_of_24_bytes},
            {"a_link_is_not_shown_as_text", t_a_link_is_not_shown_as_text},
            {"the_other_moves_take_nothing", t_the_other_moves_take_nothing},
            {"moves_are_refused_where_the_rules_do_not_allow_them", t_moves_are_refused_where_the_rules_do_not_allow_them},
            {"an_argument_has_at_most_sixteen_choices", t_an_argument_has_at_most_sixteen_choices},
            {"an_unsound_argument_is_noticed", t_an_unsound_argument_is_noticed},
            {"words_of_a_document_are_no_error_of_the_kit", t_words_of_a_document_are_no_error_of_the_kit},
            {"unsound_values_of_the_address_are_noticed", t_unsound_values_of_the_address_are_noticed},
            {"no_action_may_take_the_name_of_a_move", t_no_action_may_take_the_name_of_a_move})
