#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landmark/tests/landmark_kit.h"

enum { BUFFER_BYTES = LANDMARK_MESSAGE_BYTES + 2 };

static landmark_mark mark;
static landmark_mark seen;
static landmark_kit_output output;
static char build_room[BUFFER_BYTES];
static char break_paths[LANDMARK_BREAKS_MOST][32];
static char long_break_path[LANDMARK_PATH_BYTES + 2];
static core_buf_t build_buf;

static const char good_block[] =
    "Landing: 412 2/3\n"
    "Landing-change: 57.2\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";

static void check_read_refused(ctest_t *test, const char *text, landmark_fault fault, uint32_t line) {
    landmark_refusal refusal;
    memset(&seen, 1, sizeof seen);
    refusal = landmark_read(core_str_from_cstr(text), &seen);
    CHECK_EQ_U64(test, refusal.fault, fault);
    CHECK_EQ_U64(test, refusal.line, line);
    CHECK_EQ_U64(test, seen.landing, 0u);
    CHECK_EQ_U64(test, seen.change_count, 0u);
    CHECK_EQ_U64(test, seen.break_count, 0u);
}

static void t_a_message_that_brings_its_own_proof_is_refused(ctest_t *test) {
    typedef struct bad_case {
        const char *text;
        uint32_t line;
    } bad_case;
    static const bad_case cases[] = {
        {"Landing: 1 1/1\nadd thing", 1u},
        {"add thing\n\nLanding: 1 1/1\n\nmore words", 3u},
        {"add thing\n\nLanding-change: 2.1", 3u},
        {"add thing\n\nLANDING-QUESTION: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", 3u},
        {"add thing\n\nlanding: 1 1/1", 3u},
        {"add thing\n\nLaNdInG-takes-back: 9", 3u},
        {"add thing\n\nLanding   : 1 1/1", 3u},
        {"add thing\n\nLanding-breaks: lib/foo", 3u},
    };
    landmark_kit_fill_mark(&mark);
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        (void)landmark_kit_write(&output, core_str_from_cstr(cases[index].text), &mark);
        CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_MESSAGE_HAS_LANDING);
        CHECK_EQ_U64(test, output.refusal.line, cases[index].line);
        CHECK_EQ_U64(test, core_buf_len(&output.buf), 0u);
    }
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr("Landing: 9 1/1\n\n"));
    core_buf_put_str(&build_buf, core_str_from_cstr(good_block));
    check_read_refused(test, core_buf_cstr(&build_buf), LANDMARK_MESSAGE_HAS_LANDING, 1u);
}

static void t_missing_duplicate_and_unknown_lines(ctest_t *test) {
    check_read_refused(test, "only a note\n", LANDMARK_NO_BLOCK, 0u);
    check_read_refused(test, "\n\n", LANDMARK_NO_BLOCK, 0u);
    check_read_refused(test,
                       "Landing-change: 57.2\n"
                       "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
                       LANDMARK_MISSING_LANDING, 0u);
    check_read_refused(test,
                       "Landing: 412 2/3\n"
                       "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
                       LANDMARK_MISSING_CHANGE, 0u);
    check_read_refused(test, "Landing: 412 2/3\nLanding-change: 57.2\n", LANDMARK_MISSING_QUESTION, 0u);
    check_read_refused(test, "Landing: 412 2/3\nLanding: 412 2/3\n", LANDMARK_LANDING_TWICE, 2u);
    check_read_refused(test, "Landing: 412 2/3\nLanding-change: 57.2\nLanding-change: 57.2\n",
                       LANDMARK_CHANGE_TWICE, 3u);
    check_read_refused(test,
                       "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
                       "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
                       LANDMARK_QUESTION_TWICE, 2u);
    check_read_refused(test, "Landing-takes-back: 1\nLanding-takes-back: 2\n", LANDMARK_TAKES_BACK_TWICE, 2u);
    check_read_refused(test, "LANDING: 412 2/3\n", LANDMARK_UNKNOWN_LINE, 1u);
    check_read_refused(test, "Landing : 412 2/3\n", LANDMARK_UNKNOWN_LINE, 1u);
    check_read_refused(test, "Landing-other: 1\n", LANDMARK_UNKNOWN_LINE, 1u);
}

static void t_bad_values_in_read(ctest_t *test) {
    check_read_refused(test, "Landing: 0 1/1\n", LANDMARK_BAD_LANDING, 1u);
    check_read_refused(test, "Landing: 04 1/1\n", LANDMARK_BAD_LANDING, 1u);
    check_read_refused(test, "Landing: 4 3/2\n", LANDMARK_BAD_LANDING, 1u);
    check_read_refused(test, "Landing: 4 1/2 extra\n", LANDMARK_BAD_LANDING, 1u);
    check_read_refused(test, "Landing: 4294967296 1/1\n", LANDMARK_BAD_LANDING, 1u);
    check_read_refused(test, "Landing-change: 0.1\n", LANDMARK_BAD_CHANGE, 1u);
    check_read_refused(test, "Landing-change: 1.0\n", LANDMARK_BAD_CHANGE, 1u);
    check_read_refused(test, "Landing-change: 1\n", LANDMARK_BAD_CHANGE, 1u);
    check_read_refused(test, "Landing-change: 1.2x\n", LANDMARK_BAD_CHANGE, 1u);
    check_read_refused(test, "Landing-question: sha1:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
                       LANDMARK_BAD_QUESTION, 1u);
    check_read_refused(test, "Landing-question: sha256:0123456789abcdef\n", LANDMARK_BAD_QUESTION, 1u);
    check_read_refused(test,
                       "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcde\n",
                       LANDMARK_BAD_QUESTION, 1u);
    check_read_refused(test,
                       "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0\n",
                       LANDMARK_BAD_QUESTION, 1u);
    check_read_refused(test,
                       "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdeg\n",
                       LANDMARK_BAD_QUESTION, 1u);
    check_read_refused(test,
                       "Landing-question: sha256:0123456789ABCDEF0123456789abcdef0123456789abcdef0123456789abcdef\n",
                       LANDMARK_BAD_QUESTION, 1u);
    check_read_refused(test, "Landing-takes-back: 0\n", LANDMARK_BAD_TAKES_BACK, 1u);
    check_read_refused(test, "Landing-takes-back: 03\n", LANDMARK_BAD_TAKES_BACK, 1u);
}

static const char *const bad_break_paths[] = {
    "",
    "..",
    "../outside",
    "lib/../outside",
    "lib/..",
    "/abs/path",
    "lib/path/",
    "lib//path",
    ".",
    "lib/./path",
    "lib\\path",
    "lib/bad\tpath",
};

static void t_breaks_over_limit_and_duplicate(ctest_t *test) {
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr(good_block));
    for (uint32_t index = 0u; index <= LANDMARK_BREAKS_MOST; index++) {
        core_buf_put_str(&build_buf, core_str_from_cstr("Landing-breaks: lib/p"));
        core_buf_put_u64(&build_buf, index + 1u);
        core_buf_put_char(&build_buf, '\n');
    }
    check_read_refused(test, core_buf_cstr(&build_buf), LANDMARK_TOO_MANY_BREAKS, 36u);
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr(good_block));
    core_buf_put_str(&build_buf, core_str_from_cstr("Landing-breaks: lib/same\nLanding-breaks: lib/same\n"));
    check_read_refused(test, core_buf_cstr(&build_buf), LANDMARK_BREAK_TWICE, 5u);
}

static void t_breaks_bad_paths_refused(ctest_t *test) {
    for (size_t index = 0u; index < sizeof bad_break_paths / sizeof bad_break_paths[0]; index++) {
        (void)core_buf_init(&build_buf, build_room, sizeof build_room);
        core_buf_put_str(&build_buf, core_str_from_cstr("note\n\n"));
        core_buf_put_str(&build_buf, core_str_from_cstr(good_block));
        core_buf_put_str(&build_buf, core_str_from_cstr("Landing-breaks: "));
        core_buf_put_str(&build_buf, core_str_from_cstr(bad_break_paths[index]));
        core_buf_put_char(&build_buf, '\n');
        check_read_refused(test, core_buf_cstr(&build_buf), LANDMARK_BAD_BREAK, 6u);
    }
}

static void check_write_refused(ctest_t *test, landmark_fault fault, uint32_t line) {
    (void)landmark_kit_write(&output, core_str_from_cstr("ok"), &mark);
    CHECK_EQ_U64(test, output.refusal.fault, fault);
    CHECK_EQ_U64(test, output.refusal.line, line);
}

static void t_write_refuses_bad_breaks(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    mark.break_count = 1u;
    mark.breaks[0] = core_str_from_cstr("lib/a\nlib/b");
    check_write_refused(test, LANDMARK_BAD_BREAK, 1u);
    mark.breaks[0] = core_str_from_cstr("lib/../b");
    check_write_refused(test, LANDMARK_BAD_BREAK, 1u);
    mark.break_count = 2u;
    mark.breaks[0] = core_str_from_cstr("lib/dup");
    mark.breaks[1] = core_str_from_cstr("lib/dup");
    check_write_refused(test, LANDMARK_BREAK_TWICE, 2u);
    for (uint32_t index = 0u; index < LANDMARK_BREAKS_MOST; index++) {
        core_buf_t path_buf;
        (void)core_buf_init(&path_buf, break_paths[index], sizeof break_paths[index]);
        core_buf_put_str(&path_buf, core_str_from_cstr("lib/b"));
        core_buf_put_u64(&path_buf, index + 1u);
        mark.breaks[index] = core_buf_str(&path_buf);
    }
    mark.break_count = LANDMARK_BREAKS_MOST + 1u;
    check_write_refused(test, LANDMARK_TOO_MANY_BREAKS, LANDMARK_BREAKS_MOST + 1u);
}

static void t_break_path_over_limit_refused(ctest_t *test) {
    memset(long_break_path, 'a', LANDMARK_PATH_BYTES + 1u);
    long_break_path[LANDMARK_PATH_BYTES + 1u] = '\0';
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr("note\n\n"));
    core_buf_put_str(&build_buf, core_str_from_cstr(good_block));
    core_buf_put_str(&build_buf, core_str_from_cstr("Landing-breaks: "));
    core_buf_put_str(&build_buf, (core_str_t){long_break_path, LANDMARK_PATH_BYTES + 1u});
    core_buf_put_char(&build_buf, '\n');
    check_read_refused(test, core_buf_cstr(&build_buf), LANDMARK_BAD_BREAK, 6u);
    landmark_kit_fill_mark(&mark);
    mark.break_count = 1u;
    mark.breaks[0] = (core_str_t){long_break_path, LANDMARK_PATH_BYTES + 1u};
    check_write_refused(test, LANDMARK_BAD_BREAK, 1u);
}

static void t_write_refuses_bad_mark_and_arguments(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    mark.place = 4u;
    check_write_refused(test, LANDMARK_BAD_LANDING, 0u);
    landmark_kit_fill_mark(&mark);
    mark.change_count = 0u;
    check_write_refused(test, LANDMARK_MISSING_CHANGE, 0u);
    landmark_kit_fill_mark(&mark);
    mark.change_count = LANDMARK_CHANGES_MOST + 1u;
    check_write_refused(test, LANDMARK_TOO_MANY_CHANGES, LANDMARK_CHANGES_MOST + 1u);
    landmark_kit_fill_mark(&mark);
    mark.change_count = 2u;
    mark.changes[1] = mark.changes[0];
    check_write_refused(test, LANDMARK_CHANGE_TWICE, 2u);
    landmark_kit_fill_mark(&mark);
    CHECK_EQ_U64(test, landmark_write(core_str_from_cstr("ok"), NULL, &output.buf).fault, LANDMARK_BAD_ARGUMENT);
    CHECK_EQ_U64(test, landmark_write(core_str_from_cstr("ok"), &mark, NULL).fault, LANDMARK_BAD_ARGUMENT);
    CHECK_EQ_U64(test, landmark_write((core_str_t){NULL, 1u}, &mark, &output.buf).fault, LANDMARK_BAD_ARGUMENT);
    CHECK_EQ_U64(test, landmark_read(core_str_from_cstr("ok"), NULL).fault, LANDMARK_BAD_ARGUMENT);
    memset(&seen, 1, sizeof seen);
    CHECK_EQ_U64(test, landmark_read((core_str_t){NULL, 1u}, &seen).fault, LANDMARK_BAD_ARGUMENT);
    CHECK_EQ_U64(test, seen.landing, 0u);
    CHECK_EQ_U64(test, seen.change_count, 0u);
    CHECK_EQ_U64(test, seen.break_count, 0u);
    CHECK_EQ_STR(test, landmark_fault_text(LANDMARK_MESSAGE_HAS_LANDING), "message has landing line");
    CHECK_EQ_STR(test, landmark_fault_text((landmark_fault)99), "unknown fault");
}

static void t_too_many_changes_on_read(ctest_t *test) {
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr("Landing: 1 1/1\n"));
    for (uint32_t index = 0u; index <= LANDMARK_CHANGES_MOST; index++) {
        core_buf_put_str(&build_buf, core_str_from_cstr("Landing-change: "));
        core_buf_put_u64(&build_buf, index + 1u);
        core_buf_put_str(&build_buf, core_str_from_cstr(".1\n"));
    }
    check_read_refused(test, core_buf_cstr(&build_buf), LANDMARK_TOO_MANY_CHANGES, 18u);
}

static void t_allowed_line_not_starting_with_landing(ctest_t *test) {
    landmark_kit_fill_mark(&mark);
    core_str_t written =
        landmark_kit_write(&output, core_str_from_cstr("Landin: short\nNot a Landing: 1 1/1\n"), &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_FINE);
    landmark_refusal refusal = landmark_read(written, &seen);
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
}

CTEST_SUITE("landmark_refusal",
            {"a_message_that_brings_its_own_proof_is_refused", t_a_message_that_brings_its_own_proof_is_refused},
            {"missing_duplicate_and_unknown_lines", t_missing_duplicate_and_unknown_lines},
            {"bad_values_in_read", t_bad_values_in_read},
            {"breaks_over_limit_and_duplicate", t_breaks_over_limit_and_duplicate},
            {"breaks_bad_paths_refused", t_breaks_bad_paths_refused},
            {"write_refuses_bad_breaks", t_write_refuses_bad_breaks},
            {"break_path_over_limit_refused", t_break_path_over_limit_refused},
            {"write_refuses_bad_mark_and_arguments", t_write_refuses_bad_mark_and_arguments},
            {"too_many_changes_on_read", t_too_many_changes_on_read},
            {"allowed_line_not_starting_with_landing", t_allowed_line_not_starting_with_landing})
