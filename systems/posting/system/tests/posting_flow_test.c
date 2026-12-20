#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/system/tests/posting_bench.h"

static posting_bench bench;
static evwire_report wire_report;

static uint8_t rejected_reason(const posting_bench *item) {
    editorial_rejected rej;
    const posting_bench_record *rec = posting_bench_first_kind(item, EDITORIAL_REJECTED);
    if (rec == NULL || rec->head.len != sizeof rej) return 0;
    memcpy(&rej, rec->payload, sizeof rej);
    return rej.reason;
}

static evstep_rc call_draft(uint32_t num, uint32_t rev, uint8_t actor, const char *text) {
    posting_bench_call call = {.num = num, .rev = rev, .actor = actor, .text = text};
    return posting_bench_draft(&bench, &call);
}

static evstep_rc call_edit(uint32_t num, uint32_t rev, uint8_t actor, const char *text) {
    posting_bench_call call = {.num = num, .rev = rev, .actor = actor, .text = text};
    return posting_bench_edit(&bench, &call);
}

static evstep_rc call_approve(uint32_t num, uint32_t rev, uint8_t actor, uint32_t person) {
    posting_bench_call call = {.num = num, .rev = rev, .actor = actor, .person = person};
    return posting_bench_approve(&bench, &call);
}

static evstep_rc call_sched(uint32_t num, uint32_t rev, uint8_t actor, int64_t due_utc) {
    posting_bench_call call = {.num = num, .rev = rev, .actor = actor, .due_utc = due_utc};
    return posting_bench_schedule_post(&bench, &call);
}

static evstep_rc call_due(uint32_t num, uint32_t rev, uint8_t mode, uint8_t actor) {
    posting_bench_call call = {.num = num, .rev = rev, .mode = mode, .actor = actor};
    return posting_bench_pub_due(&bench, &call);
}

static evstep_rc send_term(uint16_t kind, const char *word) {
    unsigned char buf[EDITORIAL_RULE_TERM_BYTES + EDITORIAL_RULE_TERM_MAX];
    size_t word_len = strlen(word);
    uint8_t byte_len = 0;
    editorial_rule_term event;
    if (word_len > EDITORIAL_RULE_TERM_MAX) return EVSTEP_ARG;
    memcpy(&byte_len, &word_len, sizeof byte_len);
    event = (editorial_rule_term){.term_bytes = byte_len};
    memset(buf, 0, sizeof buf);
    memcpy(buf, &event, sizeof event);
    memcpy(buf + sizeof event, word, event.term_bytes);
    return posting_bench_step(&bench, kind, buf, (uint32_t)sizeof event + event.term_bytes);
}

static void t_draft_approve_schedule_and_simclock_ticks_emit_one_pub_due(ctest_t *test) {
    clock_wake wake;
    const posting_bench_record *rec;
    editorial_pub_due due;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, 1u);
    CHECK(test, publications_key(post_id, 1u, 1u, pub_id));
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Event tonight"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 7), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(1, 1, 2, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 50), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_DUE), 0);
    rec = posting_bench_first_kind(&bench, EDITORIAL_CLOCK_WAKE);
    CHECK(test, rec != NULL && rec->head.len == sizeof wake);
    memcpy(&wake, rec->payload, sizeof wake);
    CHECK_EQ_U64(test, wake.after_s, 50);
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 50), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_DUE), 1);
    rec = posting_bench_first_kind(&bench, EDITORIAL_PUB_DUE);
    memcpy(&due, rec->payload, sizeof due);
    CHECK_EQ_MEM(test, due.pub_id, 16, pub_id, 16);
    CHECK_EQ_U64(test, publications_by_id(posting_bench_pubs(&bench), pub_id)->state, 1);
    CHECK(test, schedule_has_fired(posting_bench_schedule(&bench), pub_id));
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_DUE), 0);
}

static void t_restart_refold_fires_nothing_twice(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, 1u);
    CHECK(test, publications_key(post_id, 1u, 1u, pub_id));
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Event tonight"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 7), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(1, 1, 1, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 100), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_DUE), 1);
    CHECK(test, posting_bench_restart(&bench));
    CHECK(test, schedule_has_fired(posting_bench_schedule(&bench), pub_id));
    CHECK_EQ_U64(test, publications_by_id(posting_bench_pubs(&bench), pub_id)->state, 1);
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_DUE), 0);
    CHECK_EQ_I64(test, call_due(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_DUE), 0);
}

static void t_restricted_term_and_price_block_approval(ctest_t *test) {
    editorial_rule_cadence_set cadence = {.channel = 1, .max_per_day = 2, .forbid_prices = 1};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, 1u);
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, send_term(EDITORIAL_RULE_TERM_ADDED, "forbidden"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&bench, EDITORIAL_RULE_CADENCE_SET, &cadence, sizeof cadence), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Contains forbidden word"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 7), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_APPROVED), 0);
    CHECK_EQ_U64(test, rejected_reason(&bench), 7);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), post_id)->state, 1);
    CHECK_EQ_I64(test, call_edit(1, 2, 2, "Entry 15 EUR"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 2, 2, 7), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_APPROVED), 0);
    CHECK_EQ_U64(test, rejected_reason(&bench), 7);
    CHECK_EQ_I64(test, send_term(EDITORIAL_RULE_TERM_REMOVED, "forbidden"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_edit(1, 3, 2, "Forbidden is now clean"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 3, 2, 7), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_APPROVED), 1);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), post_id)->state, 3);
}

static void t_overdue_post_past_missed_limit_emits_post_missed(ctest_t *test) {
    editorial_missed_limit_set limit = {.limit_s = 300};
    editorial_post_missed missed;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posting_bench_record *rec;
    posting_bench_id(post_id, 0x10u, 1u);
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, posting_bench_step(&bench, EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
    CHECK_EQ_U64(test, schedule_missed_limit(posting_bench_schedule(&bench)), 300);
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Late post"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 7), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(1, 1, 1, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 401), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_DUE), 0);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_MISSED), 1);
    rec = posting_bench_first_kind(&bench, EDITORIAL_POST_MISSED);
    memcpy(&missed, rec->payload, sizeof missed);
    CHECK_EQ_MEM(test, missed.post_id, 16, post_id, 16);
    CHECK_EQ_U64(test, schedule_missed_count(posting_bench_schedule(&bench)), 1);
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_U64(test, schedule_missed_count(posting_bench_schedule(&bench)), 1);
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_DUE), 0);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_MISSED), 0);
}

CTEST_SUITE("posting_flow",
            {"draft_approve_schedule_and_simclock_ticks_emit_one_pub_due",
             t_draft_approve_schedule_and_simclock_ticks_emit_one_pub_due},
            {"restart_refold_fires_nothing_twice", t_restart_refold_fires_nothing_twice},
            {"restricted_term_and_price_block_approval", t_restricted_term_and_price_block_approval},
            {"overdue_post_past_missed_limit_emits_post_missed",
             t_overdue_post_past_missed_limit_emits_post_missed})

