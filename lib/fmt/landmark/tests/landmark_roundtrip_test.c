#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landmark/tests/landmark_kit.h"

enum { BUFFER_BYTES = LANDMARK_MESSAGE_BYTES + 2 };

static landmark_mark mark;
static landmark_mark seen;
static landmark_kit_output output;
static char output_room[BUFFER_BYTES];
static char large_message[BUFFER_BYTES];
static char break_paths[LANDMARK_BREAKS_MOST][32];
static char long_break_path[LANDMARK_PATH_BYTES + 1];
static core_buf_t output_buf;

static const char fixed_block[] =
    "Landing: 412 2/3\n"
    "Landing-change: 57.2\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";

static void check_roundtrip(ctest_t *test, const char *author_text, const char *expected_prefix) {
    core_str_t written = landmark_kit_write(&output, core_str_from_cstr(author_text), &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_FINE);
    CHECK(test, core_str_starts_with(written, core_str_from_cstr(expected_prefix)));
    core_str_t tail = {written.ptr + strlen(expected_prefix), written.len - strlen(expected_prefix)};
    CHECK(test, core_str_eq(tail, core_str_from_cstr(fixed_block)));
    landmark_refusal refusal = landmark_read(written, &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
}

static void t_write_and_read_roundtrip_messages(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    check_roundtrip(test, "add parser", "add parser\n\n");
    check_roundtrip(test, "add parser\n", "add parser\n\n");
    check_roundtrip(test, "add parser\n\n", "add parser\n\n");
    check_roundtrip(test, "add parser\n\n\n", "add parser\n\n\n");
    check_roundtrip(test, "add parser\r\n", "add parser\r\n\n");
    check_roundtrip(test, "add parser\r\n\r\n", "add parser\r\n\r\n");
}

static void t_empty_and_blank_line_messages(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    check_roundtrip(test, "", "\n");
    check_roundtrip(test, "\n", "\n");
    check_roundtrip(test, "\n\n", "\n\n");
    check_roundtrip(test, "add parser\n \n", "add parser\n \n");
}

static void t_other_trailers_at_end(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    const char *author =
        "add parser\n\n"
        "Signed-off-by: Alice <alice@example.invalid>\n"
        "Co-Authored-By: Bob <bob@example.invalid>";
    const char *prefix =
        "add parser\n\n"
        "Signed-off-by: Alice <alice@example.invalid>\n"
        "Co-Authored-By: Bob <bob@example.invalid>\n";
    check_roundtrip(test, author, prefix);
    const char *mixed =
        "add parser\n\n"
        "Signed-off-by: Alice <alice@example.invalid>\n"
        "Landing: 412 2/3\n"
        "Landing-change: 57.2\n"
        "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
        "Reviewed-by: Carol <carol@example.invalid>\n\n";
    landmark_refusal refusal = landmark_read(core_str_from_cstr(mixed), &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
}

static void t_the_block_joins_the_authors_trailers(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    check_roundtrip(test, "fix\n\nBy: x", "fix\n\nBy: x\n");
    check_roundtrip(test, "fix\n\nBy: x\n", "fix\n\nBy: x\n");
    check_roundtrip(test, "fix\n\nBy: x\n\n", "fix\n\nBy: x\n");
    check_roundtrip(test, "fix\n\nBy: x\n \n\n", "fix\n\nBy: x\n");
    check_roundtrip(test, "fix\r\n\r\nBy: x\r\n", "fix\r\n\r\nBy: x\r\n");
    check_roundtrip(test, "fix\n\nCo-By2: x\n  and more\n\ty\nBy: z\n", "fix\n\nCo-By2: x\n  and more\n\ty\nBy: z\n");
    check_roundtrip(test, "\nBy: x\n", "\nBy: x\n");
}

static void t_other_last_paragraphs_get_an_empty_line(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    check_roundtrip(test, "fix: something", "fix: something\n\n");
    check_roundtrip(test, "fix: something\nBy: x\n", "fix: something\nBy: x\n\n");
    check_roundtrip(test, "fix\n\nwords\nBy: x\n", "fix\n\nwords\nBy: x\n\n");
    check_roundtrip(test, "fix\n\nBy: x\nwords\n", "fix\n\nBy: x\nwords\n\n");
    check_roundtrip(test, "fix\n\n  By: x\n", "fix\n\n  By: x\n\n");
    check_roundtrip(test, "fix\n\nThe reason: x\n", "fix\n\nThe reason: x\n\n");
    check_roundtrip(test, "fix\n\n: x\n", "fix\n\n: x\n\n");
    check_roundtrip(test, "fix\n\nhttps://example.invalid/x\n", "fix\n\nhttps://example.invalid/x\n\n");
}

static void t_dropped_empty_lines_do_not_count(ctest_t *test) {
    static const char author[] = "fix\n\nBy: x\n";
    landmark_kit_fill_mark(&mark);
    memset(large_message, '\n', sizeof large_message);
    memcpy(large_message, author, strlen(author));
    core_str_t written = landmark_kit_write(&output, (core_str_t){large_message, LANDMARK_MESSAGE_BYTES}, &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_FINE);
    CHECK_EQ_U64(test, written.len, strlen(author) + strlen(fixed_block));
}

static void t_takes_back_and_multiple_changes(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    mark.takes_back = 398u;
    mark.change_count = 3u;
    mark.changes[1] = (landmark_change){57u, 1u};
    mark.changes[2] = (landmark_change){64u, 9u};
    core_str_t written = landmark_kit_write(&output, core_str_from_cstr("take back 398\n"), &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_FINE);
    CHECK(test, core_str_find(written, core_str_from_cstr("Landing-takes-back: 398\n")) != CORE_NPOS);
    CHECK(test, core_str_find(written, core_str_from_cstr("Landing-change: 64.9\n")) != CORE_NPOS);
    landmark_refusal refusal = landmark_read(written, &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
}

static void t_breaks_at_limit_and_changes_at_limit(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    mark.change_count = LANDMARK_CHANGES_MOST;
    for (uint32_t index = 0u; index < LANDMARK_CHANGES_MOST; index++) {
        mark.changes[index] = (landmark_change){index + 1u, 1u};
    }
    mark.break_count = LANDMARK_BREAKS_MOST;
    for (uint32_t index = 0u; index < LANDMARK_BREAKS_MOST; index++) {
        core_buf_t path_buf;
        (void)core_buf_init(&path_buf, break_paths[index], sizeof break_paths[index]);
        core_buf_put_str(&path_buf, core_str_from_cstr("lib/fmt/mod_"));
        core_buf_put_u64(&path_buf, index + 1u);
        mark.breaks[index] = core_buf_str(&path_buf);
    }
    core_str_t written = landmark_kit_write(&output, core_str_from_cstr("wide change"), &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_FINE);
    landmark_refusal refusal = landmark_read(written, &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
}

static void t_break_path_at_limit(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    memset(long_break_path, 'a', LANDMARK_PATH_BYTES);
    long_break_path[LANDMARK_PATH_BYTES] = '\0';
    mark.break_count = 1u;
    mark.breaks[0] = (core_str_t){long_break_path, LANDMARK_PATH_BYTES};
    core_str_t written = landmark_kit_write(&output, core_str_from_cstr("long path"), &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_FINE);
    landmark_refusal refusal = landmark_read(written, &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
}

static void t_message_at_and_above_limit(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    size_t block_len = strlen(fixed_block);
    size_t exact_body = LANDMARK_MESSAGE_BYTES - block_len - 2u;
    memset(large_message, 'a', sizeof large_message);
    (void)core_buf_init(&output_buf, output_room, LANDMARK_MESSAGE_BYTES + 1u);
    landmark_refusal refusal = landmark_write((core_str_t){large_message, exact_body}, &mark, &output_buf);
    core_str_t written = core_buf_str(&output_buf);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK_EQ_U64(test, written.len, LANDMARK_MESSAGE_BYTES);
    refusal = landmark_read(written, &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
    (void)landmark_kit_write(&output, (core_str_t){large_message, exact_body + 1u}, &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&output.buf), 0u);
    refusal = landmark_read((core_str_t){large_message, LANDMARK_MESSAGE_BYTES + 1u}, &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_TOO_LONG);
}

static void t_buffer_too_small_stays_unchanged(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    core_str_t author = core_str_from_cstr("note");
    size_t needed = 6u + strlen(fixed_block) + 6u;
    (void)core_buf_init(&output_buf, output_room, needed);
    core_buf_put_str(&output_buf, core_str_from_cstr("before"));
    landmark_refusal refusal = landmark_write(author, &mark, &output_buf);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_NO_ROOM);
    CHECK_EQ_STR(test, core_buf_cstr(&output_buf), "before");
    CHECK(test, !core_buf_overflow(&output_buf));
    (void)core_buf_init(&output_buf, output_room, needed + 1u);
    core_buf_put_str(&output_buf, core_str_from_cstr("before"));
    refusal = landmark_write(author, &mark, &output_buf);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&output_buf), needed);
    (void)core_buf_init(&output_buf, NULL, 0u);
    refusal = landmark_write(author, &mark, &output_buf);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_NO_ROOM);
}

static void t_maximum_uint32_numbers_roundtrip(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    mark.landing = UINT32_MAX;
    mark.place = UINT32_MAX;
    mark.total = UINT32_MAX;
    mark.takes_back = UINT32_MAX;
    mark.changes[0] = (landmark_change){UINT32_MAX, UINT32_MAX};
    core_str_t written = landmark_kit_write(&output, core_str_from_cstr("max numbers"), &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_FINE);
    landmark_refusal refusal = landmark_read(written, &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
}

CTEST_SUITE("landmark_roundtrip",
            {"write_and_read_roundtrip_messages", t_write_and_read_roundtrip_messages},
            {"empty_and_blank_line_messages", t_empty_and_blank_line_messages},
            {"other_trailers_at_end", t_other_trailers_at_end},
            {"the_block_joins_the_authors_trailers", t_the_block_joins_the_authors_trailers},
            {"other_last_paragraphs_get_an_empty_line", t_other_last_paragraphs_get_an_empty_line},
            {"dropped_empty_lines_do_not_count", t_dropped_empty_lines_do_not_count},
            {"takes_back_and_multiple_changes", t_takes_back_and_multiple_changes},
            {"breaks_at_limit_and_changes_at_limit", t_breaks_at_limit_and_changes_at_limit},
            {"break_path_at_limit", t_break_path_at_limit},
            {"message_at_and_above_limit", t_message_at_and_above_limit},
            {"buffer_too_small_stays_unchanged", t_buffer_too_small_stays_unchanged},
            {"maximum_uint32_numbers_roundtrip", t_maximum_uint32_numbers_roundtrip})
