#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/against/tests/against_kit.h"

static const char week_answers[] =
    "a1\tclaude\t1767571200000\trecord\t\ts-1\t\t\t\t1000\t20000\t300\t40\t500\t60\n"
    "a2\tclaude\t1767657600000\trecord\t\ts-2\t\t\t\t49\t0\t10\t0\t40\t\n"
    "a3\tclaude\t1768175999999\trecord\t\ts-1\t\t\t\t1\t0\t0\t0\t0\t0\n"
    "a4\tclaude\t1767571199999\trecord\t\ts-9\t\t\t\t900000\t0\t0\t0\t0\t0\n"
    "a5\tclaude\t1768176000000\trecord\t\ts-9\t\t\t\t900000\t0\t0\t0\t0\t0\n"
    "a6\tagy\t1767571200000\tfile\t\ttalk\t\t\t\t10\t5\t\t\t7\t3\n";

static const char week_theirs[] =
    "claude\t2026-01-05\tweek\t\t1000\t20000\t400\t\n"
    "claude\t2026-01-05\tday\t2026-01-06\t\t\t60\t\n"
    "claude\t2026-01-05\tsession\ts-7\t\t\t50\t\n"
    "agy\t2026-01-05\tweek\t\t10\t5\t8\t9\n"
    "opencode\t2026-01-05\tweek\t\t5\t5\t5\t5\n";

static const char week_expected[] =
    "claude\tweek\t2026-01-05\tfresh\t1050\t1000\t50000\tfits\t0\n"
    "claude\tweek\t2026-01-05\tcache_read\t20000\t20000\t0\tfits\t0\n"
    "claude\tweek\t2026-01-05\tcache_write\t350\t400\t-125000\tdiffers\t0\n"
    "claude\tday\t2026-01-06\tcache_write\t10\t60\t-833334\tlook\t0\n"
    "claude\tday\t2026-01-05\tcache_write\t340\t\t\tlook\t0\n"
    "claude\tsession\ts-7\tcache_write\t\t50\t\tlook\t0\n"
    "claude\tsession\ts-1\tcache_write\t340\t\t\tlook\t0\n"
    "claude\tsession\ts-2\tcache_write\t10\t\t\tlook\t0\n"
    "claude\tweek\t2026-01-05\toutput\t600\t\t\tno-total\t0\n"
    "agy\tweek\t2026-01-05\tfresh\t10\t10\t0\tfits\t0\n"
    "agy\tweek\t2026-01-05\tcache_read\t5\t5\t0\tfits\t0\n"
    "agy\tweek\t2026-01-05\tcache_write\t\t8\t\tnot-counted\t1\n"
    "agy\tweek\t2026-01-05\toutput\t10\t9\t111112\tdiffers\t0\n"
    "agy\tday\t2026-01-05\toutput\t10\t\t\tlook\t0\n"
    "agy\tsession\ttalk\toutput\t10\t\t\tlook\t0\n"
    "opencode\tweek\t2026-01-05\tfresh\t\t5\t\tnot-counted\t0\n"
    "opencode\tweek\t2026-01-05\tcache_read\t\t5\t\tnot-counted\t0\n"
    "opencode\tweek\t2026-01-05\tcache_write\t\t5\t\tnot-counted\t0\n"
    "opencode\tweek\t2026-01-05\toutput\t\t5\t\tnot-counted\t0\n";

static void check_words(ctest_t *test, const uint32_t *expected) {
    const uint32_t *words = against_kit_now()->words;
    uint32_t word;
    for (word = 0; word < USAGE_AGAINST_WORDS; word++) CHECK_EQ_U64(test, words[word], expected[word]);
}

static void t_a_week_made_by_hand(ctest_t *test) {
    static const uint32_t expected_words[USAGE_AGAINST_WORDS] = {4, 2, 1, 5, 0};
    CHECK(test, against_kit_start() && against_kit_put("answers.tsv", week_answers) && against_kit_put("theirs.tsv", week_theirs));
    CHECK_EQ_U64(test, usage_against_run(against_kit_now()), USAGE_AGAINST_OK);
    CHECK_EQ_STR(test, against_kit_table(), week_expected);
    check_words(test, expected_words);
    CHECK_EQ_U64(test, usage_against_run(against_kit_now()), USAGE_AGAINST_OK);
    CHECK_EQ_STR(test, against_kit_table(), week_expected);
    check_words(test, expected_words);
}

static void t_a_missing_total_is_named(ctest_t *test) {
    static const char one[] = "a1\tclaude\t1767571200000\trecord\t\ts-1\t\t\t\t1000\t20000\t300\t40\t500\t60\n";
    static const char expected[] =
        "claude\tweek\t2026-01-05\tfresh\t1000\t\t\tno-total\t0\n"
        "claude\tweek\t2026-01-05\tcache_read\t20000\t\t\tno-total\t0\n"
        "claude\tweek\t2026-01-05\tcache_write\t340\t\t\tno-total\t0\n"
        "claude\tweek\t2026-01-05\toutput\t560\t\t\tno-total\t0\n";
    static const uint32_t expected_words[USAGE_AGAINST_WORDS] = {0, 0, 4, 0, 0};
    CHECK(test, against_kit_start() && against_kit_put("answers.tsv", one));
    CHECK_EQ_U64(test, usage_against_run(against_kit_now()), USAGE_AGAINST_OK);
    CHECK_EQ_STR(test, against_kit_table(), expected);
    check_words(test, expected_words);
}

static void t_only_the_five_largest_in_order(ctest_t *test) {
    static const char answers[] =
        "a1\tclaude\t1767571200000\trecord\t\ts-1\t\t\t\t20\t0\t0\t0\t0\t0\n"
        "a2\tclaude\t1767571200000\trecord\t\ts-2\t\t\t\t20\t0\t0\t0\t0\t0\n"
        "a3\tclaude\t1767571200000\trecord\t\ts-3\t\t\t\t30\t0\t0\t0\t0\t0\n"
        "a4\tclaude\t1767571200000\trecord\t\ts-4\t\t\t\t40\t0\t0\t0\t0\t0\n"
        "a5\tclaude\t1767571200000\trecord\t\ts-5\t\t\t\t50\t0\t0\t0\t0\t0\n"
        "a6\tclaude\t1767571200000\trecord\t\ts-6\t\t\t\t60\t0\t0\t0\t0\t0\n";
    static const char theirs[] = "claude\t2026-01-05\tweek\t\t1\t\t\t\n";
    static const char expected[] =
        "claude\tweek\t2026-01-05\tfresh\t220\t1\t219000000\tdiffers\t0\n"
        "claude\tday\t2026-01-05\tfresh\t220\t\t\tlook\t0\n"
        "claude\tsession\ts-6\tfresh\t60\t\t\tlook\t0\n"
        "claude\tsession\ts-5\tfresh\t50\t\t\tlook\t0\n"
        "claude\tsession\ts-4\tfresh\t40\t\t\tlook\t0\n"
        "claude\tsession\ts-3\tfresh\t30\t\t\tlook\t0\n"
        "claude\tsession\ts-1\tfresh\t20\t\t\tlook\t0\n"
        "claude\tweek\t2026-01-05\tcache_read\t0\t\t\tno-total\t0\n"
        "claude\tweek\t2026-01-05\tcache_write\t0\t\t\tno-total\t0\n"
        "claude\tweek\t2026-01-05\toutput\t0\t\t\tno-total\t0\n";
    static const uint32_t expected_words[USAGE_AGAINST_WORDS] = {0, 1, 3, 0, 0};
    CHECK(test, against_kit_start() && against_kit_put("answers.tsv", answers) && against_kit_put("theirs.tsv", theirs));
    CHECK_EQ_U64(test, usage_against_run(against_kit_now()), USAGE_AGAINST_OK);
    CHECK_EQ_STR(test, against_kit_table(), expected);
    check_words(test, expected_words);
}

static void t_a_zero_gap_is_left_out(ctest_t *test) {
    static const char answers[] =
        "a1\tclaude\t1767571200000\trecord\t\ts-same\t\t\t\t10\t0\t0\t0\t0\t0\n"
        "a2\tclaude\t1767571200000\trecord\t\ts-zero\t\t\t\t0\t0\t0\t0\t0\t0\n"
        "a3\tclaude\t1767571200000\trecord\t\ts-off\t\t\t\t25\t0\t0\t0\t0\t0\n";
    static const char theirs[] =
        "claude\t2026-01-05\tweek\t\t1\t\t\t\n"
        "claude\t2026-01-05\tsession\ts-same\t10\t\t\t\n"
        "claude\t2026-01-05\tsession\ts-miss\t0\t\t\t\n";
    static const char expected[] =
        "claude\tweek\t2026-01-05\tfresh\t35\t1\t34000000\tdiffers\t0\n"
        "claude\tday\t2026-01-05\tfresh\t35\t\t\tlook\t0\n"
        "claude\tsession\ts-off\tfresh\t25\t\t\tlook\t0\n"
        "claude\tweek\t2026-01-05\tcache_read\t0\t\t\tno-total\t0\n"
        "claude\tweek\t2026-01-05\tcache_write\t0\t\t\tno-total\t0\n"
        "claude\tweek\t2026-01-05\toutput\t0\t\t\tno-total\t0\n";
    static const uint32_t expected_words[USAGE_AGAINST_WORDS] = {0, 1, 3, 0, 0};
    CHECK(test, against_kit_start() && against_kit_put("answers.tsv", answers) && against_kit_put("theirs.tsv", theirs));
    CHECK_EQ_U64(test, usage_against_run(against_kit_now()), USAGE_AGAINST_OK);
    CHECK_EQ_STR(test, against_kit_table(), expected);
    check_words(test, expected_words);
}

CTEST_SUITE("usage_against", {"a_week_made_by_hand", t_a_week_made_by_hand}, {"a_missing_total_is_named", t_a_missing_total_is_named},
            {"only_the_five_largest_in_order", t_only_the_five_largest_in_order}, {"a_zero_gap_is_left_out", t_a_zero_gap_is_left_out})
