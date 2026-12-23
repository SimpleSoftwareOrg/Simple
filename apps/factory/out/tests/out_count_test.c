#include <stdio.h>
#include <string.h>

#include "apps/factory/out/factory_out.h"
#include "ctest/ctest.h"

static fout_summary_t cnt_summary;
static char cnt_text[FOUT_SUMMARY_MAX];

static void cnt_feed_all(const char *data, size_t len) {
    fout_count_reset(&cnt_summary);
    fout_count_feed(&cnt_summary, (const unsigned char *)data, len);
    fout_count_finish(&cnt_summary);
}

static void cnt_sample_lines(ctest_t *test) {
    static const char log_text[] =
        "2025-01-31T09:30:00Z shop.example 443 allowed\n"
        "2025-01-31T09:30:01Z - - refused no-request\n"
        "2025-01-31T09:30:02Z models.shop.example 443 refused not-listed\n"
        "2025-01-31T09:30:03Z models.shop.example 443 refused not-listed\n"
        "2025-01-31T09:30:04Z bad-name 443 refused bad-name\n"
        "2025-01-31T09:30:05Z odd.example 443 unknown\n"
        "not a valid line\n"
        "\n";
    static const char expected[] =
        "network: 1 let through, 3 refused, 2 busy\n"
        "network: refused models.shop.example 2 not-listed\n"
        "network: refused bad-name 1 bad-name\n";
    cnt_feed_all(log_text, sizeof log_text - 1u);
    cnt_summary.busy = 2u;
    size_t len = fout_count_format(&cnt_summary, cnt_text, sizeof cnt_text);
    CHECK_EQ_U64(test, len, strlen(expected));
    CHECK_EQ_STR(test, cnt_text, expected);
}

static void cnt_cut_everywhere(ctest_t *test) {
    static const char log_text[] =
        "2025-01-31T09:30:00Z shop.example 443 allowed\n"
        "2025-01-31T09:30:02Z other.example 443 refused not-listed\n";
    static char whole_out[FOUT_SUMMARY_MAX];
    cnt_feed_all(log_text, sizeof log_text - 1u);
    size_t whole_len = fout_count_format(&cnt_summary, whole_out, sizeof whole_out);
    size_t total = sizeof log_text - 1u;
    for (size_t cut = 0; cut <= total; cut++) {
        fout_count_reset(&cnt_summary);
        fout_count_feed(&cnt_summary, (const unsigned char *)log_text, cut);
        fout_count_feed(&cnt_summary, (const unsigned char *)log_text + cut, total - cut);
        fout_count_finish(&cnt_summary);
        size_t part_len = fout_count_format(&cnt_summary, cnt_text, sizeof cnt_text);
        CHECK_EQ_U64(test, part_len, whole_len);
        CHECK_EQ_MEM(test, cnt_text, part_len, whole_out, whole_len);
    }
}

static void cnt_thirty_three_names(ctest_t *test) {
    static char log_text[4096];
    size_t used = 0;
    for (int num = 0; num < 33; num++) {
        int put = snprintf(log_text + used, sizeof log_text - used,
                           "2025-01-31T09:30:00Z h%02d.example 443 refused not-listed\n", num);
        CHECK(test, put > 0);
        used += (size_t)put;
    }
    cnt_feed_all(log_text, used);
    size_t len = fout_count_format(&cnt_summary, cnt_text, sizeof cnt_text);
    CHECK(test, len > 0u);
    CHECK_EQ_U64(test, cnt_summary.refused, 33u);
    CHECK_EQ_U64(test, cnt_summary.pair_count, 32u);
    CHECK_EQ_U64(test, cnt_summary.more, 1u);
    CHECK(test, strstr(cnt_text, "network: refused h00.example 1 not-listed\n") != NULL);
    CHECK(test, strstr(cnt_text, "network: refused h31.example 1 not-listed\n") != NULL);
    CHECK(test, strstr(cnt_text, "network: refused h32.example") == NULL);
    CHECK(test, strstr(cnt_text, "network: refused 1 more\n") != NULL);
}

static void cnt_same_name_two_reasons(ctest_t *test) {
    static const char log_text[] =
        "2025-01-31T09:30:00Z dup.example 443 refused not-listed\n"
        "2025-01-31T09:30:01Z dup.example 443 refused no-answer\n"
        "2025-01-31T09:30:02Z dup.example 443 refused not-listed\n";
    static const char expected[] =
        "network: 0 let through, 3 refused, 0 busy\n"
        "network: refused dup.example 2 not-listed\n"
        "network: refused dup.example 1 no-answer\n";
    cnt_feed_all(log_text, sizeof log_text - 1u);
    size_t len = fout_count_format(&cnt_summary, cnt_text, sizeof cnt_text);
    CHECK_EQ_U64(test, len, strlen(expected));
    CHECK_EQ_STR(test, cnt_text, expected);
}

static void cnt_broken_lines(ctest_t *test) {
    static char long_line[300];
    static const char bad_low[] = "2025-01-31T09:30:00Z a\x01.example 443 allowed\n";
    static const char bad_high[] = "2025-01-31T09:30:00Z a\x7f.example 443 allowed\n";
    memset(long_line, 'x', 260u);
    long_line[260] = '\n';
    fout_count_reset(&cnt_summary);
    fout_count_feed(&cnt_summary, (const unsigned char *)long_line, 261u);
    fout_count_feed(&cnt_summary, (const unsigned char *)bad_low, sizeof bad_low - 1u);
    fout_count_feed(&cnt_summary, (const unsigned char *)bad_high, sizeof bad_high - 1u);
    fout_count_finish(&cnt_summary);
    size_t len = fout_count_format(&cnt_summary, cnt_text, sizeof cnt_text);
    CHECK(test, len > 0u);
    CHECK_EQ_U64(test, cnt_summary.unreadable, 3u);
    CHECK_EQ_STR(test, cnt_text,
                 "network: 0 let through, 0 refused, 0 busy\n"
                 "network: 3 lines not readable\n");
}

static void cnt_empty_and_missing(ctest_t *test) {
    cnt_feed_all("", 0u);
    size_t len = fout_count_format(&cnt_summary, cnt_text, sizeof cnt_text);
    CHECK(test, len > 0u);
    CHECK_EQ_STR(test, cnt_text, "network: 0 let through, 0 refused, 0 busy\n");
    fout_count_reset(&cnt_summary);
    cnt_summary.no_log_file = true;
    len = fout_count_format(&cnt_summary, cnt_text, sizeof cnt_text);
    CHECK(test, len > 0u);
    CHECK_EQ_STR(test, cnt_text, "network: no connection was asked for\n");
}

static void cnt_no_trailing_newline(ctest_t *test) {
    static const char log_text[] = "2025-01-31T09:30:00Z tail.example 443 allowed";
    cnt_feed_all(log_text, sizeof log_text - 1u);
    CHECK_EQ_U64(test, cnt_summary.allowed, 1u);
    CHECK_EQ_U64(test, cnt_summary.unreadable, 0u);
}

static void cnt_pair_count_exactly_one_unreadable(ctest_t *test) {
    static const char bad_line[] = "bad\x0dline\n";
    cnt_feed_all(bad_line, sizeof bad_line - 1u);
    size_t len = fout_count_format(&cnt_summary, cnt_text, sizeof cnt_text);
    CHECK(test, len > 0u);
    CHECK_EQ_STR(test, cnt_text,
                 "network: 0 let through, 0 refused, 0 busy\n"
                 "network: 1 lines not readable\n");
}

CTEST_SUITE("out_count",
    {"sample_lines", cnt_sample_lines},
    {"cut_everywhere", cnt_cut_everywhere},
    {"thirty_three_names", cnt_thirty_three_names},
    {"same_name_two_reasons", cnt_same_name_two_reasons},
    {"broken_lines", cnt_broken_lines},
    {"empty_and_missing", cnt_empty_and_missing},
    {"no_trailing_newline", cnt_no_trailing_newline},
    {"one_unreadable", cnt_pair_count_exactly_one_unreadable})
