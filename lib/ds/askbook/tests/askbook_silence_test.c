#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum { FIRST = 1, SECOND = 2, YEAR_LATER_S = KIT_START_S + KIT_YEAR_S, DUE_S = KIT_START_S + KIT_MINUTES * ASKBOOK_MINUTE_S };

static askbook g_book;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
}

static void stays_open(ctest_t *test, uint64_t seq) {
    CHECK_EQ_U64(test, kit_silent(&g_book, seq, YEAR_LATER_S), ASKBOOK_WAITS_FOR_A_PERSON);
    CHECK(test, askbook_due(&g_book, YEAR_LATER_S) == NULL);
    kit_year(&g_book);
    CHECK_EQ_U64(test, kit_settled(&g_book, seq)->how, ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, g_book.open, 1);
    CHECK_EQ_U64(test, g_book.settlements, 0);
}

static void lasts(ctest_t *test, askbook_kind kind) {
    askbook_question question = askbook_kit_question(FIRST, kind);
    begin();
    question.undo = ASKBOOK_CAN_BE_UNDONE;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_CANNOT_BE_UNDONE);
    CHECK_EQ_U64(test, g_book.count, 0);
    CHECK(test, askbook_waits(&question));
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, SECOND, kind), ASKBOOK_APPLIED);
    stays_open(test, SECOND);
}

static void t_r10_money(ctest_t *test) {
    lasts(test, ASKBOOK_MONEY);
}

static void t_r10_version(ctest_t *test) {
    lasts(test, ASKBOOK_VERSION_FOR_ALL);
}

static void t_r10_deleting(ctest_t *test) {
    lasts(test, ASKBOOK_DELETE_FOR_GOOD);
}

static void t_r10_right(ctest_t *test) {
    lasts(test, ASKBOOK_KEY_RIGHT_MACHINE);
}

static void t_r10_public_text(ctest_t *test) {
    lasts(test, ASKBOOK_PUBLIC_TEXT);
}

static void t_r10_what_the_asker_marks_as_lasting(ctest_t *test) {
    askbook_question question = askbook_kit_question(FIRST, ASKBOOK_START_THIS);
    begin();
    question.undo = ASKBOOK_LASTS;
    CHECK_EQ_U64(test, askbook_kit_ask(&g_book, &question), ASKBOOK_APPLIED);
    stays_open(test, FIRST);
}

static void t_r21_live_only_for_you_waits_for_ever(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, askbook_kit_question(FIRST, ASKBOOK_LIVE_ONLY_FOR_YOU).undo, ASKBOOK_CAN_BE_UNDONE);
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_LIVE_ONLY_FOR_YOU), ASKBOOK_APPLIED);
    stays_open(test, FIRST);
}

static void t_an_approval_waits_for_ever(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_APPROVE), ASKBOOK_APPLIED);
    stays_open(test, FIRST);
}

static void t_r11_silence_goes_on_with_the_recommended_choice(ctest_t *test) {
    const askbook_settlement *settled;
    begin();
    CHECK_EQ_U64(test, askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CHOOSE), ASKBOOK_APPLIED);
    CHECK(test, askbook_due(&g_book, DUE_S - 1) == NULL);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, DUE_S - 1), ASKBOOK_NOT_DUE);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, 0), ASKBOOK_NOT_DUE);
    CHECK(test, askbook_due(&g_book, DUE_S) == &g_book.asks[0]);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, DUE_S), ASKBOOK_APPLIED);
    settled = kit_settled(&g_book, FIRST);
    CHECK_EQ_U64(test, settled->how, ASKBOOK_BY_SILENCE);
    CHECK_EQ_U64(test, settled->answer, ASKBOOK_CHOICE);
    CHECK_EQ_U64(test, settled->choice, KIT_RECOMMENDED);
    CHECK_EQ_U64(test, settled->time_s, DUE_S);
    CHECK_EQ_U64(test, settled->person, 0);
    CHECK_EQ_U64(test, g_book.open, 0);
    CHECK(test, askbook_due(&g_book, YEAR_LATER_S) == NULL);
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, YEAR_LATER_S), ASKBOOK_ALREADY_SETTLED);
}

static void t_what_waits_does_not_hide_what_is_due(ctest_t *test) {
    begin();
    (void)askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_MONEY);
    (void)askbook_kit_ask_kind(&g_book, SECOND, ASKBOOK_CHOOSE);
    CHECK(test, askbook_due(&g_book, DUE_S) == &g_book.asks[1]);
}

static void t_silence_without_choices_is_no_yes(ctest_t *test) {
    begin();
    (void)askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CONFIRM_EXAMPLES);
    (void)askbook_kit_ask_kind(&g_book, SECOND, ASKBOOK_PRIORITY);
    kit_tick(&g_book, DUE_S);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->how, ASKBOOK_BY_SILENCE);
    CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->answer, ASKBOOK_NO_ANSWER);
    CHECK_EQ_U64(test, kit_settled(&g_book, SECOND)->how, ASKBOOK_BY_SILENCE);
}

static void t_a_question_back_or_later_starts_the_time_anew(ctest_t *test) {
    static const askbook_answer words[] = {ASKBOOK_QUESTION_BACK, ASKBOOK_LATER};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        askbook_fact word = kit_word(FIRST, words[index]);
        begin();
        (void)askbook_kit_ask_kind(&g_book, FIRST, ASKBOOK_CHOOSE);
        word.time_s = DUE_S - 1;
        CHECK_EQ_U64(test, askbook_apply(&g_book, &word), ASKBOOK_APPLIED);
        CHECK_EQ_U64(test, kit_settled(&g_book, FIRST)->how, ASKBOOK_STANDS_OPEN);
        word.time_s = 1;
        CHECK_EQ_U64(test, askbook_apply(&g_book, &word), ASKBOOK_APPLIED);
        CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, DUE_S + KIT_MINUTES * ASKBOOK_MINUTE_S - 2), ASKBOOK_NOT_DUE);
        CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, DUE_S + KIT_MINUTES * ASKBOOK_MINUTE_S - 1), ASKBOOK_APPLIED);
    }
}

static void t_nobody_settles_an_unknown_ask(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, kit_silent(&g_book, FIRST, YEAR_LATER_S), ASKBOOK_NO_SUCH_ASK);
}

CTEST_SUITE("askbook_silence",
            {"r10_silence_is_never_a_yes_for_what_cannot_be_undone_money", t_r10_money},
            {"r10_silence_is_never_a_yes_for_what_cannot_be_undone_version", t_r10_version},
            {"r10_silence_is_never_a_yes_for_what_cannot_be_undone_deleting", t_r10_deleting},
            {"r10_silence_is_never_a_yes_for_what_cannot_be_undone_right", t_r10_right},
            {"r10_silence_is_never_a_yes_for_what_cannot_be_undone_text", t_r10_public_text},
            {"r10_silence_is_never_a_yes_when_the_asker_says_it_lasts", t_r10_what_the_asker_marks_as_lasting},
            {"r21_live_only_for_you_waits_for_ever", t_r21_live_only_for_you_waits_for_ever},
            {"an_approval_waits_for_ever", t_an_approval_waits_for_ever},
            {"r11_silence_goes_on_with_the_recommended_choice", t_r11_silence_goes_on_with_the_recommended_choice},
            {"what_waits_does_not_hide_what_is_due", t_what_waits_does_not_hide_what_is_due},
            {"silence_without_choices_is_no_yes", t_silence_without_choices_is_no_yes},
            {"a_question_back_or_later_starts_the_time_anew", t_a_question_back_or_later_starts_the_time_anew},
            {"nobody_settles_an_unknown_ask", t_nobody_settles_an_unknown_ask})
