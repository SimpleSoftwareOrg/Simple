#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/designform/tests/designform_kit.h"

static designform form;
static designform_refusal why;
static kit_text written;

static designform_line *start(ctest_t *test, designform_kind kind, designform_word word) {
    CHECK(test, designform_read(kit_example(kind), &form, &why));
    (void)core_buf_init(&written.buf, written.room, sizeof written.room);
    core_buf_put_str(&written.buf, core_str_from_cstr("before"));
    for (uint32_t place = 0; place < form.count; place++) {
        if (form.lines[place].word == word) return &form.lines[place];
    }
    CHECK(test, false);
    return &form.lines[0];
}

static void writes_nothing(ctest_t *test) {
    CHECK(test, !designform_write(&form, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "before");
    CHECK(test, !core_buf_overflow(&written.buf));
}

static void t_a_text_with_a_new_line_is_not_written(ctest_t *test) {
    start(test, DESIGNFORM_CARD, DESIGNFORM_GOAL)->text = core_str_from_cstr("a\nrule R9 b");
    writes_nothing(test);
    start(test, DESIGNFORM_SET, DESIGNFORM_FILE)->name = core_str_from_cstr("a\nfile b");
    writes_nothing(test);
    start(test, DESIGNFORM_CARD, DESIGNFORM_GOAL)->text = core_str_from_cstr("a ");
    writes_nothing(test);
    start(test, DESIGNFORM_CARD, DESIGNFORM_WHEN)->text = core_str_from_cstr("a=1 ");
    writes_nothing(test);
}

static void t_a_mark_that_was_not_set_is_not_written(ctest_t *test) {
    start(test, DESIGNFORM_TREE, DESIGNFORM_PART)->screen = DESIGNFORM_NOT_SAID;
    writes_nothing(test);
    start(test, DESIGNFORM_TREE, DESIGNFORM_PART)->risk = 4;
    writes_nothing(test);
    start(test, DESIGNFORM_TREE, DESIGNFORM_PART)->name = (core_str_t){0};
    writes_nothing(test);
    start(test, DESIGNFORM_TREE, DESIGNFORM_PART)->text = (core_str_t){NULL, 3};
    writes_nothing(test);
}

static void t_a_line_of_another_kind_is_not_written(ctest_t *test) {
    start(test, DESIGNFORM_CARD, DESIGNFORM_WHERE)->word = DESIGNFORM_KEEPS;
    writes_nothing(test);
    start(test, DESIGNFORM_CARD, DESIGNFORM_WHERE)->word = DESIGNFORM_GIVEN;
    writes_nothing(test);
    start(test, DESIGNFORM_CARD, DESIGNFORM_WHERE)->word = DESIGNFORM_WORDS;
    writes_nothing(test);
}

static void t_a_form_out_of_range_is_not_written(ctest_t *test) {
    (void)start(test, DESIGNFORM_CARD, DESIGNFORM_WHERE);
    form.count = DESIGNFORM_LINES + 1;
    writes_nothing(test);
    memset(&form, 0, sizeof form);
    writes_nothing(test);
    CHECK(test, !designform_write(NULL, &written.buf));
    CHECK(test, !designform_write(&form, NULL));
}

static void t_a_buffer_that_is_too_small_stays_as_it_was(ctest_t *test) {
    core_str_t text = kit_example(DESIGNFORM_CARD);
    CHECK(test, designform_read(text, &form, &why));
    (void)core_buf_init(&written.buf, written.room, text.len);
    CHECK(test, !designform_write(&form, &written.buf));
    CHECK(test, core_buf_len(&written.buf) == 0 && !core_buf_overflow(&written.buf));
    (void)core_buf_init(&written.buf, written.room, text.len + 1u);
    CHECK(test, designform_write(&form, &written.buf));
    CHECK_EQ_U64(test, core_buf_len(&written.buf), text.len);
}

CTEST_SUITE("designform_write",
            {"a_text_with_a_new_line_is_not_written", t_a_text_with_a_new_line_is_not_written},
            {"a_mark_that_was_not_set_is_not_written", t_a_mark_that_was_not_set_is_not_written},
            {"a_line_of_another_kind_is_not_written", t_a_line_of_another_kind_is_not_written},
            {"a_form_out_of_range_is_not_written", t_a_form_out_of_range_is_not_written},
            {"a_buffer_that_is_too_small_stays_as_it_was", t_a_buffer_that_is_too_small_stays_as_it_was})
