#include "ctest/ctest.h"
#include "lib/fmt/talkform/tests/talkform_kit.h"

enum { SMALL_ROOM = 30 };

static talkform form;
static talkform_refusal why;
static talkform_kit_text written;

static void start(ctest_t *test, talkform_kind kind, size_t room) {
    CHECK(test, talkform_read(core_str_from_cstr(talkform_kit_examples[kind]), &form, &why));
    CHECK(test, core_buf_init(&written.buf, written.room, room));
}

static void writes_nothing(ctest_t *test) {
    CHECK(test, !talkform_write(&form, &written.buf));
    CHECK_EQ_U64(test, core_buf_len(&written.buf), 0);
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "");
    CHECK(test, !core_buf_overflow(&written.buf));
}

static void t_a_buffer_that_is_too_small_stays_as_it_was(ctest_t *test) {
    start(test, TALKFORM_QUESTION, 128);
    CHECK(test, talkform_write(&form, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), talkform_kit_examples[TALKFORM_QUESTION]);
    start(test, TALKFORM_QUESTION, 127);
    writes_nothing(test);
    core_buf_put_char(&written.buf, 'x');
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "x");
    CHECK(test, core_buf_init(&written.buf, NULL, 0));
    writes_nothing(test);
}

static void t_a_message_goes_behind_what_is_there(ctest_t *test) {
    start(test, TALKFORM_ANSWER, sizeof written.room);
    core_buf_put_char(&written.buf, 'x');
    CHECK(test, talkform_write(&form, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "xkind: answer\nquestion: 4711\nchoice: no\n");
    start(test, TALKFORM_ANSWER, SMALL_ROOM);
    core_buf_put_char(&written.buf, 'x');
    CHECK(test, !talkform_write(&form, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "x");
}

static void t_a_buffer_that_overflowed_is_left_alone(ctest_t *test) {
    start(test, TALKFORM_ANSWER, 2);
    core_buf_put_str(&written.buf, core_str_from_cstr("abc"));
    CHECK(test, !talkform_write(&form, &written.buf));
    CHECK(test, core_buf_overflow(&written.buf));
}

static void t_a_value_cannot_bring_lines_of_its_own(ctest_t *test) {
    start(test, TALKFORM_INTERFACE, sizeof written.room);
    form.values[TALKFORM_NAME] = core_str_from_cstr("a\nold: b\nnew: c\n\nx");
    writes_nothing(test);
}

static void t_what_cannot_be_read_is_not_written(ctest_t *test) {
    start(test, TALKFORM_FINDING, sizeof written.room);
    form.kind = TALKFORM_NO_KIND;
    writes_nothing(test);
    form.kind = TALKFORM_KINDS;
    writes_nothing(test);
    start(test, TALKFORM_FINDING, sizeof written.room);
    form.values[TALKFORM_WHERE] = (core_str_t){0};
    writes_nothing(test);
    start(test, TALKFORM_FINDING, sizeof written.room);
    form.values[TALKFORM_WHAT] = (core_str_t){NULL, 3};
    writes_nothing(test);
    start(test, TALKFORM_FINDING, sizeof written.room);
    form.values[TALKFORM_DONE] = core_str_from_cstr("a");
    writes_nothing(test);
    start(test, TALKFORM_ANSWER, sizeof written.room);
    form.minutes = TALKFORM_MINUTES_LEAST;
    writes_nothing(test);
}

static void t_a_question_out_of_range_is_not_written(ctest_t *test) {
    start(test, TALKFORM_QUESTION, sizeof written.room);
    form.choice_count = TALKFORM_CHOICES_MOST + 1;
    writes_nothing(test);
    form.choice_count = UINT32_MAX;
    writes_nothing(test);
    start(test, TALKFORM_QUESTION, sizeof written.room);
    form.default_choice = 0;
    writes_nothing(test);
    form.default_choice = 3;
    writes_nothing(test);
    form.default_choice = UINT32_MAX;
    writes_nothing(test);
    start(test, TALKFORM_QUESTION, sizeof written.room);
    form.undo = TALKFORM_UNDO_NOT_ASKED;
    writes_nothing(test);
    form.undo = (talkform_undo)3;
    writes_nothing(test);
    start(test, TALKFORM_QUESTION, sizeof written.room);
    form.minutes = TALKFORM_MINUTES_LEAST - 1;
    writes_nothing(test);
}

static void t_each_field_has_its_word(ctest_t *test) {
    static const char *const words[TALKFORM_FIELDS] = {"",       "kind",    "where",   "name", "old",      "new",  "what", "how",
                                                       "choice", "default", "minutes", "undo", "question", "done", "open", "failed"};
    for (uint32_t field = 0; field < TALKFORM_FIELDS; field++) {
        CHECK_EQ_STR(test, talkform_field_word((talkform_field)field), words[field]);
    }
    CHECK_EQ_STR(test, talkform_field_word(TALKFORM_FIELDS), "");
}

CTEST_SUITE("talkform_write",
            {"a_buffer_that_is_too_small_stays_as_it_was", t_a_buffer_that_is_too_small_stays_as_it_was},
            {"a_message_goes_behind_what_is_there", t_a_message_goes_behind_what_is_there},
            {"a_buffer_that_overflowed_is_left_alone", t_a_buffer_that_overflowed_is_left_alone},
            {"a_value_cannot_bring_lines_of_its_own", t_a_value_cannot_bring_lines_of_its_own},
            {"what_cannot_be_read_is_not_written", t_what_cannot_be_read_is_not_written},
            {"a_question_out_of_range_is_not_written", t_a_question_out_of_range_is_not_written},
            {"each_field_has_its_word", t_each_field_has_its_word})
