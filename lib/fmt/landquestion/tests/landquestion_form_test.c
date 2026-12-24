#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landquestion/tests/landquestionkit.h"

enum { LONGEST_BYTES = 622, NOT_WRITTEN = 9 };

static landquestionkit_text text;
static landquestionkit_text again;
static landquestion question;
static landquestion seen;
static char small[LANDQUESTION_TEXT_BYTES];

static const char fixed_text[] =
    "landing question 1\n"
    "use latest\n"
    "tree git:0123456789abcdef0123456789abcdef01234567\n"
    "ahead git:89abcdef0123456789abcdef0123456789abcdef\n"
    "targets 37 0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20\n"
    "checks 412\n"
    "gone 2 2122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f40\n"
    "rules 4142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f60\n"
    "tools 6162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f80 8182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9fa0\n"
    "judge a1a2a3a4a5a6a7a8a9aaabacadaeafb0b1b2b3b4b5b6b7b8b9babbbcbdbebfc0\n";

static void t_the_text_is_fixed(ctest_t *test) {
    core_str_t written;
    landquestionkit_question(&question);
    written = landquestionkit_write(&text, &question);
    CHECK_EQ_MEM(test, written.ptr, written.len, fixed_text, sizeof fixed_text - 1u);
}

static void there_and_back(ctest_t *test) {
    core_str_t written = landquestionkit_write(&text, &question);
    core_str_t back;
    CHECK(test, written.len > 0u);
    memset(&seen, 1, sizeof seen);
    CHECK_EQ_U64(test, landquestion_read(written, &seen), LANDQUESTION_FINE);
    CHECK_EQ_U64(test, seen.use, question.use);
    CHECK_EQ_U64(test, seen.target_count, question.target_count);
    CHECK_EQ_U64(test, seen.required_checks_ahead, question.required_checks_ahead);
    CHECK_EQ_U64(test, seen.gone_count, question.gone_count);
    CHECK(test, core_str_eq(seen.tree, question.tree) && core_str_eq(seen.tree_ahead, question.tree_ahead));
    CHECK(test, landquestionkit_same(&seen.program_ahead, &question.program_ahead) && landquestionkit_same(&seen.gone, &question.gone));
    CHECK(test, landquestionkit_same(&seen.digest, &question.digest));
    back = landquestionkit_write(&again, &seen);
    CHECK_EQ_MEM(test, back.ptr, back.len, written.ptr, written.len);
}

static void t_write_read_and_write_again_gives_the_same_bytes(ctest_t *test) {
    landquestionkit_question(&question);
    there_and_back(test);
    question.use = LANDQUESTION_GOOD;
    question.gone_count = 0;
    question.gone = (landquestion_digest){{0}};
    question.required_checks_ahead = 0;
    there_and_back(test);
    question.use = LANDQUESTION_ONE;
    question.target_count = 0;
    question.targets = (landquestion_digest){{0}};
    there_and_back(test);
}

static void t_the_longest_question_fits(ctest_t *test) {
    landquestionkit_question(&question);
    question.target_count = UINT64_MAX;
    question.required_checks_ahead = UINT64_MAX;
    question.gone_count = UINT64_MAX;
    there_and_back(test);
    CHECK_EQ_U64(test, landquestionkit_write(&text, &question).len, LONGEST_BYTES);
    CHECK(test, LONGEST_BYTES < LANDQUESTION_TEXT_BYTES);
}

static void t_a_buffer_that_is_too_small_stays_as_it_was(ctest_t *test) {
    static const landquestion_digest zeros;
    core_buf_t into;
    size_t needed = sizeof "before" + sizeof fixed_text - 1u;
    landquestionkit_question(&question);
    CHECK(test, core_buf_init(&into, small, needed));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, landquestion_write(&into, &question), LANDQUESTION_FINE);
    CHECK_EQ_U64(test, core_buf_len(&into), needed - 1u);
    CHECK(test, core_buf_init(&into, small, needed - 1u));
    core_buf_put_str(&into, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, landquestion_write(&into, &question), LANDQUESTION_NO_ROOM);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "before");
    CHECK(test, landquestionkit_same(&question.digest, &zeros));
}

static void spoil(uint32_t fault) {
    static const landquestion_digest zeros;
    switch (fault) {
        case 0: question.use = 0; break;
        case 1: question.use = LANDQUESTION_ONE + 1u; break;
        case 2: question.tree.len--; break;
        case 3: question.tree_ahead = (core_str_t){NULL, 0}; break;
        case 4: question.rules_ahead = zeros; break;
        case 5: question.image_ahead = zeros; break;
        case 6: question.program_ahead = zeros; break;
        case 7: question.judge = zeros; break;
        default: question.gone_count = 0; break;
    }
}

static void t_writing_refuses_what_reading_refuses(ctest_t *test) {
    static const landquestion_digest zeros;
    static const landquestion_refusal wanted[NOT_WRITTEN] = {
        LANDQUESTION_NO_USE,    LANDQUESTION_NO_USE,    LANDQUESTION_NO_TREE,   LANDQUESTION_NO_TREE,
        LANDQUESTION_NO_DIGEST, LANDQUESTION_NO_DIGEST, LANDQUESTION_NO_DIGEST, LANDQUESTION_NO_DIGEST,
        LANDQUESTION_COUNT_AND_DIGEST_DIFFER,
    };
    for (uint32_t fault = 0; fault < NOT_WRITTEN; fault++) {
        landquestionkit_question(&question);
        question.digest = landquestionkit_digest(1);
        spoil(fault);
        CHECK(test, core_buf_init(&text.into, text.bytes, sizeof text.bytes));
        CHECK_EQ_U64(test, landquestion_write(&text.into, &question), wanted[fault]);
        CHECK_EQ_U64(test, core_buf_len(&text.into), 0);
        CHECK(test, landquestionkit_same(&question.digest, &zeros));
    }
}

CTEST_SUITE("landquestion_form", {"the_text_is_fixed", t_the_text_is_fixed},
            {"write_read_and_write_again_gives_the_same_bytes", t_write_read_and_write_again_gives_the_same_bytes},
            {"the_longest_question_fits", t_the_longest_question_fits},
            {"a_buffer_that_is_too_small_stays_as_it_was", t_a_buffer_that_is_too_small_stays_as_it_was},
            {"writing_refuses_what_reading_refuses", t_writing_refuses_what_reading_refuses})
