#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/newmark/tests/newmark_kit.h"

enum { RULES_PAGE = 65536 };

static const uint64_t rules_year = 365ULL * 86400000ULL;
static char rules_before[RULES_PAGE];

static bool rules_same_as_without(newmark_kit *kit) {
    uint32_t count = kit->marks.change_count;
    const char *page = newmark_kit_page(kit);
    size_t length = strlen(page);
    if (length >= sizeof rules_before) return false;
    memcpy(rules_before, page, length + 1);
    kit->marks.change_count = 0;
    page = newmark_kit_page(kit);
    kit->marks.change_count = count;
    return strcmp(page, rules_before) == 0;
}

static void rules_give(ctest_t *test, newmark_kit *kit, uint32_t slot, uint64_t start) {
    CHECK(test, newmark_kit_show(kit, start));
    CHECK_EQ_I64(test, newmark_kit_bar(kit, slot, false, start + 600), ANSWERBAR_CHOSEN);
    CHECK_EQ_I64(test, newmark_kit_bar(kit, slot, true, start + 2000), ANSWERBAR_GIVEN);
}

static void t_r1_nobody_else_gets_a_byte(ctest_t *test) {
    static const uint64_t others[] = {0, 1, 8, UINT64_MAX};
    newmark_kit *kit = newmark_kit_start();
    CHECK(test, !rules_same_as_without(kit));
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    for (size_t index = 0; index < sizeof others / sizeof *others; index++) {
        kit->marks.person = others[index];
        CHECK(test, rules_same_as_without(kit));
        CHECK(test, !newmark_kit_says(kit, "newmark"));
        CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_NOTHING);
        CHECK(test, !newmark_kit_show(kit, 0));
    }
    kit->marks.person = 0;
    kit->changes[0].person = 0;
    CHECK(test, rules_same_as_without(kit));
    CHECK(test, !newmark_kit_says(kit, "newmark"));
}

static void t_r2_a_year_without_an_answer(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK(test, newmark_kit_show(kit, 0));
    CHECK(test, newmark_kit_show(kit, rules_year));
    CHECK_EQ_I64(test, kit->bar.phase, ANSWERBAR_ASKING);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    CHECK(test, newmark_kit_no_record(kit));
    CHECK(test, newmark_kit_says(kit, "\"id\":\"searchC_new\""));
}

static void t_r3_a_yes_for_the_old_version_does_not_count(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK(test, newmark_kit_show(kit, 0));
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 1, false, 600), ANSWERBAR_CHOSEN);
    memset(kit->changes[0].shown, 0x22, sizeof kit->changes[0].shown);
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 1, true, 2000), ANSWERBAR_CHANGED);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    rules_give(test, kit, 1, 3000);
    CHECK_EQ_U64(test, kit->given.shown[0], 0x22);
    memset(kit->changes[0].shown, 0x33, sizeof kit->changes[0].shown);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_CHANGED);
    CHECK(test, newmark_kit_no_record(kit));
}

static void t_r4_without_a_reach_there_is_no_yes(ctest_t *test) {
    static const uint32_t unknown[][2] = {{0, 0}, {10, 0}, {0, 100}, {1, 100}, {101, 100}};
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    for (size_t index = 0; index < sizeof unknown / sizeof *unknown; index++) {
        kit->changes[0].reach = unknown[index][0];
        kit->changes[0].reach_of = unknown[index][1];
        kit->changes[0].elsewhere = core_str_from_cstr("");
        CHECK(test, newmark_decision(&kit->marks, &kit->view, &kit->asked));
        CHECK_EQ_U64(test, kit->asked.decision.count, 1);
        CHECK_EQ_I64(test, kit->asked.decision.answers[0].kind, ANSWERBAR_BACK);
        kit->changes[0].elsewhere = core_str_from_cstr("https://factory.example/");
        CHECK(test, !newmark_kit_says(kit, "-more"));
        CHECK(test, newmark_kit_says(kit, "-back"));
    }
}

static void t_the_reach_is_read_before_the_press(ctest_t *test) {
    static const char words[] = "Then 2 of 2 people. Everybody after a day in which no figure got worse, or when somebody of the team says so with a passkey.";
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    kit->changes[0].reach = 2;
    kit->changes[0].reach_of = 2;
    CHECK(test, newmark_decision(&kit->marks, &kit->view, &kit->asked));
    CHECK_EQ_U64(test, kit->asked.decision.count, 2);
    CHECK(test, core_str_eq(kit->asked.decision.answers[0].follows, core_str_from_cstr(words)));
    CHECK(test, core_str_eq(kit->asked.decision.silence, core_str_from_cstr("it stays on for you alone.")));
    kit->changes[0].reach = UINT32_MAX;
    kit->changes[0].reach_of = UINT32_MAX;
    CHECK(test, newmark_kit_show(kit, 0));
}

static void t_r5_no_answer_leaves_from_another_application(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    kit->changes[0].elsewhere = core_str_from_cstr("https://factory.example/");
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK(test, !newmark_kit_show(kit, 0));
    CHECK_EQ_U64(test, kit->asked.decision.count, 0);
    CHECK_EQ_I64(test, kit->bar.phase, ANSWERBAR_EMPTY);
    CHECK(test, newmark_kit_says(kit, "\"url\":\"https://factory.example/?open=77-more\"}"));
    CHECK(test, newmark_kit_says(kit, "\"url\":\"https://factory.example/?open=77-back\"}"));
    CHECK(test, newmark_kit_says(kit, "\"action\":{\"functionCall\":{\"@call\":\"openUrl\",\"args\":{\"url\":{\"@path\":\"url\"}}}}"));
    CHECK(test, !newmark_kit_says(kit, "\"newmark.go\""));
    CHECK_EQ_I64(test, newmark_kit_keep(kit, "It is slow"), NEWMARK_NOTHING);
    kit->given = (answerbar_given){.person = NEWMARK_KIT_ASH, .work = NEWMARK_KIT_QUESTION, .action = NEWMARK_MORE};
    memcpy(kit->given.shown, kit->changes[0].shown, sizeof kit->given.shown);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    CHECK(test, newmark_kit_no_record(kit));
}

static void t_the_sign_alone_answers_nothing(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    CHECK_EQ_I64(test, newmark_kit_press(kit, "newmark.close", "{\"question\":\"77\"}"), NEWMARK_CLOSED);
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK(test, newmark_kit_show(kit, 0));
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 1, false, 600), ANSWERBAR_CHOSEN);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    CHECK_EQ_I64(test, newmark_kit_keep(kit, "It is slow"), NEWMARK_KEPT);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    CHECK(test, newmark_kit_no_record(kit));
}

static void t_a_record_has_everything(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    rules_give(test, kit, 1, 0);
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_GIVEN);
    CHECK_EQ_U64(test, kit->record.question, 77);
    CHECK_EQ_U64(test, kit->record.release, 412);
    CHECK_EQ_U64(test, kit->record.person, 7);
    CHECK_EQ_I64(test, kit->record.answer, NEWMARK_MORE);
    CHECK_EQ_MEM(test, kit->record.shown, sizeof kit->record.shown, kit->changes[0].shown, sizeof kit->changes[0].shown);
    CHECK_EQ_U64(test, kit->record.remark.len, 0);
    kit->given.person = 8;
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    kit->given.person = 7;
    kit->marks.person = 8;
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
    kit->marks.person = 7;
    kit->given.action = 3;
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_NOTHING);
}

CTEST_SUITE("newmark_rules",
            {"r1_nobody_else_gets_a_byte", t_r1_nobody_else_gets_a_byte},
            {"r2_a_year_without_an_answer", t_r2_a_year_without_an_answer},
            {"r3_a_yes_for_the_old_version_does_not_count", t_r3_a_yes_for_the_old_version_does_not_count},
            {"r4_without_a_reach_there_is_no_yes", t_r4_without_a_reach_there_is_no_yes},
            {"the_reach_is_read_before_the_press", t_the_reach_is_read_before_the_press},
            {"r5_no_answer_leaves_from_another_application", t_r5_no_answer_leaves_from_another_application},
            {"the_sign_alone_answers_nothing", t_the_sign_alone_answers_nothing},
            {"a_record_has_everything", t_a_record_has_everything})
