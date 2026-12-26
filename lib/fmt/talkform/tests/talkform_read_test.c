#include "ctest/ctest.h"
#include "lib/fmt/talkform/tests/talkform_kit.h"

enum { LONGEST_TAIL = 3989 };

static talkform form;
static talkform_refusal why;
static talkform_kit_text made;
static talkform_kit_text written;

static void reads(ctest_t *test, core_str_t text) {
    CHECK(test, talkform_read(text, &form, &why));
    CHECK_EQ_U64(test, why.reason, TALKFORM_OK);
    CHECK_EQ_U64(test, why.line, 0);
}

static void refuses(ctest_t *test, core_str_t text, talkform_refusal wanted) {
    CHECK(test, !talkform_read(text, &form, &why));
    CHECK_EQ_U64(test, why.reason, wanted.reason);
    CHECK_EQ_U64(test, why.expected, wanted.expected);
    CHECK_EQ_U64(test, why.line, wanted.line);
    CHECK_EQ_U64(test, why.column, wanted.column);
    CHECK(test, talkform_kit_is_empty(&form));
}

static core_str_t with_value(talkform_kind kind, const char *old, const char *value) {
    return talkform_kit_changed(&made, (talkform_kit_change){kind, old, value, NULL});
}

static void t_each_kind_survives_writing_and_reading(ctest_t *test) {
    static const uint32_t lengths[TALKFORM_KINDS] = {0, 115, 106, 127, 39, 120};
    for (uint32_t kind = TALKFORM_INTERFACE; kind < TALKFORM_KINDS; kind++) {
        reads(test, core_str_from_cstr(talkform_kit_examples[kind]));
        CHECK_EQ_U64(test, form.kind, kind);
        (void)core_buf_init(&written.buf, written.room, sizeof written.room);
        CHECK(test, talkform_write(&form, &written.buf));
        CHECK_EQ_STR(test, core_buf_cstr(&written.buf), talkform_kit_examples[kind]);
        CHECK_EQ_U64(test, core_buf_len(&written.buf), lengths[kind]);
    }
}

static void t_a_question_is_read_into_its_parts(ctest_t *test) {
    reads(test, core_str_from_cstr(talkform_kit_examples[TALKFORM_QUESTION]));
    CHECK_EQ_U64(test, form.choice_count, 2);
    CHECK(test, core_str_eq(form.choices[0], core_str_from_cstr("yes")));
    CHECK(test, core_str_eq(form.choices[1], core_str_from_cstr("no")));
    CHECK_EQ_U64(test, form.default_choice, 2);
    CHECK_EQ_U64(test, form.minutes, 60);
    CHECK_EQ_U64(test, form.undo, TALKFORM_UNDO_NO);
    CHECK(test, core_str_eq(form.values[TALKFORM_WHAT], core_str_from_cstr("May the old table go?")));
    CHECK(test, core_str_eq(form.text, core_str_from_cstr("Nobody reads it since May.\n")));
    reads(test, core_str_from_cstr(talkform_kit_examples[TALKFORM_ANSWER]));
    CHECK_EQ_U64(test, form.question, 4711);
    CHECK_EQ_U64(test, form.choice_count, 1);
}

static void t_the_longest_message_is_4096_bytes(ctest_t *test) {
    (void)talkform_kit_changed(&made, (talkform_kit_change){TALKFORM_FINDING, NULL, NULL, "\n"});
    for (uint32_t count = 0; count < LONGEST_TAIL; count++) core_buf_put_char(&made.buf, 'a');
    core_str_t text = core_buf_str(&made.buf);
    CHECK_EQ_U64(test, text.len, 4096);
    reads(test, text);
    core_buf_put_char(&made.buf, 'a');
    refuses(test, core_buf_str(&made.buf), (talkform_refusal){TALKFORM_BAD_SIZE, TALKFORM_NO_FIELD, 6, 3990});
}

static core_str_t with_choices(uint32_t count) {
    (void)core_buf_init(&made.buf, made.room, sizeof made.room);
    core_buf_put_str(&made.buf, core_str_from_cstr("kind: question\nwhat: Which?\n"));
    for (uint32_t place = 1; place <= count; place++) {
        core_buf_put_str(&made.buf, core_str_from_cstr("choice: c"));
        core_buf_put_u64(&made.buf, place);
        core_buf_put_char(&made.buf, '\n');
    }
    core_buf_put_str(&made.buf, core_str_from_cstr("default: c1\nminutes: 5\nundo: yes\n"));
    return core_buf_str(&made.buf);
}

static void t_two_to_four_choices(ctest_t *test) {
    for (uint32_t count = TALKFORM_CHOICES_LEAST; count <= TALKFORM_CHOICES_MOST; count++) {
        reads(test, with_choices(count));
        CHECK_EQ_U64(test, form.choice_count, count);
        CHECK_EQ_U64(test, form.default_choice, 1);
        CHECK_EQ_U64(test, form.undo, TALKFORM_UNDO_YES);
    }
    refuses(test, with_choices(0), (talkform_refusal){TALKFORM_MISSING, TALKFORM_CHOICE, 3, 1});
    refuses(test, with_choices(1), (talkform_refusal){TALKFORM_MISSING, TALKFORM_CHOICE, 4, 1});
    refuses(test, with_choices(5), (talkform_refusal){TALKFORM_TOO_MANY, TALKFORM_DEFAULT, 7, 1});
}

static void t_five_minutes_to_seven_days(ctest_t *test) {
    static const char *const refused[] = {"4", "10081", "05", "5m", "-5", "99999999999999999999"};
    reads(test, with_value(TALKFORM_QUESTION, "60", "5"));
    CHECK_EQ_U64(test, form.minutes, 5);
    reads(test, with_value(TALKFORM_QUESTION, "60", "10080"));
    CHECK_EQ_U64(test, form.minutes, 10080);
    for (uint32_t place = 0; place < sizeof refused / sizeof refused[0]; place++) {
        refuses(test, with_value(TALKFORM_QUESTION, "60", refused[place]),
                (talkform_refusal){TALKFORM_BAD_NUMBER, TALKFORM_MINUTES, 6, 10});
    }
}

static void t_the_number_of_a_question(ctest_t *test) {
    static const char *const refused[] = {"0", "01", "9223372036854775808"};
    reads(test, with_value(TALKFORM_ANSWER, "4711", "1"));
    CHECK_EQ_U64(test, form.question, 1);
    reads(test, with_value(TALKFORM_ANSWER, "4711", "9223372036854775807"));
    CHECK_EQ_U64(test, form.question, INT64_MAX);
    for (uint32_t place = 0; place < sizeof refused / sizeof refused[0]; place++) {
        refuses(test, with_value(TALKFORM_ANSWER, "4711", refused[place]),
                (talkform_refusal){TALKFORM_BAD_NUMBER, TALKFORM_ASKED, 2, 11});
    }
}

static void t_free_text_may_say_anything(ctest_t *test) {
    reads(test, talkform_kit_changed(&made, (talkform_kit_change){TALKFORM_FINDING, NULL, NULL, "\nto: lead\n"}));
    CHECK(test, core_str_eq(form.text, core_str_from_cstr("to: lead\n")));
    reads(test, talkform_kit_changed(&made, (talkform_kit_change){TALKFORM_FINDING, NULL, NULL, "\n\n"}));
    CHECK(test, core_str_eq(form.text, core_str_from_cstr("\n")));
    reads(test, with_value(TALKFORM_FINDING, "twice", "zw\xC3\xB6lfmal"));
    reads(test, with_value(TALKFORM_FINDING, "twice", "\xE2\x9D\xA4\xEF\xB8\x8F"));
}

static void t_an_answer_may_be_words_only(ctest_t *test) {
    reads(test, talkform_kit_changed(&made, (talkform_kit_change){TALKFORM_ANSWER, "choice: no\n", NULL, "\nKeep it."}));
    CHECK_EQ_U64(test, form.choice_count, 0);
    CHECK(test, core_str_eq(form.text, core_str_from_cstr("Keep it.")));
    refuses(test, with_value(TALKFORM_ANSWER, "choice: no\n", NULL),
            (talkform_refusal){TALKFORM_NO_ANSWER, TALKFORM_CHOICE, 3, 1});
}

CTEST_SUITE("talkform_read",
            {"each_kind_survives_writing_and_reading", t_each_kind_survives_writing_and_reading},
            {"a_question_is_read_into_its_parts", t_a_question_is_read_into_its_parts},
            {"the_longest_message_is_4096_bytes", t_the_longest_message_is_4096_bytes},
            {"two_to_four_choices", t_two_to_four_choices},
            {"five_minutes_to_seven_days", t_five_minutes_to_seven_days},
            {"the_number_of_a_question", t_the_number_of_a_question},
            {"free_text_may_say_anything", t_free_text_may_say_anything},
            {"an_answer_may_be_words_only", t_an_answer_may_be_words_only})
