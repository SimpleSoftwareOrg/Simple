#include <string.h>

#include "apps/factory/loop/box/src/loopbox_parts.h"
#include "apps/factory/loop/read/looptext.h"
#include "ctest/ctest.h"

enum { LOOPBOX_SAID_TEXT = 16384, LOOPBOX_SAID_LINES = 100, LOOPBOX_SAID_LETTERS = 300 };

static const char loopbox_said_last[] = "CHECKS RED: size";
static loopbox loopbox_said_box;
static char loopbox_said_text[LOOPBOX_SAID_TEXT];

static bool loopbox_said_keeps(const char *words) {
    return strstr(loopbox_said_box.said, words) != NULL;
}

static void loopbox_said_fill(core_buf_t *into, size_t bytes) {
    for (size_t place = 1; place < bytes; place++) core_buf_put_char(into, 'x');
    core_buf_put_char(into, '\n');
}

static size_t loopbox_said_with(size_t bytes) {
    static const char head[] = "size: exit 1 | a\n";
    core_buf_t into;
    (void)core_buf_init(&into, loopbox_said_text, sizeof loopbox_said_text);
    looptext_put(&into, head);
    bytes -= strlen(head);
    for (; bytes > LOOPBOX_SAID_LETTERS; bytes -= LOOPBOX_SAID_LETTERS) loopbox_said_fill(&into, LOOPBOX_SAID_LETTERS);
    loopbox_said_fill(&into, bytes);
    looptext_put(&into, loopbox_said_last);
    loopbox_keep_said(&loopbox_said_box, core_buf_str(&into), true);
    return strlen(loopbox_said_box.said);
}

static void a_share_is_used_to_its_last_byte_and_not_over(ctest_t *test) {
    const size_t room = LOOPBOX_SAID_BYTES - 1u - sizeof loopbox_said_last;
    CHECK_EQ_U64(test, loopbox_said_with(room), LOOPBOX_SAID_BYTES - 1u);
    CHECK_EQ_U64(test, loopbox_said_with(room + 1u), LOOPBOX_SAID_BYTES - LOOPBOX_SAID_LETTERS);
    CHECK(test, loopbox_said_keeps("size: exit 1 | a\n") && loopbox_said_keeps(loopbox_said_last));
}

static void an_indented_line_is_no_name(ctest_t *test) {
    core_buf_t into;
    (void)core_buf_init(&into, loopbox_said_text, sizeof loopbox_said_text);
    looptext_put(&into, "size: exit 1 | a\n    first: exit 2 | of the log\n");
    for (uint32_t line = 0; line < LOOPBOX_SAID_LINES; line++) looptext_put(&into, "    step: exit 2 | of the log\n");
    looptext_put(&into, "    the reason\nCHECKS RED: size");
    loopbox_keep_said(&loopbox_said_box, core_buf_str(&into), true);
    CHECK(test, loopbox_said_keeps("    the reason\n") && !loopbox_said_keeps("first:"));
}

static void a_long_line_is_cut_between_letters(ctest_t *test) {
    core_buf_t into;
    (void)core_buf_init(&into, loopbox_said_text, sizeof loopbox_said_text);
    looptext_put(&into, "size: exit 1 | ");
    for (uint32_t letter = 0; letter < LOOPBOX_SAID_LETTERS; letter++) looptext_put(&into, "\xd0\xb0");
    looptext_put(&into, "\nCHECKS RED: size");
    loopbox_keep_said(&loopbox_said_box, core_buf_str(&into), true);
    CHECK(test, looptext_whole(core_str_from_cstr(loopbox_said_box.said)));
    CHECK(test, loopbox_said_keeps("size: exit 1 | \xd0\xb0"));
}

static void a_failed_test_is_named_also_when_a_longer_name_failed(ctest_t *test) {
    core_buf_t into;
    (void)core_buf_init(&into, loopbox_said_text, sizeof loopbox_said_text);
    looptext_put(&into, "unit: exit 1 | a\n    FAIL button_two\n    FAIL button\n    FAIL button\n");
    for (uint32_t line = 0; line < LOOPBOX_SAID_LINES; line++) looptext_put(&into, "    some other words of the log\n");
    looptext_put(&into, "CHECKS RED: unit");
    loopbox_keep_said(&loopbox_said_box, core_buf_str(&into), true);
    CHECK(test, loopbox_said_keeps("    FAIL button_two\n    FAIL button\n    some other"));
}

static void a_note_is_left_out_of_a_red_answer_only(ctest_t *test) {
    static const char said[] = "unit: exit 1 | a\n    note: two pictures are the same\n    FAIL button\n    notebook is empty\n      note: 5\nCHECKS RED: unit";
    loopbox_keep_said(&loopbox_said_box, core_str_from_cstr(said), true);
    CHECK(test, !loopbox_said_keeps("two pictures"));
    CHECK(test, loopbox_said_keeps("unit: exit 1 | a\n    FAIL button\n    notebook is empty\n      note: 5\nCHECKS RED: unit"));
    loopbox_keep_said(&loopbox_said_box, core_str_from_cstr(said), false);
    CHECK(test, loopbox_said_keeps("    note: two pictures are the same\n"));
}

CTEST_SUITE("loopbox_said", {"a_share_is_used_to_its_last_byte_and_not_over", a_share_is_used_to_its_last_byte_and_not_over},
            {"an_indented_line_is_no_name", an_indented_line_is_no_name},
            {"a_long_line_is_cut_between_letters", a_long_line_is_cut_between_letters},
            {"a_failed_test_is_named_also_when_a_longer_name_failed", a_failed_test_is_named_also_when_a_longer_name_failed},
            {"a_note_is_left_out_of_a_red_answer_only", a_note_is_left_out_of_a_red_answer_only})
