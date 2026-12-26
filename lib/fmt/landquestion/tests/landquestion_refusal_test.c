#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/landquestion/tests/landquestionkit.h"

enum { LAST = LANDQUESTIONKIT_LINES - 1 };

#define ZEROS "0000000000000000000000000000000000000000000000000000000000000000"
#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

typedef struct swap {
    const char *old;
    const char *fresh;
} swap;

static landquestionkit_text sample;
static landquestionkit_text changed;
static landquestion question;

static core_str_t whole(void) {
    landquestionkit_question(&question);
    return landquestionkit_write(&sample, &question);
}

static void put_line(core_str_t written, size_t line) {
    core_buf_put_str(&changed.into, landquestionkit_line(written, line));
    core_buf_put_char(&changed.into, '\n');
}

static core_str_t without(size_t left_out) {
    core_str_t written = whole();
    (void)core_buf_init(&changed.into, changed.bytes, sizeof changed.bytes);
    for (size_t line = 0; line <= LAST; line++) {
        if (line != left_out) {
            put_line(written, line);
        }
    }
    return core_buf_str(&changed.into);
}

static core_str_t with_line_again(size_t repeated, size_t behind) {
    core_str_t written = whole();
    (void)core_buf_init(&changed.into, changed.bytes, sizeof changed.bytes);
    for (size_t line = 0; line <= LAST; line++) {
        put_line(written, line);
        if (line == behind) {
            put_line(written, repeated);
        }
    }
    return core_buf_str(&changed.into);
}

static core_str_t exchanged(size_t left, size_t right) {
    core_str_t written = whole();
    (void)core_buf_init(&changed.into, changed.bytes, sizeof changed.bytes);
    for (size_t line = 0; line <= LAST; line++) {
        size_t other = line == left ? right : left;
        put_line(written, line == left || line == right ? other : line);
    }
    return core_buf_str(&changed.into);
}

static void refuse_all(ctest_t *test, const swap *swaps, size_t count, landquestion_refusal wanted) {
    for (size_t place = 0; place < count; place++) {
        core_str_t written = landquestionkit_with(&changed, whole(), swaps[place].old, swaps[place].fresh);
        CHECK(test, written.len > 0u);
        CHECK_EQ_U64(test, landquestionkit_refused(written), wanted);
    }
}

static void t_an_unknown_form_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"landing question 1\n", "landing question 2\n"}, {"landing question 1\n", "landing question 1 \n"},
        {"landing question 1\n", "landing question 12\n"}, {"landing question 1\n", "landing question 1\r\n"},
        {"landing question 1\n", "\nlanding question 1\n"}, {"landing question 1\n", "build question 1\n"},
    };
    refuse_all(test, swaps, COUNT(swaps), LANDQUESTION_UNKNOWN_FORM);
    CHECK_EQ_U64(test, landquestionkit_refused((core_str_t){NULL, 0}), LANDQUESTION_UNKNOWN_FORM);
    CHECK_EQ_U64(test, landquestionkit_refused(core_str_from_cstr("landing question 1")), LANDQUESTION_UNKNOWN_FORM);
    CHECK_EQ_U64(test, landquestionkit_refused(without(0)), LANDQUESTION_UNKNOWN_FORM);
}

static void t_a_missing_line_is_refused(ctest_t *test) {
    for (size_t line = 1; line <= LAST; line++) {
        CHECK_EQ_U64(test, landquestionkit_refused(without(line)), LANDQUESTION_LINE_MISSING);
    }
}

static void t_a_line_twice_is_refused(ctest_t *test) {
    for (size_t line = 0; line <= LAST; line++) {
        CHECK_EQ_U64(test, landquestionkit_refused(with_line_again(line, line)), LANDQUESTION_LINE_TWICE);
        CHECK_EQ_U64(test, landquestionkit_refused(with_line_again(line, LAST)), LANDQUESTION_LINE_TWICE);
    }
}

static void t_a_wrong_order_is_refused(ctest_t *test) {
    for (size_t left = 1; left < LAST; left++) {
        CHECK_EQ_U64(test, landquestionkit_refused(exchanged(left, left + 1u)), LANDQUESTION_WRONG_ORDER);
        CHECK_EQ_U64(test, landquestionkit_refused(exchanged(left, LAST)), LANDQUESTION_WRONG_ORDER);
    }
}

static void t_an_unknown_line_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"rules ", "machine 1\nrules "}, {"rules ", "\nrules "}, {"rules ", "Rules "}, {"rules ", "rules:"}, {"\nrules ", "\n rules "}, {"use ", "uses "},
    };
    refuse_all(test, swaps, COUNT(swaps), LANDQUESTION_LINE_UNKNOWN);
}

static landquestion_refusal refusal_of_cut(core_str_t shorter, size_t form) {
    if (shorter.len < form) {
        return LANDQUESTION_UNKNOWN_FORM;
    }
    return shorter.ptr[shorter.len - 1u] == '\n' ? LANDQUESTION_LINE_MISSING : LANDQUESTION_LINE_CUT;
}

static void t_a_text_that_was_cut_is_refused(ctest_t *test) {
    core_str_t shorter = whole();
    size_t form = landquestionkit_line(shorter, 0).len + 1u;
    while (shorter.len > 0u) {
        shorter.len--;
        CHECK_EQ_U64(test, landquestionkit_refused(shorter), refusal_of_cut(shorter, form));
    }
}

static void t_text_after_the_end_is_refused(ctest_t *test) {
    static const char *const after[] = {"\n", " ", "more", "more\n", "asker 1\n"};
    for (size_t place = 0; place < COUNT(after); place++) {
        (void)whole();
        core_buf_put_str(&sample.into, core_str_from_cstr(after[place]));
        CHECK_EQ_U64(test, landquestionkit_refused(core_buf_str(&sample.into)), LANDQUESTION_TEXT_AFTER_END);
    }
}

static void t_a_figure_that_is_no_number_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"checks 412", "checks many"}, {"checks 412", "checks 0412"}, {"checks 412", "checks +412"},
        {"checks 412", "checks -1"},   {"checks 412", "checks "},     {"checks 412", "checks"},
        {"checks 412", "checks 412 "}, {"checks 412", "checks  412"}, {"checks 412", "checks 18446744073709551616"},
        {"targets 37", "targets x"},   {"targets 37", "targets 00"},  {"gone 2", "gone two"},
    };
    refuse_all(test, swaps, COUNT(swaps), LANDQUESTION_NO_NUMBER);
}

static void t_an_unknown_use_is_refused(ctest_t *test) {
    static const swap swaps[] = {{"use latest", "use late"}, {"use latest", "use Latest"}, {"use latest", "use latest "}, {"use latest", "use"}};
    refuse_all(test, swaps, COUNT(swaps), LANDQUESTION_NO_USE);
}

static void t_a_name_that_is_no_tree_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"tree git:0", "tree "},      {"tree git:0", "tree git:"},   {"tree git:0", "tree git:00"}, {"tree git:0", "tree git:g"},
        {"tree git:0", "tree tar:0"}, {"tree git:0", "tree Git:0"},  {"tree git:01", "tree git: 1"}, {"ahead git:89a", "ahead git:89A"},
        {"ahead git:8", "ahead git:"},
    };
    refuse_all(test, swaps, COUNT(swaps), LANDQUESTION_NO_TREE);
}

static void t_a_value_that_is_no_digest_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"rules 41", "rules 4"},      {"rules 41", "rules 4100"},     {"rules 4142434445464748494a", "rules 4142434445464748494A"},
        {"rules 41", "rules g1"},     {"rules 41", "rules 4g"},       {"targets 37 01", "targets 37  1"},
        {"targets 37 01", "targets 37 1"}, {" 8182", ""},             {" 8182", "8182"},
        {"judge a1", "judge "},       {"judge a1", "judge a1a1 "},
    };
    refuse_all(test, swaps, COUNT(swaps), LANDQUESTION_NO_DIGEST);
}

static void t_a_digest_of_zeros_is_refused(ctest_t *test) {
    static const swap swaps[] = {
        {"rules 4142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f60", "rules " ZEROS},
        {"tools 6162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f80", "tools " ZEROS},
        {" 8182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9fa0", " " ZEROS},
        {"judge a1a2a3a4a5a6a7a8a9aaabacadaeafb0b1b2b3b4b5b6b7b8b9babbbcbdbebfc0", "judge " ZEROS},
    };
    refuse_all(test, swaps, COUNT(swaps), LANDQUESTION_NO_DIGEST);
}

static void t_a_figure_and_its_digest_must_fit(ctest_t *test) {
    static const swap swaps[] = {{"targets 37 ", "targets 0 "}, {"gone 2 ", "gone 0 "}};
    core_str_t written;
    refuse_all(test, swaps, COUNT(swaps), LANDQUESTION_COUNT_AND_DIGEST_DIFFER);
    landquestionkit_question(&question);
    question.gone_count = 0;
    question.gone = (landquestion_digest){{0}};
    written = landquestionkit_with(&changed, landquestionkit_write(&sample, &question), "gone 0 ", "gone 3 ");
    CHECK_EQ_U64(test, landquestionkit_refused(written), LANDQUESTION_COUNT_AND_DIGEST_DIFFER);
    landquestionkit_question(&question);
    question.target_count = 0;
    question.targets = (landquestion_digest){{0}};
    written = landquestionkit_with(&changed, landquestionkit_write(&sample, &question), "targets 0 ", "targets 3 ");
    CHECK_EQ_U64(test, landquestionkit_refused(written), LANDQUESTION_COUNT_AND_DIGEST_DIFFER);
}

CTEST_SUITE("landquestion_refusal", {"an_unknown_form_is_refused", t_an_unknown_form_is_refused},
            {"a_missing_line_is_refused", t_a_missing_line_is_refused}, {"a_line_twice_is_refused", t_a_line_twice_is_refused},
            {"a_wrong_order_is_refused", t_a_wrong_order_is_refused}, {"an_unknown_line_is_refused", t_an_unknown_line_is_refused},
            {"a_text_that_was_cut_is_refused", t_a_text_that_was_cut_is_refused},
            {"text_after_the_end_is_refused", t_text_after_the_end_is_refused},
            {"a_figure_that_is_no_number_is_refused", t_a_figure_that_is_no_number_is_refused},
            {"an_unknown_use_is_refused", t_an_unknown_use_is_refused},
            {"a_name_that_is_no_tree_is_refused", t_a_name_that_is_no_tree_is_refused},
            {"a_value_that_is_no_digest_is_refused", t_a_value_that_is_no_digest_is_refused},
            {"a_digest_of_zeros_is_refused", t_a_digest_of_zeros_is_refused},
            {"a_figure_and_its_digest_must_fit", t_a_figure_and_its_digest_must_fit})
