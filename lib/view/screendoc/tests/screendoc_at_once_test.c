#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { LETTER = 1, LETTER_LINE, NOTE };

static const rows_field once_letter_columns[] = {
    {.name = "title", .shape = LETTER, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "tap", .shape = LETTER, .key = 2, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "thing", .shape = LETTER, .key = 3, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "seen", .shape = LETTER, .key = 4, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "stands", .shape = LETTER, .key = 5, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "Stands",
     .states = "new signed", .fact = "Whether it is signed"},
    {.name = "id", .shape = LETTER, .key = 6, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "said", .shape = LETTER_LINE, .key = 1, .kind = ROWS_COLUMN_WORDS},
};
static const rows_list once_letter_lists[] = {{.name = "lines", .shape = LETTER_LINE, .parent = LETTER}};
static const rows_table once_letter = {
    .columns = once_letter_columns, .shape = LETTER, .column_count = 7, .lists = once_letter_lists, .list_count = 1};
static const rows_field once_note_columns[] = {{.name = "said", .shape = NOTE, .key = 1, .kind = ROWS_COLUMN_WORDS}};
static const rows_table once_note = {.columns = once_note_columns, .shape = NOTE, .column_count = 1};
static const screendoc_read once_reads[] = {
    {.name = "desk.letter", .table = &once_letter, .says = "title"},
    {.name = "desk.notes", .table = &once_note, .says = "said"},
};
static const char *const once_takes[] = {"letter", "version"};
static const screendoc_at_once once_sign = {
    .read = "desk.letter", .list = "lines", .words = "said", .state = "stands", .done = "signed", .done_word = "Signed"};
static const screendoc_press once_presses[] = {
    {.name = "desk.sign", .takes = once_takes, .word = "Sign it", .at_once = &once_sign, .take_count = 2, .fields = true},
};
static const screendoc_rules once_rules = {.reads = once_reads, .presses = once_presses, .read_count = 2, .press_count = 1, .moves = true};

static const char once_parts[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"all\",\"notes\"]},"
    "{\"id\":\"all\",\"component\":\"Column\",\"children\":{\"path\":\"/letter/rows\",\"componentId\":\"one\"}},"
    "{\"id\":\"one\",\"component\":\"Column\",\"children\":[\"lines\",\"sign\"]},"
    "{\"id\":\"lines\",\"component\":\"Column\",\"children\":{\"path\":\"lines\",\"componentId\":\"line\"}},"
    "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"said\"}},"
    "{\"id\":\"sign\",\"component\":\"Button\",\"juiBusyOnPress\":true,\"child\":\"label\",\"action\":{\"event\":{\"name\":\"_press\","
    "\"context\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"}}}}},"
    "{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Sign it\"},"
    "{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"note\"}},"
    "{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"said\"}}";

typedef struct once_case {
    const char *old;
    const char *fresh;
    const char *said;
} once_case;

static const char *once_judge(const char *parts) {
    return screendoc_kit_judged(&once_rules, screendoc_kit_small("\"letter\":{\"read\":\"desk.letter\"},\"notes\":{\"read\":\"desk.notes\"}", parts),
                                "today");
}

static void once_all(ctest_t *test, const once_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        const once_case *one = &cases[index];
        const char *said = once_judge(screendoc_kit_edited(once_parts, (screendoc_kit_edit){.old = one->old, .fresh = one->fresh}));
        CHECK_EQ_STR(test, screendoc_kit_holds(said, one->said) ? one->said : said, one->said);
    }
}

static const char once_label[] = "\"text\":\"Sign it\"}";
static const char once_words[] = "part sign: is done at once, without a question, so its words come from the action: one Text that says only \"Sign it\"";
static const char once_values[] = "part sign, action: starts what is done at once, without a question, so a screen gives it no values.";
static const char once_about[] = "part sign: is done at once, without a question, so it stands only on a screen that shows what it is about, under no "
                                 "juiShown but the one that asks whether the list is there: a Text with the column \"said\" of the list lines";

static const char once_chosen[] = "\"juiVerbatim\":true,\"text\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@call\":\"juiEqual\",\"args\":{\"a\":"
                                  "{\"@path\":\"stands\"},\"b\":\"signed\"}},\"then\":\"Signed\",\"else\":\"Sign it\"}}}";

static void t_the_button_of_its_own_row_passes(ctest_t *test) {
    CHECK_EQ_STR(test, once_judge(once_parts), "");
    CHECK(test, screendoc_rules_sound(&once_rules));
    CHECK_EQ_STR(test, once_judge(screendoc_kit_edited(once_parts, (screendoc_kit_edit){.old = once_label, .fresh = once_chosen})), "");
}

static void t_the_words_come_from_the_action(ctest_t *test) {
    static const once_case cases[] = {
        {once_label, "\"text\":\"Show all pictures\"}", once_words},
        {once_label, "\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}", once_words},
        {once_label, "\"text\":\"Sign it\",\"@accessibility\":{\"label\":\"Show all pictures\"}}", once_words},
        {"\"juiBusyOnPress\":true,", "\"juiBusyOnPress\":true,\"@accessibility\":{\"label\":\"Show all pictures\"},", once_words},
        {"\"component\":\"Text\",\"text\":\"Sign it\"}",
         "\"component\":\"Row\",\"children\":[\"more\",\"word\"]},{\"id\":\"more\",\"component\":\"Text\",\"text\":\"Show all pictures\"},"
         "{\"id\":\"word\",\"component\":\"Text\",\"text\":\"Sign it\"}", once_words},
        {"\"component\":\"Text\",\"text\":\"Sign it\"}", "\"component\":\"Icon\",\"name\":\"arrowForward\"}", once_words},
    };
    once_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_the_done_word_is_the_one_of_the_action(ctest_t *test) {
    static const screendoc_kit_edit edits[] = {
        {.old = "\"else\":\"Sign it\"", .fresh = "\"else\":\"Show all pictures\""},
        {.old = "\"then\":\"Signed\"", .fresh = "\"then\":\"Show all pictures\""},
        {.old = "\"b\":\"signed\"", .fresh = "\"b\":\"new\""},
    };
    for (size_t index = 0; index < sizeof edits / sizeof *edits; index++) {
        const char *label = screendoc_kit_edited(once_chosen, edits[index]);
        const char *said = once_judge(screendoc_kit_edited(once_parts, (screendoc_kit_edit){.old = once_label, .fresh = label}));
        CHECK(test, screendoc_kit_holds(said, once_words));
    }
}

static void t_the_values_come_from_the_row(ctest_t *test) {
    static const char named[] = "\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},"
                                "\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"}}";
    static const once_case cases[] = {
        {named, "\"name\":\"desk.sign\",\"context\":{\"letter\":7,\"version\":1}", once_values},
        {named, "\"name\":\"desk.sign\",\"context\":{\"letter\":{\"@path\":\"thing\"},\"version\":{\"@path\":\"seen\"}}", once_values},
        {"\"tap\":{\"@path\":\"tap\"}", "\"tap\":\"desk.sign\"", "part sign, tap: its value must come from the data, from the column \"tap\""},
        {"\"thing\":{\"@path\":\"thing\"}", "\"thing\":\"7\"", "part sign, thing: its value must come from the data, from the column \"thing\""},
        {"\"thing\":{\"@path\":\"thing\"}", "\"thing\":{\"@path\":\"id\"}", "part sign, thing: must be the column \"thing\" of the row, no other."},
        {"\"seen\":{\"@path\":\"seen\"}", "\"seen\":{\"@path\":\"/letter/seen\"}", "part sign, seen: \"/letter/seen\" starts at the top"},
        {"\"children\":[\"all\",\"notes\"]},", "\"children\":[\"all\",\"notes\",\"free\"]},{\"id\":\"free\",\"component\":\"Button\",\"child\":\"word\","
         "\"action\":{\"event\":{\"name\":\"desk.sign\",\"context\":{\"letter\":7,\"version\":1}}}},"
         "{\"id\":\"word\",\"component\":\"Text\",\"text\":\"Sign it\"},", "part free, action: starts what is done at once, without a question"},
    };
    once_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_the_thing_itself_stands_on_the_screen(ctest_t *test) {
    static const once_case cases[] = {
        {"\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"said\"}}",
         "\"id\":\"line\",\"component\":\"Divider\"}", once_about},
    };
    once_all(test, cases, sizeof cases / sizeof *cases);
    const char *without = screendoc_kit_edited(once_parts, (screendoc_kit_edit){.old = "[\"lines\",\"sign\"]", .fresh = "[\"sign\"]"});
    without = screendoc_kit_edited(without, (screendoc_kit_edit){
        .old = "{\"id\":\"lines\",\"component\":\"Column\",\"children\":{\"path\":\"lines\",\"componentId\":\"line\"}},", .fresh = ""});
    without = screendoc_kit_edited(without, (screendoc_kit_edit){
        .old = "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"said\"}},", .fresh = ""});
    CHECK(test, screendoc_kit_holds(once_judge(without), once_about));
}

static const char *once_hidden(const char *when, const char *part) {
    static const char kept[] = "\"id\":\"%s\",\"component\":\"Column\",";
    static char old[64];
    static char fresh[256];
    if (snprintf(old, sizeof old, kept, part) < 0) return "";
    if (snprintf(fresh, sizeof fresh, "%s\"juiShown\":%s,", old, when) >= (int)sizeof fresh) return "";
    return once_judge(screendoc_kit_edited(once_parts, (screendoc_kit_edit){.old = old, .fresh = fresh}));
}

static void t_the_thing_itself_is_never_hidden_beside_its_button(ctest_t *test) {
    static const char *const hides[] = {
        "{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"stands\"},\"b\":\"signed\"}}",
        "{\"@call\":\"juiEqual\",\"args\":{\"a\":1,\"b\":2}}",
        "{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"title\"}}}",
        "{\"@call\":\"not\",\"args\":{\"value\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"lines\"}}}}}",
    };
    for (size_t index = 0; index < sizeof hides / sizeof *hides; index++) {
        const char *said = once_hidden(hides[index], "lines");
        CHECK_EQ_STR(test, screendoc_kit_holds(said, once_about) ? once_about : said, once_about);
        CHECK_EQ_STR(test, once_hidden(hides[index], "one"), "");
    }
    CHECK_EQ_STR(test, once_hidden("{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"lines\"}}}", "lines"), "");
}

static bool once_sound(const screendoc_press *press, uint32_t count, bool moves) {
    screendoc_rules rules = once_rules;
    rules.presses = press;
    rules.press_count = (uint16_t)count;
    rules.moves = moves;
    return screendoc_rules_sound(&rules);
}

static void t_a_table_says_which_row_starts_it(ctest_t *test) {
    static const screendoc_at_once wrong[] = {
        {.read = "desk.notes", .list = "lines", .words = "said", .state = "stands", .done = "signed", .done_word = "Signed"},
        {.read = "desk.other", .list = "lines", .words = "said", .state = "stands", .done = "signed", .done_word = "Signed"},
        {.read = "desk.letter", .list = "pages", .words = "said", .state = "stands", .done = "signed", .done_word = "Signed"},
        {.read = "desk.letter", .list = "lines", .words = "title", .state = "stands", .done = "signed", .done_word = "Signed"},
        {.read = "desk.letter", .list = "lines", .words = "said", .state = "title", .done = "signed", .done_word = "Signed"},
        {.read = "desk.letter", .list = "lines", .words = "said", .state = "stands", .done = "gone", .done_word = "Signed"},
        {.read = "desk.letter", .list = "lines", .words = "said", .state = "stands", .done = "signed"},
    };
    screendoc_press press[2] = {once_presses[0], once_presses[0]};
    CHECK(test, once_sound(press, 1, true));
    CHECK(test, !once_sound(press, 1, false));
    press[1].name = "desk.other";
    CHECK(test, !once_sound(press, 2, true));
    press[0].fields = false;
    CHECK(test, !once_sound(press, 1, true));
    press[0] = once_presses[0];
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        press[0].at_once = &wrong[index];
        CHECK(test, !once_sound(press, 1, true));
    }
}

CTEST_SUITE("screendoc_at_once", {"the_button_of_its_own_row_passes", t_the_button_of_its_own_row_passes},
            {"the_words_come_from_the_action", t_the_words_come_from_the_action},
            {"the_done_word_is_the_one_of_the_action", t_the_done_word_is_the_one_of_the_action},
            {"the_values_come_from_the_row", t_the_values_come_from_the_row},
            {"the_thing_itself_stands_on_the_screen", t_the_thing_itself_stands_on_the_screen},
            {"the_thing_itself_is_never_hidden_beside_its_button", t_the_thing_itself_is_never_hidden_beside_its_button},
            {"a_table_says_which_row_starts_it", t_a_table_says_which_row_starts_it})
