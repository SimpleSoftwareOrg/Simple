#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/src/keep_glue.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, REVIEW = KEEP_BENCH_REVIEW, MACHINE = KEEP_BENCH_MACHINE, ACT = KEEP_BENCH_ACT };

static const char plain_97[] = "nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn";

static uint32_t reason_for(const notice_keep_say *say) {
    notice_refused refused;
    if (!keep_bench_open(true) || !keep_bench_send(say, START)) return UINT32_MAX;
    if (!keep_bench_heard(KEEP_BENCH_REFUSED, 0, &refused, sizeof refused)) return 0;
    if (evtest_output_count(&keep_bench_kit()->bench) != 1 || keep_bench_rows() != 0) return UINT32_MAX;
    if (memcmp(refused.subject, say->raise.subject, sizeof refused.subject) != 0) return UINT32_MAX;
    if (refused.kind != say->raise.kind || refused.request != NOTICE_REQUEST_RAISE || refused.number != 0) return UINT32_MAX;
    return refused.reason;
}

static void t_a_kind_that_is_not_in_the_table_is_refused(ctest_t *test) {
    notice_keep_say say = keep_bench_says(KEEP_BENCH_STRANGE, 3, 1);
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_KIND);
    say.raise.kind = KEEP_BENCH_BROKEN;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_KIND);
    say.raise.kind = MACHINE;
    CHECK_EQ_U64(test, reason_for(&say), 0);
}

static void t_nobody_else_writes_the_entry_of_the_full_list(ctest_t *test) {
    notice_keep_say say = keep_bench_says(KEEP_BENCH_FULL, 0, 1);
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_KIND);
}

static void t_fields_that_contradict_are_refused(ctest_t *test) {
    notice_keep_say say = keep_bench_says(ACT, 3, 1);
    say.raise.can_undo = 1;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_FIELDS);
    say.raise.can_undo = 0;
    say.raise.facts = NOTICE_FACT_UNTIL_NOT_KNOWN;
    CHECK_EQ_U64(test, reason_for(&say), 0);
    say.raise.until_s = START;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_FIELDS);
    say = keep_bench_says(ACT, 3, 1);
    say.title = plain_97;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_FIELDS);
    say.title = plain_97 + 1;
    CHECK_EQ_U64(test, reason_for(&say), 0);
}

static void t_text_that_is_not_utf_8_is_refused(ctest_t *test) {
    notice_keep_say say = keep_bench_says(ACT, 3, 1);
    say.title = "bad \xC3";
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_TEXT);
    say.title = "good \xC3\xBC";
    CHECK_EQ_U64(test, reason_for(&say), 0);
    say.words = "\xED\xA0\x80";
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_TEXT);
    say.words = "";
    say.raise.choices = 2;
    say.choices = "yes\n\xFF\n";
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_TEXT);
}

static void t_a_sealed_text_is_not_read(ctest_t *test) {
    notice_keep_say say = keep_bench_says(REVIEW, 3, 1);
    say.raise.text_person = 3;
    say.raise.text_seal = 1;
    say.title = "\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF";
    CHECK_EQ_U64(test, reason_for(&say), 0);
    say.words = say.title;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_TEXT);
    say.raise.words_seal = 1;
    CHECK_EQ_U64(test, reason_for(&say), 0);
}

static void t_choices_that_do_not_fit_are_refused(ctest_t *test) {
    notice_keep_say say = keep_bench_says(ACT, 3, 1);
    say.raise.choices = 2;
    say.choices = "yes\n";
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_TEXT);
    say.choices = "yes\nno";
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_TEXT);
    say.choices = "yes\nno\n";
    CHECK_EQ_U64(test, reason_for(&say), 0);
}

static void t_a_proposal_that_silence_may_not_take_is_refused(ctest_t *test) {
    notice_keep_say say = keep_bench_says(ACT, 3, 1);
    say.raise.choices = 2;
    say.choices = "yes\nno\n";
    say.raise.proposal = 2;
    say.raise.can_undo = 1;
    say.raise.until_s = 1;
    CHECK_EQ_U64(test, reason_for(&say), 0);
    say.raise.proposal = 3;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_PROPOSAL);
    say.raise.proposal = 2;
    say.raise.until_s = 0;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_PROPOSAL);
    say.raise.until_s = 1;
    say.raise.facts = NOTICE_FACT_WAITS;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_PROPOSAL);
    say.raise.facts = 0;
    say.raise.can_undo = 0;
    CHECK_EQ_U64(test, reason_for(&say), NOTICE_REASON_PROPOSAL);
}

static uint32_t level_of(uint16_t kind, uint8_t facts) {
    notice_keep_say say = keep_bench_says(kind, 3, 1);
    say.raise.facts = facts;
    if (reason_for(&say) != 0) return UINT32_MAX;
    return keep_bench_row(kind, 3)->kept.level;
}

static void t_the_table_decides_how_loud_it_is(ctest_t *test) {
    CHECK_EQ_U64(test, level_of(MACHINE, NOTICE_FACT_STANDS_STILL), NOTICE_NOW);
    CHECK_EQ_U64(test, level_of(MACHINE, NOTICE_FACT_USERS_HURT), NOTICE_FOR_YOU);
    CHECK_EQ_U64(test, level_of(ACT, NOTICE_FACT_WAITS), NOTICE_NOW);
    CHECK_EQ_U64(test, level_of(KEEP_BENCH_NEWS, NOTICE_FACTS_ALL), NOTICE_NEWS);
}

static void t_a_refused_raise_can_be_sent_again(ctest_t *test) {
    notice_keep_say bad = keep_bench_says(MACHINE, 3, 9);
    bad.title = "\xFF";
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 3, 5, START));
    CHECK(test, keep_bench_over(MACHINE, 3, 7, START));
    CHECK(test, keep_bench_send(&bad, START));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_TEXT);
    CHECK(test, keep_bench_raise(MACHINE, 3, 9, START));
    CHECK(test, keep_bench_is_open(MACHINE, 3));
}

static uint32_t drop_system_emits;

static unsigned char *drop_system_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    (void)kind;
    (void)len;
    drop_system_emits++;
    return NULL;
}

static void drop_system_commit(ev_out *out) {
    (void)out;
}

static void *drop_system_scratch(ev_out *out, uint32_t *bytes) {
    static notice_book room;
    (void)out;
    *bytes = sizeof room;
    return &room;
}

static const ev_out_ops drop_system_out_ops = {.reserve = drop_system_reserve, .commit = drop_system_commit, .scratch = drop_system_scratch};

static void t_a_system_above_the_limit_drops_the_raise(ctest_t *test) {
    static notice_book book;
    static notice_keep_table table;
    static notice_keep_heard heard;
    const ev_view_read reads[] = {{&book, sizeof book, 0}, {&table, sizeof table, 0}, {&heard, sizeof heard, 0}};
    const ev_view view = {.reads = reads, .read_count = 3, .system = (uint16_t)UINT8_MAX + 1u};
    const ev_head head = {.seq = 1};
    const notice_raise event = {.kind = MACHINE};
    ev_out out = {.ops = &drop_system_out_ops};
    drop_system_emits = 0;
    keep_on_raise(&view, &head, &event, &out);
    CHECK_EQ_U64(test, drop_system_emits, 0);
}

CTEST_SUITE("notice_keep_check", {"a_kind_that_is_not_in_the_table_is_refused", t_a_kind_that_is_not_in_the_table_is_refused},
            {"nobody_else_writes_the_entry_of_the_full_list", t_nobody_else_writes_the_entry_of_the_full_list},
            {"fields_that_contradict_are_refused", t_fields_that_contradict_are_refused},
            {"text_that_is_not_utf_8_is_refused", t_text_that_is_not_utf_8_is_refused},
            {"a_sealed_text_is_not_read", t_a_sealed_text_is_not_read},
            {"choices_that_do_not_fit_are_refused", t_choices_that_do_not_fit_are_refused},
            {"a_proposal_that_silence_may_not_take_is_refused", t_a_proposal_that_silence_may_not_take_is_refused},
            {"the_table_decides_how_loud_it_is", t_the_table_decides_how_loud_it_is},
            {"a_refused_raise_can_be_sent_again", t_a_refused_raise_can_be_sent_again},
            {"a_system_above_the_limit_drops_the_raise", t_a_system_above_the_limit_drops_the_raise})
