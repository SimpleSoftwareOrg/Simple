#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/newmark/tests/newmark_kit.h"

enum { PRESS_TEXT = 10000 };

static char press_text[PRESS_TEXT];

static const char *press_signs(uint32_t count) {
    memset(press_text, 'x', count);
    press_text[count] = '\0';
    return press_text;
}

static void t_a_remark_goes_with_the_way_back(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK_EQ_I64(test, newmark_kit_keep(kit, " It is \\\"slow\\\" \\n"), NEWMARK_KEPT);
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/remark"), "\"It is \\\"slow\\\"\"");
    CHECK(test, newmark_kit_show(kit, 0));
    CHECK_EQ_U64(test, kit->asked.decision.remarks, 1);
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 1, true, 2000), ANSWERBAR_REFUSED);
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 2, true, 2000), ANSWERBAR_GIVEN);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_GIVEN);
    CHECK_EQ_I64(test, kit->record.answer, NEWMARK_BACK);
    CHECK(test, core_str_eq(kit->record.remark, core_str_from_cstr("It is \"slow\"")));
    CHECK_EQ_I64(test, newmark_kit_keep(kit, "  "), NEWMARK_KEPT);
    CHECK_EQ_U64(test, kit->view.remark_bytes, 0);
}

static void t_a_remark_has_2000_bytes(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_I64(test, newmark_kit_keep(kit, "Before it is open"), NEWMARK_NOTHING);
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK_EQ_I64(test, newmark_kit_keep(kit, press_signs(2000)), NEWMARK_KEPT);
    CHECK_EQ_U64(test, kit->view.remark_bytes, 2000);
    CHECK_EQ_I64(test, newmark_kit_keep(kit, press_signs(2001)), NEWMARK_TOO_LONG);
    CHECK_EQ_U64(test, kit->view.remark_bytes, 2000);
    CHECK(test, strstr(newmark_kit_data(kit, "/newmark/news"), "too long") != NULL);
    CHECK_EQ_I64(test, newmark_kit_keep(kit, press_signs(8192)), NEWMARK_TOO_LONG);
    CHECK_EQ_I64(test, newmark_kit_keep(kit, press_signs(8193)), NEWMARK_NOTHING);
    CHECK_EQ_I64(test, newmark_kit_keep(kit, "a\\u0000b"), NEWMARK_NOTHING);
    CHECK_EQ_I64(test, newmark_kit_keep(kit, "Short"), NEWMARK_KEPT);
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/news"), "[]");
}

static void t_the_passkey_is_for_more_people(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    kit->changes[0].touch = true;
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK(test, newmark_kit_show(kit, 0));
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 1, false, 600), ANSWERBAR_CHOSEN);
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 1, true, 2000), ANSWERBAR_TOUCH);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    CHECK(test, !kit->asked.decision.answers[1].touch);
}

static void t_what_is_no_press(ctest_t *test) {
    static const char *const contexts[] = {
        "{}",
        "{\"question\":77}",
        "{\"question\":\"\"}",
        "{\"question\":\"077\"}",
        "{\"question\":\"7a\"}",
        "{\"question\":\"-7\"}",
        "{\"question\":\"77\",\"more\":\"1\"}",
        "{\"other\":\"77\"}",
        "{\"question\":\"18446744073709551616\"}",
        "{\"question\":\"100000000000000000000\"}",
    };
    newmark_kit *kit = newmark_kit_start();
    for (size_t index = 0; index < sizeof contexts / sizeof *contexts; index++) {
        CHECK_EQ_I64(test, newmark_kit_press(kit, "newmark.open", contexts[index]), NEWMARK_NOTHING);
    }
    CHECK_EQ_I64(test, newmark_kit_press(kit, "newmark.give", "{\"question\":\"77\"}"), NEWMARK_NOTHING);
    kit->changes[0].question = 1;
    CHECK_EQ_I64(test, newmark_kit_press(kit, "newmark.open", "{\"question\":\"18446744073709551617\"}"), NEWMARK_NOTHING);
    kit->changes[0].question = UINT64_MAX;
    CHECK_EQ_I64(test, newmark_kit_press(kit, "newmark.open", "{\"question\":\"18446744073709551615\"}"), NEWMARK_OPENED);
}

static void t_trailing_bytes_are_no_press(ctest_t *test) {
    static newmark_press press;
    static a2ui_in_event_t event;
    const char name[] = "newmark.open";
    const char good[] = "{\"question\":\"77\"}";
    const char bad[] = "{\"question\":\"77\"}garbage";
    memset(&event, 0, sizeof event);
    event.kind = A2UI_IN_ACTION;
    memcpy(event.action.name, name, sizeof name - 1);
    event.action.name_len = sizeof name - 1;
    event.action.context = (a2ui_span_t){.offset = 0, .len = sizeof good - 1};
    CHECK(test, newmark_read(&event, core_str_from_cstr(good), &press));
    event.action.context = (a2ui_span_t){.offset = 0, .len = sizeof bad - 1};
    CHECK(test, !newmark_read(&event, core_str_from_cstr(bad), &press));
}

static void press_unsound(ctest_t *test, const newmark_change *change) {
    newmark_kit *kit = newmark_kit_start();
    CHECK(test, newmark_sound(&kit->changes[0]));
    kit->changes[0] = *change;
    CHECK(test, !newmark_sound(change));
    CHECK(test, !newmark_any(&kit->marks));
}

static void t_an_address_is_plain_https(ctest_t *test) {
    static const char *const addresses[] = {"http://factory.example/",         "https://factory.example",      "https:///",
                                            "https://me@factory.example/",     "https://factory.example/?a=1", "https://factory.example/#a",
                                            "https://factory.example/a b",     "javascript:alert(1)",          "https://Factory.example/"};
    newmark_change change = newmark_kit_start()->changes[0];
    for (size_t index = 0; index < sizeof addresses / sizeof *addresses; index++) {
        change.elsewhere = core_str_from_cstr(addresses[index]);
        press_unsound(test, &change);
    }
}

static void t_a_change_that_is_not_sound_is_not_there(ctest_t *test) {
    static const char *const says[] = {"", " Padded", "Two\nlines", "Turned \xe2\x80\xae round", "Bad \xff byte"};
    newmark_change change = newmark_kit_start()->changes[0];
    for (size_t index = 0; index < sizeof says / sizeof *says; index++) {
        change.says = core_str_from_cstr(says[index]);
        press_unsound(test, &change);
    }
    change.says = core_str_from_cstr(press_signs(81));
    press_unsound(test, &change);
    change.says.len = 80;
    CHECK(test, newmark_sound(&change));
    change.place_count = 5;
    press_unsound(test, &change);
    change.place_count = 1;
    memset(change.shown, 0, sizeof change.shown);
    press_unsound(test, &change);
}

CTEST_SUITE("newmark_press",
            {"a_remark_goes_with_the_way_back", t_a_remark_goes_with_the_way_back},
            {"a_remark_has_2000_bytes", t_a_remark_has_2000_bytes},
            {"the_passkey_is_for_more_people", t_the_passkey_is_for_more_people},
            {"what_is_no_press", t_what_is_no_press},
            {"trailing_bytes_are_no_press", t_trailing_bytes_are_no_press},
            {"an_address_is_plain_https", t_an_address_is_plain_https},
            {"a_change_that_is_not_sound_is_not_there", t_a_change_that_is_not_sound_is_not_there})
