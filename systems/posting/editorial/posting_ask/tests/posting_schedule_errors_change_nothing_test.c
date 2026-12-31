#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"
#include "systems/posting/editorial/posting_view/posting_view.h"

enum {
    PS_ERR_ROW_COUNT = 21,
    PS_ERR_ARGS_MAX = 256,
    PS_ERR_REPLY_MAX = 4096,
    PS_ERR_OUTS_MAX = 4,
    PS_ERR_EVENT_S = 216000,
    PS_ERR_LATE_EVENT_S = 39600
};

enum ps_err_setup {
    PS_ERR_BASE = 0,
    PS_ERR_APPROVED = 2,
    PS_ERR_BEING_SENT = 3,
    PS_ERR_REJECTED = 4,
    PS_ERR_WITHDRAWN = 5,
    PS_ERR_BAD_HASH = 6,
    PS_ERR_TOO_FEW_PICTURES = 7,
    PS_ERR_HANDED_OVER = 8,
    PS_ERR_ONLINE = 9,
    PS_ERR_LATE_APPROVAL = 10
};

typedef struct ps_err_row {
    const char *label;
    uint32_t person;
    uint32_t setup;
    uint8_t caller;
    uint8_t outcome;
    uint8_t reason;
    uint8_t reserved;
    const char *args;
} ps_err_row;

typedef struct ps_err_snap {
    posting_ask_access access;
    posts_state posts;
    publications_book pubs;
    drafting_state drafting;
    rules_state rules;
    posting_content_state content;
    schedule_state schedule;
    week_batch_state week_batch;
    pub_follow_state follow;
    pub_marks_state marks;
    posting_alerts_state alerts;
} ps_err_snap;

typedef struct ps_err_sink {
    uint16_t kinds[PS_ERR_OUTS_MAX];
    uint32_t lengths[PS_ERR_OUTS_MAX];
    unsigned char bytes[PS_ERR_OUTS_MAX][PS_ERR_REPLY_MAX];
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
} ps_err_sink;

static const char ps_err_audit_selector[] = "editorial.posting_access";
static const char ps_err_audit_fields[] = "audits,audit_head,audit_count,audit_total";

static const ps_err_row ps_err_rows[PS_ERR_ROW_COUNT] = {
    {.label = "caller_not_person", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_READER,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_CALLER_CLASS, .args = "{}"},
    {.label = "person_zero", .person = 0u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_CALLER_CLASS, .args = "{}"},
    {.label = "not_editor", .person = 6u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_ROLE_DENIED, .args = "{}"},
    {.label = "bad_json", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS, .args = "{"},
    {.label = "non_object", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS, .args = "[]"},
    {.label = "both_at_and_due_utc", .person = 5u, .setup = PS_ERR_APPROVED, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_BAD_ARGS,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"at\":\"now\",\"due_utc\":1801000000}"},
    {.label = "missing_post_id", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS, .args = "{\"at\":\"now\"}"},
    {.label = "bad_due_utc_type", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":\"soon\"}"},
    {.label = "unknown_arg", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"extra\":1}"},
    {.label = "post_not_found", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_NOT_FOUND, .reason = POSTING_REASON_POST_NOT_FOUND,
     .args = "{\"post_id\":\"10000000000000000000000000000099\",\"at\":\"now\"}"},
    {.label = "being_sent", .person = 5u, .setup = PS_ERR_BEING_SENT, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_APPROVAL_REFUSED,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"at\":\"now\"}"},
    {.label = "unapproved_utc", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_BAD_TRANSITION,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1800000100}"},
    {.label = "unapproved_at", .person = 5u, .setup = PS_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_BAD_TRANSITION,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"at\":\"now\"}"},
    {.label = "rejected_post", .person = 5u, .setup = PS_ERR_REJECTED, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_BAD_TRANSITION,
     .args = "{\"post_id\":\"10000000000000000000000000000001\"}"},
    {.label = "withdrawn_post", .person = 5u, .setup = PS_ERR_WITHDRAWN, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_BAD_TRANSITION,
     .args = "{\"post_id\":\"10000000000000000000000000000001\"}"},
    {.label = "approved_hash_mismatch", .person = 5u, .setup = PS_ERR_BAD_HASH, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_BAD_RULE,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"at\":\"now\"}"},
    {.label = "too_few_pictures", .person = 5u, .setup = PS_ERR_TOO_FEW_PICTURES, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_TOO_FEW_PICTURES,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1800000100}"},
    {.label = "already_handed_over", .person = 5u, .setup = PS_ERR_HANDED_OVER, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_BAD_TRANSITION,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"at\":\"now\"}"},
    {.label = "utc_after_event_start", .person = 5u, .setup = PS_ERR_APPROVED, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_TIME_REFUSED,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1800216001}"},
    {.label = "utc_too_late", .person = 5u, .setup = PS_ERR_APPROVED, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_TIME_REFUSED,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1799978399}"},
    {.label = "bad_at_text", .person = 5u, .setup = PS_ERR_APPROVED, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_TIME_REFUSED,
     .args = "{\"post_id\":\"10000000000000000000000000000001\",\"at\":\"later\"}"},
};

static posting_ask_bench ps_err_bench;
static ps_err_snap ps_err_before;
static posting_facts_state ps_err_messages;
static posting_setup_state ps_err_owners;
static posting_view_scratch ps_err_view_scratch;
static ps_err_sink ps_err_sink_state;
static unsigned char ps_err_answer_buf[sizeof(editorial_posting_answered) + PS_ERR_REPLY_MAX];

static unsigned char *ps_err_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    ps_err_sink *sink = out->host;
    uint32_t slot = sink->reserves;
    sink->reserves += 1u;
    if (slot >= PS_ERR_OUTS_MAX || length > PS_ERR_REPLY_MAX) return NULL;
    sink->kinds[slot] = kind;
    sink->lengths[slot] = length;
    memset(sink->bytes[slot], 0, length);
    return sink->bytes[slot];
}

static void ps_err_commit(ev_out *out) {
    ps_err_sink *sink = out->host;
    sink->commits += 1u;
}

static void *ps_err_get_scratch(ev_out *out, uint32_t *bytes) {
    ps_err_sink *sink = out->host;
    *bytes = sink->scratch_bytes;
    return sink->scratch_bytes == 0u ? NULL : &ps_err_view_scratch;
}

static void ps_err_capture(ps_err_snap *snap) {
    snap->access = *posting_ask_bench_access();
    snap->posts = *posting_ask_bench_posts();
    snap->pubs = *posting_ask_bench_pubs();
    snap->drafting = *posting_ask_bench_drafting();
    snap->rules = *posting_ask_bench_rules();
    snap->content = *posting_ask_bench_content();
    snap->schedule = *posting_ask_bench_schedule();
    snap->week_batch = *posting_ask_bench_week_batch();
    snap->follow = *posting_ask_bench_follow();
    snap->marks = *posting_ask_bench_marks();
    snap->alerts = *posting_ask_bench_alerts();
}

static void ps_err_apply_audit(posting_ask_access *access, const editorial_posting_audited *audit) {
    uint32_t slot = access->audit_head % POSTING_ASK_AUDIT_CAP;
    access->audits[slot] = *audit;
    access->audit_head = (slot + 1u) % POSTING_ASK_AUDIT_CAP;
    if (access->audit_count < POSTING_ASK_AUDIT_CAP) access->audit_count += 1u;
    if (access->audit_total < UINT32_MAX) access->audit_total += 1u;
}

static void ps_err_check_reads_first(ctest_t *test) {
    CHECK(test, memcmp(posting_ask_bench_posts(), &ps_err_before.posts, sizeof ps_err_before.posts) == 0);
    CHECK(test, memcmp(posting_ask_bench_pubs(), &ps_err_before.pubs, sizeof ps_err_before.pubs) == 0);
    CHECK(test, memcmp(posting_ask_bench_drafting(), &ps_err_before.drafting, sizeof ps_err_before.drafting) == 0);
    CHECK(test, memcmp(posting_ask_bench_rules(), &ps_err_before.rules, sizeof ps_err_before.rules) == 0);
    CHECK(test, memcmp(posting_ask_bench_content(), &ps_err_before.content, sizeof ps_err_before.content) == 0);
}

static void ps_err_check_reads_same(ctest_t *test) {
    ps_err_check_reads_first(test);
    CHECK(test, memcmp(posting_ask_bench_schedule(), &ps_err_before.schedule, sizeof ps_err_before.schedule) == 0);
    CHECK(test, memcmp(posting_ask_bench_week_batch(), &ps_err_before.week_batch, sizeof ps_err_before.week_batch) == 0);
    CHECK(test, memcmp(posting_ask_bench_follow(), &ps_err_before.follow, sizeof ps_err_before.follow) == 0);
    CHECK(test, memcmp(posting_ask_bench_marks(), &ps_err_before.marks, sizeof ps_err_before.marks) == 0);
    CHECK(test, memcmp(posting_ask_bench_alerts(), &ps_err_before.alerts, sizeof ps_err_before.alerts) == 0);
}

static void ps_err_check_unchanged(ctest_t *test, const editorial_posting_audited *audit) {
    static posting_ask_access expected_access;
    expected_access = ps_err_before.access;
    CHECK(test, strcmp(ps_err_audit_selector, "editorial.posting_access") == 0);
    CHECK(test, strlen(ps_err_audit_fields) > 0u);
    if (audit != NULL) ps_err_apply_audit(&expected_access, audit);
    CHECK(test, memcmp(posting_ask_bench_access(), &expected_access, sizeof expected_access) == 0);
    ps_err_check_reads_same(test);
}

static void ps_err_setup_plan(ctest_t *test, uint32_t setup) {
    posts_entry *entry = &posting_ask_bench_posts()->entries[0];
    schedule_entry *plan = &posting_ask_bench_schedule()->entries[0];
    if (setup == PS_ERR_BAD_HASH) {
        CHECK(test, posting_ask_bench_mark_approved(0u));
        entry->approved_hash[0] ^= 1u;
    }
    if (setup == PS_ERR_TOO_FEW_PICTURES) {
        CHECK(test, posting_ask_bench_mark_approved(0u));
        posting_ask_bench_content()->channels[0].has_desc = 1u;
        posting_ask_bench_content()->channels[0].desc.image_min = 1u;
    }
    if (setup == PS_ERR_HANDED_OVER) {
        CHECK(test, posting_ask_bench_mark_approved(0u));
        plan->due_utc = POSTING_ASK_BENCH_START_UTC - 7200;
        plan->state = EDITORIAL_POST_SCHEDULED_STATE;
        plan->channel = 1u;
        plan->fired = 1u;
    }
}

static void ps_err_setup_state(ctest_t *test, uint32_t setup) {
    posts_entry *entry = &posting_ask_bench_posts()->entries[0];
    posting_ask_bench_pub_spec sent_pub = {.due_utc = POSTING_ASK_BENCH_START_UTC, .num = 1u, .post = 1u,
                                           .revision = 2u, .channel = 1u, .state = EDITORIAL_PUB_IN_FLIGHT_STATE,
                                           .mode = EDITORIAL_MODE_API};
    if (setup == PS_ERR_APPROVED) CHECK(test, posting_ask_bench_mark_approved(0u));
    if (setup == PS_ERR_BEING_SENT) {
        CHECK(test, posting_ask_bench_mark_approved(0u));
        CHECK(test, posting_ask_bench_seed_pub(&sent_pub));
        posting_ask_bench_content()->pubs[0].sent.has_left = 1u;
    }
    if (setup == PS_ERR_REJECTED) entry->state = EDITORIAL_POST_REJECTED_STATE;
    if (setup == PS_ERR_WITHDRAWN) entry->state = EDITORIAL_POST_WITHDRAWN_STATE;
    ps_err_setup_plan(test, setup);
}

static void ps_err_prepare(ctest_t *test, uint32_t setup) {
    static const rules_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800,
                                        .dst_start = {.month = 3, .hour_utc = 1},
                                        .dst_end = {.month = 10, .hour_utc = 1}};
    static const rules_cadence_set rhythm = {.lead_s = 86400, .max_per_day = 1, .channel = 1, .pref_hour = 18};
    int64_t offset = setup == PS_ERR_LATE_APPROVAL ? PS_ERR_LATE_EVENT_S : PS_ERR_EVENT_S;
    posting_ask_bench_post_spec post = {.num = 1u, .channel = 1u,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + offset,
                                        .text = "Sched body"};
    CHECK(test, posting_ask_bench_open(&ps_err_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ps_err_bench, 5u, POSTING_ROLE_EDITOR), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ps_err_bench, 5u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ps_err_bench, 6u, POSTING_ROLE_READER), EVTEST_OK);
    CHECK_EQ_U64(test, rules_apply_zone(posting_ask_bench_rules(), &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_ask_bench_rules(), &rhythm), RULES_OK);
    CHECK(test, posting_ask_bench_seed_post(&post, NULL));
    ps_err_setup_state(test, setup);
}

static void ps_err_fill_view_reads(ev_view_read reads[12]) {
    reads[0] = (ev_view_read){.state = posting_ask_bench_posts(), .bytes = sizeof(posts_state)};
    reads[1] = (ev_view_read){.state = posting_ask_bench_pubs(), .bytes = sizeof(publications_book)};
    reads[2] = (ev_view_read){.state = posting_ask_bench_drafting(), .bytes = sizeof(drafting_state)};
    reads[3] = (ev_view_read){.state = posting_ask_bench_alerts(), .bytes = sizeof(posting_alerts_state)};
    reads[4] = (ev_view_read){.state = posting_ask_bench_marks(), .bytes = sizeof(pub_marks_state)};
    reads[5] = (ev_view_read){.state = posting_ask_bench_content(), .bytes = sizeof(posting_content_state)};
    reads[6] = (ev_view_read){.state = posting_ask_bench_rules(), .bytes = sizeof(rules_state)};
    reads[7] = (ev_view_read){.state = posting_ask_bench_week_batch(), .bytes = sizeof(week_batch_state)};
    reads[8] = (ev_view_read){.state = posting_ask_bench_follow(), .bytes = sizeof(pub_follow_state)};
    reads[9] = (ev_view_read){.state = &ps_err_messages, .bytes = sizeof ps_err_messages};
    reads[10] = (ev_view_read){.state = &ps_err_owners, .bytes = sizeof ps_err_owners};
    reads[11] = (ev_view_read){.state = posting_ask_bench_schedule(), .bytes = sizeof(schedule_state)};
}

static void ps_err_check_view_error(ctest_t *test, bool with_facts) {
    static const uint16_t indices[12] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u};
    static ev_view_read reads[12];
    editorial_posting_answered answer;
    ev_view view = {.reads = reads, .slots = indices, .read_count = with_facts ? 12u : 0u,
                    .slot_count = with_facts ? 12u : 0u, .system = 1u};
    static const ev_out_ops ps_err_out_ops = {.reserve = ps_err_reserve, .commit = ps_err_commit, .scratch = ps_err_get_scratch};
    ev_out out = {.ops = &ps_err_out_ops, .host = &ps_err_sink_state};
    ev_head head;
    call_reply fixed;
    ps_err_fill_view_reads(reads);
    memset(&ps_err_messages, 0, sizeof ps_err_messages);
    memset(&ps_err_owners, 0, sizeof ps_err_owners);
    memset(&ps_err_sink_state, 0, sizeof ps_err_sink_state);
    CHECK(test, posting_ask_bench_answer(&ps_err_bench, &answer));
    CHECK(test, posting_ask_bench_copy(&ps_err_bench, EDITORIAL_POSTING_ANSWERED, ps_err_answer_buf,
                                       sizeof ps_err_answer_buf));
    view.tail = ps_err_answer_buf + sizeof answer;
    view.tail_bytes = answer.tail_bytes;
    ps_err_sink_state.scratch_bytes = with_facts ? sizeof ps_err_view_scratch : 0u;
    head = (ev_head){.kind = EDITORIAL_POSTING_ANSWERED, .len = (uint32_t)sizeof answer + answer.tail_bytes,
                     .seq = 2u, .time_us = (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000};
    posting_view_module.handlers[0].handle(&view, &head, ps_err_answer_buf, &out);
    CHECK_EQ_U64(test, ps_err_sink_state.reserves, 1u);
    CHECK_EQ_U64(test, ps_err_sink_state.commits, 1u);
    CHECK_EQ_U64(test, ps_err_sink_state.kinds[0], EDITORIAL_CALL_REPLY);
    memcpy(&fixed, ps_err_sink_state.bytes[0], sizeof fixed);
    CHECK_EQ_U64(test, fixed.is_error, 1u);
}

static void ps_err_run_row(ctest_t *test, const ps_err_row *row) {
    editorial_posting_answered answer;
    editorial_posting_audited audit;
    uint32_t args_bytes = (uint32_t)strlen(row->args);
    call_request req = {.ticket = {.conn = 11u, .person = row->person, .tool = POSTING_TOOL_SCHEDULE,
                                   .caller = row->caller},
                        .starts = 100u,
                        .address = {.system = 1u, .slot = EDITORIAL_SCOPE},
                        .args_bytes = args_bytes};
    ps_err_prepare(test, row->setup);
    ps_err_capture(&ps_err_before);
    CHECK_EQ_I64(test, posting_ask_bench_ask_raw(&ps_err_bench, &req,
                                                 (const unsigned char *)row->args, args_bytes),
                 EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&ps_err_bench.kit.bench), 2u);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ps_err_bench, EDITORIAL_POSTING_ANSWERED), 1u);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ps_err_bench, EDITORIAL_POSTING_AUDITED), 1u);
    CHECK(test, posting_ask_bench_answer(&ps_err_bench, &answer));
    CHECK(test, posting_ask_bench_audit(&ps_err_bench, &audit));
    CHECK_EQ_U64(test, answer.outcome, row->outcome);
    CHECK_EQ_U64(test, answer.reason, row->reason);
    ps_err_check_view_error(test, true);
    ps_err_check_unchanged(test, &audit);
}

static void t_posting_schedule_errors_table_changes_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < PS_ERR_ROW_COUNT; index++) {
        ps_err_run_row(test, &ps_err_rows[index]);
    }
}

static void ps_err_check_simple_refusal(ctest_t *test, const char *args, uint8_t reason) {
    editorial_posting_answered answer;
    editorial_posting_audited audit;
    posting_ask_bench_call call = {.tool = POSTING_TOOL_SCHEDULE, .caller = CALL_CALLER_PERSON,
                                   .person = 5u, .args = args};
    ps_err_capture(&ps_err_before);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ps_err_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&ps_err_bench.kit.bench), 2u);
    CHECK(test, posting_ask_bench_answer(&ps_err_bench, &answer));
    CHECK(test, posting_ask_bench_audit(&ps_err_bench, &audit));
    CHECK_EQ_U64(test, answer.reason, reason);
    ps_err_check_view_error(test, true);
    ps_err_check_unchanged(test, &audit);
}

static void t_posting_schedule_rhythm_and_online_change_nothing(ctest_t *test) {
    static const char args[] = "{\"post_id\":\"10000000000000000000000000000001\"}";
    posting_ask_bench_pub_spec live_pub = {.due_utc = POSTING_ASK_BENCH_START_UTC - 600, .num = 1u, .post = 1u,
                                           .revision = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                           .mode = EDITORIAL_MODE_API, .remote_id = "77"};
    ps_err_prepare(test, PS_ERR_LATE_APPROVAL);
    CHECK(test, posting_ask_bench_mark_approved(0u));
    posting_ask_bench_rules()->channels[0].pref_hour = 9u;
    ps_err_check_simple_refusal(test, args, POSTING_REASON_TIME_REFUSED);
    ps_err_prepare(test, PS_ERR_APPROVED);
    CHECK(test, posting_ask_bench_seed_pub(&live_pub));
    ps_err_check_simple_refusal(test, args, POSTING_REASON_BAD_TRANSITION);
}

static void t_posting_schedule_unavailable_changes_nothing(ctest_t *test) {
    call_request req = {.ticket = {.conn = 11u, .person = 5u, .tool = POSTING_TOOL_SCHEDULE,
                                   .caller = CALL_CALLER_PERSON},
                        .starts = 100u,
                        .address = {.system = 1u, .slot = EDITORIAL_SCOPE},
                        .args_bytes = 2u};
    ev_view view = {.system = 1u, .base = EDITORIAL_SCOPE * EV_SCOPE_KINDS,
                    .tail = (const unsigned char *)"{}", .tail_bytes = 2u};
    static const ev_out_ops ps_err_out_ops = {.reserve = ps_err_reserve, .commit = ps_err_commit, .scratch = ps_err_get_scratch};
    ev_out out = {.ops = &ps_err_out_ops, .host = &ps_err_sink_state};
    ev_head head = {.kind = EDITORIAL_CALL_ASKED, .len = CALL_REQUEST_BYTES + 2u, .seq = 1u,
                    .time_us = (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000};
    editorial_posting_answered answer;
    ps_err_prepare(test, PS_ERR_BASE);
    ps_err_capture(&ps_err_before);
    memset(&ps_err_sink_state, 0, sizeof ps_err_sink_state);
    memcpy(ps_err_answer_buf, &req, sizeof req);
    memcpy(ps_err_answer_buf + sizeof req, "{}", 2u);
    posting_ask_module.handlers[0].handle(&view, &head, ps_err_answer_buf, &out);
    CHECK_EQ_U64(test, ps_err_sink_state.reserves, 2u);
    CHECK_EQ_U64(test, ps_err_sink_state.kinds[0], EDITORIAL_POSTING_ANSWERED);
    CHECK_EQ_U64(test, ps_err_sink_state.kinds[1], EDITORIAL_POSTING_AUDITED);
    memcpy(&answer, ps_err_sink_state.bytes[0], sizeof answer);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_UNAVAILABLE);
    ps_err_check_unchanged(test, NULL);
}

static posting_ask_scratch ps_err_ask_scratch;

static void *ps_err_get_ask_scratch(ev_out *out, uint32_t *bytes) {
    ps_err_sink *sink = out->host;
    *bytes = sink->scratch_bytes;
    return sink->scratch_bytes == 0u ? NULL : &ps_err_ask_scratch;
}

static void ps_err_fill_ask_reads(ev_view_read reads[11]) {
    reads[0] = (ev_view_read){.state = posting_ask_bench_access(), .bytes = sizeof(posting_ask_access)};
    reads[1] = (ev_view_read){.state = posting_ask_bench_posts(), .bytes = sizeof(posts_state)};
    reads[2] = (ev_view_read){.state = posting_ask_bench_pubs(), .bytes = sizeof(publications_book)};
    reads[3] = (ev_view_read){.state = posting_ask_bench_drafting(), .bytes = sizeof(drafting_state)};
    reads[4] = (ev_view_read){.state = posting_ask_bench_rules(), .bytes = sizeof(rules_state)};
    reads[5] = (ev_view_read){.state = posting_ask_bench_content(), .bytes = sizeof(posting_content_state)};
    reads[6] = (ev_view_read){.state = posting_ask_bench_schedule(), .bytes = sizeof(schedule_state)};
    reads[7] = (ev_view_read){.state = posting_ask_bench_week_batch(), .bytes = sizeof(week_batch_state)};
    reads[8] = (ev_view_read){.state = posting_ask_bench_follow(), .bytes = sizeof(pub_follow_state)};
    reads[9] = (ev_view_read){.state = posting_ask_bench_marks(), .bytes = sizeof(pub_marks_state)};
    reads[10] = (ev_view_read){.state = posting_ask_bench_alerts(), .bytes = sizeof(posting_alerts_state)};
}

static void t_posting_schedule_tail_mismatch_changes_nothing(ctest_t *test) {
    static const uint16_t indices[11] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u};
    static ev_view_read reads[11];
    call_request req = {.ticket = {.conn = 11u, .person = 5u, .tool = POSTING_TOOL_SCHEDULE,
                                   .caller = CALL_CALLER_PERSON},
                        .starts = 100u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}, .args_bytes = 3u};
    ev_view view = {.reads = reads, .slots = indices, .read_count = 11u, .slot_count = 11u, .system = 1u,
                    .base = EDITORIAL_SCOPE * EV_SCOPE_KINDS, .tail = (const unsigned char *)"{}",
                    .tail_bytes = 2u};
    static const ev_out_ops ps_err_ask_out_ops = {.reserve = ps_err_reserve, .commit = ps_err_commit, .scratch = ps_err_get_ask_scratch};
    ev_out out = {.ops = &ps_err_ask_out_ops, .host = &ps_err_sink_state};
    ev_head head = {.kind = EDITORIAL_CALL_ASKED, .len = CALL_REQUEST_BYTES + 2u, .seq = 1u,
                    .time_us = (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000};
    editorial_posting_answered answer;
    ps_err_prepare(test, PS_ERR_BASE);
    ps_err_fill_ask_reads(reads);
    ps_err_capture(&ps_err_before);
    memset(&ps_err_sink_state, 0, sizeof ps_err_sink_state);
    ps_err_sink_state.scratch_bytes = sizeof ps_err_ask_scratch;
    memcpy(ps_err_answer_buf, &req, sizeof req);
    memcpy(ps_err_answer_buf + sizeof req, "{}", 2u);
    posting_ask_module.handlers[0].handle(&view, &head, ps_err_answer_buf, &out);
    CHECK_EQ_U64(test, ps_err_sink_state.reserves, 2u);
    CHECK_EQ_U64(test, ps_err_sink_state.kinds[0], EDITORIAL_POSTING_ANSWERED);
    CHECK_EQ_U64(test, ps_err_sink_state.kinds[1], EDITORIAL_POSTING_AUDITED);
    memcpy(&answer, ps_err_sink_state.bytes[0], sizeof answer);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_INVALID);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_BAD_ARGS);
    ps_err_check_unchanged(test, NULL);
}

CTEST_SUITE("posting_schedule_errors_change_nothing",
            {"errors_table_changes_nothing", t_posting_schedule_errors_table_changes_nothing},
            {"tail_mismatch_changes_nothing", t_posting_schedule_tail_mismatch_changes_nothing},
            {"rhythm_and_online_change_nothing", t_posting_schedule_rhythm_and_online_change_nothing},
            {"unavailable_changes_nothing", t_posting_schedule_unavailable_changes_nothing})
