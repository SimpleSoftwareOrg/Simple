#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/marks/usage_marks.h"

enum { CAPACITY = 4, TEXT_BYTES = 1024, OFFSET = 300, SIZE = 310, CHANGED = 50 };

static const usage_list_kind kind_rows[] = {{"rows", 1}, {"stream", 2}};
static const usage_list_kinds kinds = {kind_rows, 2};

static usage_source sources[CAPACITY];
static usage_mark numbers[CAPACITY];
static slotindex path_index;
static usage_marks marks = {{sources, &path_index, CAPACITY, 0, 0}, numbers, 0};
static char text[TEXT_BYTES];
static char content[TEXT_BYTES];
static size_t content_length;
static uint32_t opens;

static bool read_content(void *context, core_str_t path, usage_piece *piece) {
    (void)context;
    opens++;
    if (!core_str_eq(path, core_str_from_cstr("/a")) || piece->offset > content_length) return false;
    piece->length = content_length - (size_t)piece->offset;
    if (piece->length > piece->capacity) piece->length = piece->capacity;
    memcpy(piece->bytes, content + piece->offset, piece->length);
    return true;
}

static const usage_files files = {read_content, NULL};

static bool reads(const char *marks_text) {
    return usage_marks_read(&marks, core_str_from_cstr(marks_text), &kinds);
}

static usage_source file_now(void) {
    core_str_t none = {NULL, 0};
    return (usage_source){none, none, {"/a", 2}, 7, SIZE, CHANGED, 1};
}

static bool start(ctest_t *test) {
    usage_source source = file_now();
    usage_mark mark = {OFFSET, 0};
    core_buf_t written;
    size_t place;
    for (place = 0; place < sizeof content; place++) content[place] = (char)('a' + place % 23);
    content_length = sizeof content;
    CHECK(test, core_buf_init(&written, text, sizeof text));
    CHECK(test, usage_mark_seal(&mark, &files, source.path));
    usage_mark_write(&mark, &source, &kinds, &written);
    usage_marks_end(99, &written);
    opens = 0;
    return reads(text);
}

static usage_mark_use rule(const usage_source *now, uint64_t offset, ctest_t *test) {
    usage_mark mark;
    usage_mark_use use = usage_marks_rule(&marks, now, &files, &mark);
    CHECK_EQ_U64(test, mark.offset, offset);
    return use;
}

static void t_the_text_has_the_documented_form(ctest_t *test) {
    static const char expected[] = "stream\t-\t-\t7\t310\t50\t/a\nanswers\t99\n";
    CHECK(test, start(test));
    CHECK_EQ_U64(test, marks.files.count, 1);
    CHECK_EQ_U64(test, marks.answers_bytes, 99);
    CHECK_EQ_U64(test, numbers[0].offset, OFFSET);
    CHECK(test, strncmp(text, "300\t", 4) == 0);
    CHECK_EQ_STR(test, strstr(text, "stream"), expected);
    CHECK(test, reads("answers\t0\n"));
    CHECK_EQ_U64(test, marks.files.count, 0);
}

static void t_an_unchanged_file_is_not_opened(ctest_t *test) {
    usage_source now = file_now();
    CHECK(test, start(test));
    CHECK_EQ_U64(test, rule(&now, OFFSET, test), USAGE_MARK_SKIP);
    CHECK_EQ_U64(test, opens, 0);
}

static void t_a_larger_file_with_the_same_tail_goes_on(ctest_t *test) {
    usage_source now = file_now();
    CHECK(test, start(test));
    now.size++;
    CHECK_EQ_U64(test, rule(&now, OFFSET, test), USAGE_MARK_CONTINUE);
    now.changed_us++;
    CHECK_EQ_U64(test, rule(&now, OFFSET, test), USAGE_MARK_CONTINUE);
    content[OFFSET - USAGE_MARK_TAIL_BYTES - 1] = '!';
    content[OFFSET] = '!';
    CHECK_EQ_U64(test, rule(&now, OFFSET, test), USAGE_MARK_CONTINUE);
}

static void t_a_larger_file_with_another_tail_is_read_whole(ctest_t *test) {
    usage_source now = file_now();
    CHECK(test, start(test));
    now.size++;
    content[OFFSET - USAGE_MARK_TAIL_BYTES] = '!';
    CHECK_EQ_U64(test, rule(&now, 0, test), USAGE_MARK_WHOLE);
    CHECK(test, start(test));
    content[OFFSET - 1] = '!';
    CHECK_EQ_U64(test, rule(&now, 0, test), USAGE_MARK_WHOLE);
    CHECK(test, start(test));
    content_length = OFFSET - 1;
    CHECK_EQ_U64(test, rule(&now, 0, test), USAGE_MARK_WHOLE);
}

static void t_a_changed_file_that_did_not_grow_is_read_whole(ctest_t *test) {
    usage_source now = file_now();
    CHECK(test, start(test));
    now.changed_us++;
    CHECK_EQ_U64(test, rule(&now, 0, test), USAGE_MARK_WHOLE);
    now = file_now();
    now.size--;
    CHECK_EQ_U64(test, rule(&now, 0, test), USAGE_MARK_WHOLE);
}

static void t_another_file_of_the_same_name_is_read_whole(ctest_t *test) {
    usage_source now = file_now();
    CHECK(test, start(test));
    now.inode++;
    CHECK_EQ_U64(test, rule(&now, 0, test), USAGE_MARK_WHOLE);
    now = file_now();
    now.kind = 0;
    CHECK_EQ_U64(test, rule(&now, 0, test), USAGE_MARK_WHOLE);
    now = file_now();
    now.path = (core_str_t){"/b", 2};
    CHECK_EQ_U64(test, rule(&now, 0, test), USAGE_MARK_WHOLE);
}

static void t_a_damaged_text_is_refused_as_a_whole(ctest_t *test) {
    static const char good[] = "1\t2\tstream\t-\t-\t7\t10\t5\t/a\n";
    static const char *const wrong[] = {
        "",
        "answers\t5",
        "answers\t\n",
        "answers\t05\n",
        "answers\t5\n\n",
        "answers\t5\t\n",
        "\nanswers\t5\n",
        "11\t2\tstream\t-\t-\t7\t10\t5\t/a\nanswers\t5\n",
        "01\t2\tstream\t-\t-\t7\t10\t5\t/a\nanswers\t5\n",
        "1\t\tstream\t-\t-\t7\t10\t5\t/a\nanswers\t5\n",
        "1\t2\tother\t-\t-\t7\t10\t5\t/a\nanswers\t5\n",
        "1\t2\tstream\t-\t-\t7\t10\t5\t/a\n1\t2\tstream\t-\t-\t7\t10\t5\t/a\nanswers\t5\n",
        good,
    };
    uint32_t index;
    for (index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, start(test));
        CHECK(test, !reads(wrong[index]));
        CHECK_EQ_U64(test, marks.files.count, 0);
    }
    (void)snprintf(text, sizeof text, "%sanswers\t5\n", good);
    CHECK(test, reads(text));
}

CTEST_SUITE("usage_marks", {"the_text_has_the_documented_form", t_the_text_has_the_documented_form},
            {"an_unchanged_file_is_not_opened", t_an_unchanged_file_is_not_opened},
            {"a_larger_file_with_the_same_tail_goes_on", t_a_larger_file_with_the_same_tail_goes_on},
            {"a_larger_file_with_another_tail_is_read_whole", t_a_larger_file_with_another_tail_is_read_whole},
            {"a_changed_file_that_did_not_grow_is_read_whole", t_a_changed_file_that_did_not_grow_is_read_whole},
            {"another_file_of_the_same_name_is_read_whole", t_another_file_of_the_same_name_is_read_whole},
            {"a_damaged_text_is_refused_as_a_whole", t_a_damaged_text_is_refused_as_a_whole})
