#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/posting/system/tests/posting_bench_approval.h"

static posting_bench bench;
static evwire_report wire_report;

static uint8_t rejected_reason(const posting_bench *item) {
    editorial_rejected rej;
    const posting_bench_record *rec = posting_bench_first_kind(item, EDITORIAL_REJECTED);
    if (rec == NULL || rec->head.len != sizeof rej) return 0;
    memcpy(&rej, rec->payload, sizeof rej);
    return rej.reason;
}

static void pub_id_of(uint32_t num, uint32_t rev, uint8_t out[EDITORIAL_ID_BYTES]) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, num);
    (void)publications_key(post_id, rev, 1u, out);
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

static evstep_rc call_reject(uint32_t num, uint32_t rev, uint8_t actor, const char *note) {
    posting_bench_call call = {.num = num, .rev = rev, .actor = actor, .text = note};
    return posting_bench_reject(&bench, &call);
}

static evstep_rc call_withdraw(uint32_t num, uint32_t rev, uint8_t actor, const char *note) {
    posting_bench_call call = {.num = num, .rev = rev, .actor = actor, .text = note};
    return posting_bench_withdraw(&bench, &call);
}

static evstep_rc call_stale(uint32_t num, uint32_t rev, uint8_t actor, uint8_t reason) {
    posting_bench_call call = {.num = num, .rev = rev, .actor = actor, .reason = reason};
    return posting_bench_stale(&bench, &call);
}

static evstep_rc call_sched(uint32_t num, uint32_t rev, uint8_t actor, int64_t due_utc) {
    posting_bench_call call = {.num = num, .rev = rev, .actor = actor, .due_utc = due_utc};
    return posting_bench_schedule_post(&bench, &call);
}

static evstep_rc call_due(uint32_t num, uint32_t rev, uint8_t mode, uint8_t actor) {
    posting_bench_call call = {.num = num, .rev = rev, .mode = mode, .actor = actor};
    return posting_bench_pub_due(&bench, &call);
}

static evstep_rc send_flight(uint32_t num, uint32_t rev, uint8_t flight_actor, uint8_t sender) {
    editorial_pub_flight_report req = {.call_seq = 10, .deadline_utc = POSTING_BENCH_START_UTC + 500, .call = 1,
                                       .attempt = 1, .channel = 1, .actor = flight_actor, .sender = sender};
    pub_id_of(num, rev, req.pub_id);
    return posting_bench_step(&bench, EDITORIAL_PUB_FLIGHT_REPORT, &req, sizeof req);
}

static evstep_rc send_live(uint32_t num, uint32_t rev, uint8_t actor, uint8_t confirmed) {
    editorial_pub_live_report req = {.live_utc = POSTING_BENCH_START_UTC + 200, .channel = 1,
                                     .actor = actor, .confirmed = confirmed, .sender = actor};
    pub_id_of(num, rev, req.pub_id);
    return posting_bench_step(&bench, EDITORIAL_PUB_LIVE_REPORT, &req, sizeof req);
}

static evstep_rc send_failed(uint32_t num, uint32_t rev, uint8_t actor, uint8_t retryable) {
    editorial_pub_failed_report req = {.http_status = 500, .channel = 1, .outcome = 3,
                                       .actor = actor, .retryable = retryable, .sender = actor};
    pub_id_of(num, rev, req.pub_id);
    return posting_bench_step(&bench, EDITORIAL_PUB_FAILED_REPORT, &req, sizeof req);
}

static evstep_rc send_unknown(uint32_t num, uint32_t rev, uint8_t sender) {
    editorial_pub_unknown_report req = {.call_seq = 10, .next_check_utc = POSTING_BENCH_START_UTC + 600,
                                        .http_status = 504, .channel = 1, .reason = 3, .sender = sender};
    pub_id_of(num, rev, req.pub_id);
    return posting_bench_step(&bench, EDITORIAL_PUB_UNKNOWN_REPORT, &req, sizeof req);
}

static evstep_rc send_wait(uint32_t num, uint32_t rev, uint8_t reason, uint8_t sender) {
    editorial_pub_wait_report req = {.call_seq = 10, .channel = 1, .reason = reason, .sender = sender};
    pub_id_of(num, rev, req.pub_id);
    return posting_bench_step(&bench, EDITORIAL_PUB_WAIT_REPORT, &req, sizeof req);
}

static void check_posting_outlets(ctest_t *test) {
    CHECK_EQ_U64(test, posting_system.outlet_count, 9);
    CHECK_EQ_U64(test, posting_system.outlets[0].kind, 4138);
    CHECK_EQ_U64(test, posting_system.outlets[1].kind, 8199);
    CHECK_EQ_U64(test, posting_system.outlets[2].kind, 8204);
    CHECK_EQ_U64(test, posting_system.outlets[3].kind, 16395);
    CHECK_EQ_U64(test, posting_system.outlets[4].kind, 4146);
    CHECK_EQ_U64(test, posting_system.outlets[5].kind, 4147);
    CHECK_EQ_U64(test, posting_system.outlets[6].kind, 16405);
    CHECK_EQ_U64(test, posting_system.outlets[7].kind, 16406);
    CHECK_EQ_U64(test, posting_system.outlets[8].kind, 8222);
}

static void t_posting_system_declares_editorial_channels_and_assist(ctest_t *test) {
    CHECK_EQ_STR(test, posting_system.name, "posting");
    CHECK_EQ_U64(test, POSTING_SYSTEM_NUMBER, 7);
    CHECK_EQ_U64(test, POSTING_EDITORIAL_SLOT, 1);
    CHECK_EQ_U64(test, POSTING_CHANNELS_SLOT, 2);
    CHECK_EQ_U64(test, POSTING_ASSIST_SLOT, 4);
    CHECK_EQ_U64(test, posting_system.subsystem_count, 3);
    CHECK_EQ_STR(test, posting_system.subsystems[0].name, "editorial");
    CHECK_EQ_U64(test, posting_system.subsystems[0].instance_count, 18);
    CHECK_EQ_STR(test, posting_system.subsystems[1].name, "channels");
    CHECK_EQ_U64(test, posting_system.subsystems[1].instance_count, 15);
    CHECK_EQ_STR(test, posting_system.subsystems[2].name, "assist");
    CHECK_EQ_U64(test, posting_system.subsystems[2].instance_count, 7);
    CHECK(test, posting_system.foreign == &posting_foreign);
    CHECK_EQ_U64(test, posting_system.shared_count, 1);
    CHECK(test, posting_system.shared[0].module == &posting_content_module);
    CHECK_EQ_U64(test, posting_system.input_count, 57);
    check_posting_outlets(test);
    CHECK_EQ_U64(test, posting_system.step_bytes, 4194304);
    CHECK_EQ_U64(test, posting_system.inbox_bytes, 65536);
    CHECK_EQ_U64(test, posting_system.inbox_inputs, 8);
}

static void check_step_bounds(ctest_t *test) {
    CHECK(test, evplan_step_bound(&bench.plan, 0, EDITORIAL_DRAFT_WANTED, false) < 4194304);
    CHECK(test, evplan_step_bound(&bench.plan, 0, EDITORIAL_SCHEDULE_WANTED, false) < 4194304);
    CHECK(test, evplan_step_bound(&bench.plan, 0, EDITORIAL_PUB_DUE_WANTED, false) < 4194304);
    CHECK(test, evplan_step_bound(&bench.plan, 0, EDITORIAL_CLOCK_TICK, false) < 4194304);
    CHECK(test, evplan_step_bound(&bench.plan, 0, CHANNELS_CLOCK_TICK, false) < 4194304);
    CHECK(test, evplan_step_bound(&bench.plan, 0, ASSIST_CLOCK_TICK, false) < 4194304);
    CHECK(test, evplan_step_bound(&bench.plan, 0, POSTING_FOREIGN_CALENDAR_EVENT_SET, true) < 4194304);
}

static void t_posting_plan_builds_in_both_modes(ctest_t *test) {
    CHECK(test, posting_bench_open(&bench, EVWIRE_BENCH, &wire_report));
    CHECK_EQ_U64(test, (uint64_t)wire_report.finding, 0);
    CHECK(test, bench.plan.built);
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_U64(test, (uint64_t)wire_report.finding, 0);
    CHECK(test, bench.plan.built);
    check_step_bounds(test);
}

static void t_every_post_move_runs_by_event(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, 1u);
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "First"), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_DRAFTED), 1);
    CHECK_EQ_I64(test, call_edit(1, 2, 2, "Second"), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_DRAFTED), 1);
    CHECK_EQ_I64(test, call_approve(1, 2, 2, 9), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_APPROVED), 1);
    CHECK_EQ_I64(test, call_sched(1, 2, 2, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_SCHEDULED), 1);
    CHECK_EQ_I64(test, call_sched(1, 2, 2, POSTING_BENCH_START_UTC + 200), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_SCHEDULED), 1);
    CHECK_EQ_I64(test, call_stale(1, 2, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_STALE), 1);
    CHECK_EQ_I64(test, call_edit(1, 3, 1, "Third"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_reject(1, 3, 2, "no"), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_REJECTED), 1);
    CHECK_EQ_I64(test, call_edit(1, 4, 2, "Fourth"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_withdraw(1, 4, 2, "stop"), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_WITHDRAWN), 1);
    CHECK_EQ_I64(test, call_edit(1, 5, 2, "Fifth"), EVSTEP_DONE);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), post_id)->state, 1);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), post_id)->revision, 5);
}

static void t_every_pub_move_runs_by_event(ctest_t *test) {
    uint8_t key_one[EDITORIAL_ID_BYTES];
    uint8_t key_two[EDITORIAL_ID_BYTES];
    pub_id_of(1, 1, key_one);
    pub_id_of(2, 1, key_two);
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Api"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 9), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(1, 1, 1, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_flight(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_unknown(1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_live(1, 1, 1, 0), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_live(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, publications_by_id(posting_bench_pubs(&bench), key_one)->state, 3);
    CHECK_EQ_U64(test, publications_by_id(posting_bench_pubs(&bench), key_one)->confirmed, 1);
    CHECK_EQ_I64(test, call_draft(2, 1, 1, "Retry"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(2, 1, 2, 9), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(2, 1, 1, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(2, 1, 2, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_wait(2, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(2, 1, 2, 2), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_failed(2, 1, 2, 0), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_wait(2, 1, 2, 2), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_live(2, 1, 2, 0), EVSTEP_DONE);
    CHECK_EQ_U64(test, publications_by_id(posting_bench_pubs(&bench), key_two)->state, 3);
}

static void t_refused_post_moves_emit_rejected(ctest_t *test) {
    editorial_approve_wanted cut_req;
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, call_draft(1, 1, 3, "Bot"), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Ok"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(1, 1, 2, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, call_due(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    memset(&cut_req, 0, sizeof cut_req);
    posting_bench_id(cut_req.post_id, 0x10u, 1u);
    cut_req.revision = 1;
    cut_req.person = 9;
    cut_req.cut_mask = 1;
    cut_req.actor = 2;
    CHECK(test, posting_bench_approval_hash(&bench, cut_req.post_id, cut_req.content_hash));
    CHECK_EQ_I64(test, posting_bench_approve_ex(&bench, &cut_req), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 5);
    CHECK_EQ_I64(test, call_approve(1, 1, 1, 9), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 9), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_edit(1, 2, 2, "Nope"), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, call_stale(1, 1, 2, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, call_withdraw(1, 1, 2, "stop"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(1, 1, 1, 2), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
}

static void t_refused_pub_moves_emit_rejected(ctest_t *test) {
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Api"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 9), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(1, 1, 1, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(1, 1, 1, 3), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, call_due(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_wait(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, send_flight(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, send_unknown(1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, send_flight(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, send_live(1, 1, 1, 0), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_failed(1, 1, 1, 0), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
}

static void t_old_log_replays_to_same_state(ctest_t *test) {
    static posts_state posts_before;
    static publications_book pubs_before;
    static posting_alerts_state alerts_before;
    static posting_facts_state view_before;
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Old log draft"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 9), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(1, 1, 2, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    memcpy(&posts_before, posting_bench_posts(&bench), sizeof posts_before);
    memcpy(&pubs_before, posting_bench_pubs(&bench), sizeof pubs_before);
    memcpy(&alerts_before, posting_bench_alerts(&bench), sizeof alerts_before);
    memcpy(&view_before, posting_bench_view_messages(&bench), sizeof view_before);
    CHECK_EQ_U64(test, view_before.summary.waiting_count, 0u);
    CHECK(test, posting_bench_restart(&bench));
    CHECK(test, posting_bench_alerts(&bench)->has_started != 0);
    alerts_before.has_started = 1u;
    alerts_before.started_us = posting_bench_alerts(&bench)->started_us;
    CHECK_EQ_MEM(test, &posts_before, sizeof posts_before, posting_bench_posts(&bench), sizeof posts_before);
    CHECK_EQ_MEM(test, &pubs_before, sizeof pubs_before, posting_bench_pubs(&bench), sizeof pubs_before);
    CHECK_EQ_MEM(test, &alerts_before, sizeof alerts_before, posting_bench_alerts(&bench), sizeof alerts_before);
    CHECK_EQ_MEM(test, &view_before, sizeof view_before, posting_bench_view_messages(&bench), sizeof view_before);
}

static void t_summary_replays_from_log(ctest_t *test) {
    mail_waiting_for_posting summary = {.oldest_received_utc = POSTING_BENCH_START_UTC - 40,
                                    .waiting_count = 5u, .replies_pending_count = 2u};
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, posting_bench_routed(&bench, POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, &summary,
                                            sizeof summary), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_view_messages(&bench)->summary.waiting_count, 5u);
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_U64(test, posting_bench_view_messages(&bench)->summary.waiting_count, 5u);
    CHECK_EQ_I64(test, posting_bench_view_messages(&bench)->summary.oldest_received_utc,
                 POSTING_BENCH_START_UTC - 40);
}

static void t_manual_and_non_retryable_pub_refusals(ctest_t *test) {
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, call_draft(1, 1, 1, "Manual"), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_approve(1, 1, 2, 9), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_sched(1, 1, 1, POSTING_BENCH_START_UTC + 100), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(1, 1, 2, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_flight(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, send_failed(1, 1, 1, 0), EVSTEP_DONE);
    CHECK_EQ_I64(test, call_due(1, 1, 2, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
    CHECK_EQ_I64(test, call_due(1, 1, 2, 2), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_wait(1, 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, send_wait(1, 1, 2, 3), EVSTEP_DONE);
    CHECK_EQ_U64(test, rejected_reason(&bench), 6);
}

CTEST_SUITE("posting_system",
            {"posting_system_declares_editorial_channels_and_assist",
             t_posting_system_declares_editorial_channels_and_assist},
            {"posting_plan_builds_in_both_modes", t_posting_plan_builds_in_both_modes},
            {"every_post_move_runs_by_event", t_every_post_move_runs_by_event},
            {"every_pub_move_runs_by_event", t_every_pub_move_runs_by_event},
            {"refused_post_moves_emit_rejected", t_refused_post_moves_emit_rejected},
            {"refused_pub_moves_emit_rejected", t_refused_pub_moves_emit_rejected},
            {"old_log_replays_to_same_state", t_old_log_replays_to_same_state},
            {"summary_replays_from_log", t_summary_replays_from_log},
            {"manual_and_non_retryable_pub_refusals", t_manual_and_non_retryable_pub_refusals})

