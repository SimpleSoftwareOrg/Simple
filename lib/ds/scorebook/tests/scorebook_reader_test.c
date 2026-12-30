#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/scorebook/tests/scorebook_kit.h"

enum { MODEL = 1 };

typedef struct scorebook_figures {
    uint32_t findings;
    uint32_t right;
    uint32_t missed;
} scorebook_figures;

static const scorebook_figures g_usual = {4, 2, 1};

static void read_items(uint64_t from, uint64_t last, scorebook_figures figures) {
    for (uint64_t item = from; item <= last; item++) {
        scorebook_fact fact = scorebook_kit_fact(SCOREBOOK_READ, MODEL, item, 1);
        fact.findings = figures.findings;
        fact.right = figures.right;
        fact.missed = figures.missed;
        (void)scorebook_kit_note(&fact);
    }
}

static void begin(ctest_t *test, uint64_t count) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_TRIED, MODEL, count, 0));
}

static void check_too_few(ctest_t *test, uint32_t pieces, uint32_t of) {
    scorebook_share share = scorebook_kit_look(MODEL, SCOREBOOK_RIGHT_FINDINGS, 1);
    CHECK(test, !share.enough);
    CHECK_EQ_U64(test, share.pieces, pieces);
    CHECK_EQ_U64(test, share.of, of);
    CHECK_EQ_U64(test, share.share_ppm, 0);
    CHECK_EQ_U64(test, share.range.low_ppm, 0);
    CHECK_EQ_U64(test, share.range.high_ppm, 0);
}

static void check_hits(ctest_t *test, scorebook_measure measure, uint32_t hits, uint32_t of) {
    scorebook_share share = scorebook_kit_look(MODEL, measure, 1);
    CHECK_EQ_U64(test, share.hits, hits);
    CHECK_EQ_U64(test, share.of, of);
}

static void check_shown(ctest_t *test, scorebook_measure measure, uint32_t share_ppm, scorebook_range range) {
    scorebook_share share = scorebook_kit_look(MODEL, measure, 1);
    CHECK(test, share.enough);
    CHECK_EQ_U64(test, share.pieces, 30);
    CHECK_EQ_U64(test, share.share_ppm, share_ppm);
    CHECK_EQ_U64(test, share.range.low_ppm, range.low_ppm);
    CHECK_EQ_U64(test, share.range.high_ppm, range.high_ppm);
}

static void t_sent_back_and_landed(ctest_t *test) {
    begin(test, 40);
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_SENT_BACK, MODEL, 5, 1));
    CHECK_EQ_U64(test, scorebook_kit_look(MODEL, SCOREBOOK_NEVER_SENT_BACK, 1).pieces, 5);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_SENT_BACK, MODEL, 5, 1), SCOREBOOK_NOTHING_NEW);
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_LANDED, MODEL, 30, 1));
    check_hits(test, SCOREBOOK_NEVER_SENT_BACK, 25, 30);
    check_shown(test, SCOREBOOK_NEVER_SENT_BACK, 833333, (scorebook_range){664353, 926635});
}

static void t_what_a_reader_found(ctest_t *test) {
    begin(test, 40);
    read_items(1, 29, g_usual);
    check_too_few(test, 29, 116);
    read_items(30, 30, g_usual);
    check_hits(test, SCOREBOOK_RIGHT_FINDINGS, 60, 120);
    check_shown(test, SCOREBOOK_RIGHT_FINDINGS, 500000, (scorebook_range){411937, 588063});
    check_hits(test, SCOREBOOK_FAULTS_NAMED, 60, 90);
    check_shown(test, SCOREBOOK_FAULTS_NAMED, 666666, (scorebook_range){564221, 755467});
}

static void t_few_findings_are_too_few(ctest_t *test) {
    begin(test, 30);
    read_items(1, 30, (scorebook_figures){0});
    check_too_few(test, 30, 0);
    read_items(1, 10, (scorebook_figures){.findings = 1, .right = 1});
    check_too_few(test, 30, 10);
    read_items(1, 1, (scorebook_figures){.findings = 20, .right = 1});
    check_too_few(test, 30, 29);
    read_items(1, 1, (scorebook_figures){.findings = 21, .right = 1});
    CHECK(test, scorebook_kit_look(MODEL, SCOREBOOK_RIGHT_FINDINGS, 1).enough);
}

static void t_the_newest_figures_of_a_reader_count(ctest_t *test) {
    begin(test, 1);
    read_items(1, 1, (scorebook_figures){2, 1, 1});
    read_items(1, 1, (scorebook_figures){4, 3, 2});
    check_hits(test, SCOREBOOK_RIGHT_FINDINGS, 3, 4);
    check_hits(test, SCOREBOOK_FAULTS_NAMED, 3, 5);
}

static void t_an_unknown_question_gets_nothing(ctest_t *test) {
    scorebook_share share;
    begin(test, 30);
    read_items(1, 30, g_usual);
    share = scorebook_kit_look(MODEL, SCOREBOOK_FAULTS_NAMED + 1, 1);
    CHECK_EQ_U64(test, share.pieces, 0);
    CHECK(test, !share.enough);
    CHECK_EQ_U64(test, scorebook_look(NULL, SCOREBOOK_FAULTS_NAMED, 0).pieces, 0);
    CHECK_EQ_U64(test, scorebook_sum(NULL, 0).pieces, 0);
}

CTEST_SUITE("scorebook_reader",
            {"sent_back_and_landed", t_sent_back_and_landed},
            {"what_a_reader_found", t_what_a_reader_found},
            {"few_findings_are_too_few", t_few_findings_are_too_few},
            {"the_newest_figures_of_a_reader_count", t_the_newest_figures_of_a_reader_count},
            {"an_unknown_question_gets_nothing", t_an_unknown_question_gets_nothing})
