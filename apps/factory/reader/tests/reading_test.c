#include "apps/factory/reader/reading.h"

#include <string.h>

#include "ctest/ctest.h"

enum { TEXT_BYTES = 1024 };

static const char own_base[] = "4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d";
static const char other_base[] = "4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1e";
static const char own_patch[] = "3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c";
static const char other_patch[] = "af1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c";
static const char approve[] = "verdict approve\nend 0\n";
static const char repair[] = "verdict repair\nmust lib/door/entry.c 12 A used ticket gets in twice.\nnote lib/door/README.md 0 No limit is named.\nend 2\n";

typedef struct reading_case {
    const char *facts;
    const char *base;
    const char *patch;
    const char *said;
    reading_code code;
} reading_case;

typedef struct reading_said {
    char text[TEXT_BYTES];
    char answer[READING_ANSWER_BYTES];
    reading_code code;
} reading_said;

static void put_reading(core_buf_t *text, const char *facts) {
    const char *const parts[] = {"reading 1\nbase ", own_base, "\npatch ", own_patch, "\n", facts};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) core_buf_put_str(text, core_str_from_cstr(parts[index]));
}

static const reading_said *ask(ctest_t *test, const reading_case *row, bool whole) {
    static findingform form;
    static reading_said room;
    reading_said *said = &room;
    core_buf_t text;
    core_buf_t answer;
    memset(said, 0, sizeof *said);
    CHECK(test, core_buf_init(&text, said->text, sizeof said->text));
    CHECK(test, core_buf_init(&answer, said->answer, sizeof said->answer));
    if (whole) {
        put_reading(&text, row->facts);
    } else {
        core_buf_put_str(&text, core_str_from_cstr(row->facts));
    }
    CHECK(test, !core_buf_overflow(&text));
    const reading_words words = {core_str_from_cstr(row->base), core_str_from_cstr(row->patch), {text.data, text.len}};
    said->code = reading_answer(&form, &words, &answer);
    return said;
}

static void check_case(ctest_t *test, const reading_case *row, bool whole) {
    const reading_said *said = ask(test, row, whole);
    CHECK_EQ_I64(test, said->code, row->code);
    CHECK_EQ_STR(test, said->answer, row->said);
}

static void t_a_yes_holds_for_its_own_change_alone(ctest_t *test) {
    const reading_case rows[] = {
        {approve, own_base, own_patch, "approved\n", READING_APPROVED},
        {approve, other_base, own_patch, "other change\n", READING_OTHER_CHANGE},
        {approve, own_base, other_patch, "other change\n", READING_OTHER_CHANGE},
        {repair, own_base, other_patch, "other change\n", READING_OTHER_CHANGE},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_case(test, &rows[index], true);
}

static void t_a_no_gives_the_words_for_the_author(ctest_t *test) {
    const reading_case row = {repair, own_base, own_patch, "", READING_MUST_REPAIR};
    const reading_said *said = ask(test, &row, true);
    CHECK_EQ_I64(test, said->code, READING_MUST_REPAIR);
    CHECK(test, strstr(said->answer, "lib/door/entry.c") != NULL);
    CHECK(test, strstr(said->answer, "A used ticket gets in twice.") != NULL);
    CHECK(test, strstr(said->answer, "No limit is named.") == NULL);
}

static void t_free_text_is_no_verdict(ctest_t *test) {
    const reading_case empty = {"", own_base, own_patch, "did not say: reason 1, line 0\n", READING_NOT_SAID};
    const reading_case praise = {"All is well, I approve.\n", own_base, own_patch, "did not say: reason 4, line 1\n", READING_NOT_SAID};
    const reading_case cut = {"verdict approve\n", own_base, own_patch, "did not say: reason 3, line 5\n", READING_NOT_SAID};
    const reading_case both = {"verdict approve\nmust - 0 It fails.\nend 1\n", own_base, own_patch, "did not say: reason 12, line 4\n", READING_NOT_SAID};
    check_case(test, &empty, false);
    check_case(test, &praise, false);
    check_case(test, &cut, true);
    check_case(test, &both, true);
}

static void t_a_wrong_hash_is_refused(ctest_t *test) {
    const reading_case rows[] = {
        {approve, "", own_patch, "", READING_WRONG_WORDS},
        {approve, "4B1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d", own_patch, "", READING_WRONG_WORDS},
        {approve, own_patch, own_patch, "", READING_WRONG_WORDS},
        {approve, own_base, own_base, "", READING_WRONG_WORDS},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_case(test, &rows[index], true);
}

CTEST_SUITE("factory_reading", {"a_yes_holds_for_its_own_change_alone", t_a_yes_holds_for_its_own_change_alone},
            {"a_no_gives_the_words_for_the_author", t_a_no_gives_the_words_for_the_author},
            {"free_text_is_no_verdict", t_free_text_is_no_verdict}, {"a_wrong_hash_is_refused", t_a_wrong_hash_is_refused})
