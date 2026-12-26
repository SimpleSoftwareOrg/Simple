#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageread/tests/kit.h"


static const char url[] = "https://form.test.example/new";

static const char *equal_field(const char *text) {
    static char fields[KIT_TEXTS][KIT_TEXT_BYTES];
    static size_t next;
    const char *parts[] = {"{\"role\":\"entry\",\"name\":\"Title\",\"box\":[9,9,200,30],\"enabled\":true,"
                           "\"editable\":true,\"text\":\"", text, "\"}\n"};
    next = (next + 1u) % KIT_TEXTS;
    fields[next][0] = '\0';
    for (size_t index = 0u; index < sizeof parts / sizeof parts[0]; index++) {
        strcat(fields[next], parts[index]);
    }
    return fields[next];
}

static void equal_start(ctest_t *test) {
    pageread_kit_reset();
    CHECK(test, pageread_kit_start());
    CHECK(test, pageread_kit_run());
}

static kit_ask equal_ask(const char *text) {
    static kit_ask ask;
    ask = pageread_kit_question(PAGEREAD_KIND_EQUAL, PAGETREE_ROLE_ENTRY, "Title");
    ask.text = text;
    ask.text_len = (uint32_t)strlen(text);
    return ask;
}

static void equal_whole_text(ctest_t *test) {
    equal_start(test);
    static kit_ask ask;
    ask = equal_ask("Party night");
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party night")), PAGEREAD_YES);
    CHECK_EQ_U64(test, pageread_kit_last()->first_diff, 0u);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party nigt")), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_last()->first_diff, 9u);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party nightt")), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_last()->first_diff, 11u);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party nigh")), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_last()->first_diff, 10u);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("party night")), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_last()->first_diff, 0u);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("")), PAGEREAD_NO);
}

static void equal_field_grows_between_two_questions(ctest_t *test) {
    equal_start(test);
    static kit_ask ask;
    ask = equal_ask("Party night");
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party night")), PAGEREAD_YES);
    uint32_t first = pageread_kit_number();
    simclock_advance(&pageread_kit.clock, 1000u);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party nighttt")), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_number(), first + 1u);
    CHECK_EQ_U64(test, pageread_kit.reader.connects, 2u);
}

static void equal_slice_of_the_blob(ctest_t *test) {
    equal_start(test);
    static kit_ask ask;
    ask = equal_ask("xxParty nightyy");
    ask.text_offset = 2u;
    ask.text_len = 11u;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party night")), PAGEREAD_YES);
    ask.text_len = 14u;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party night")), PAGEREAD_BAD_REQUEST);
    ask.text = NULL;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_field("Party night")), PAGEREAD_BAD_REQUEST);
}

static const char *equal_focus_field(const char *text, const char *focused) {
    static char field[KIT_TEXT_BYTES];
    const char *parts[] = {"{\"role\":\"entry\",\"name\":\"Title\",\"box\":[9,9,200,30],\"enabled\":true,"
                           "\"editable\":true,", focused, "\"text\":\"", text, "\"}\n"};
    field[0] = '\0';
    for (size_t index = 0u; index < sizeof parts / sizeof parts[0]; index++) {
        strcat(field, parts[index]);
    }
    return field;
}

static void equal_with_the_focus(ctest_t *test) {
    equal_start(test);
    static kit_ask ask;
    ask = equal_ask("Party ");
    ask.needs_focus = true;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_focus_field("Party ", "\"focused\":true,")),
                 PAGEREAD_YES);
    CHECK_EQ_I64(test, pageread_kit_last()->box_width, 200);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_focus_field("Party  ", "\"focused\":true,")),
                 PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_last()->first_diff, 6u);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_focus_field("Party ", "\"focused\":false,")),
                 PAGEREAD_UNFOCUSED);
    CHECK_EQ_I64(test, pageread_kit_last()->box_width, 200);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_focus_field("Parti", "\"focused\":false,")),
                 PAGEREAD_UNFOCUSED);
    CHECK_EQ_U64(test, pageread_kit_last()->first_diff, 0u);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_focus_field("Party ", "")), PAGEREAD_UNUSABLE);
    ask.needs_focus = false;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_focus_field("Party ", "\"focused\":false,")),
                 PAGEREAD_YES);
    ask = pageread_kit_question(PAGEREAD_KIND_LOCATE, PAGETREE_ROLE_ENTRY, "Title");
    ask.needs_focus = true;
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, equal_focus_field("Party ", "\"focused\":true,")),
                 PAGEREAD_BAD_REQUEST);
}

static void equal_unreadable_is_never_yes(ctest_t *test) {
    equal_start(test);
    static kit_ask ask;
    ask = equal_ask("");
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, "{\"role\":\"entry\",\"name\":\"Title\","
                                                     "\"box\":[9,9,200,30],\"enabled\":true}\n"),
                 PAGEREAD_UNUSABLE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, ""), PAGEREAD_NONE);
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, pageread_kit_page(equal_field("a"), equal_field("a"), NULL)), PAGEREAD_SEVERAL);
    ask = equal_ask("Party night");
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, "https://form.test.example/other", equal_field("Party night")),
                 PAGEREAD_WRONG_ADDRESS);
}

CTEST_SUITE("pageread_equal",
            {"equal_whole_text", equal_whole_text},
            {"equal_field_grows_between_two_questions", equal_field_grows_between_two_questions},
            {"equal_slice_of_the_blob", equal_slice_of_the_blob},
            {"equal_with_the_focus", equal_with_the_focus},
            {"equal_unreadable_is_never_yes", equal_unreadable_is_never_yes})
