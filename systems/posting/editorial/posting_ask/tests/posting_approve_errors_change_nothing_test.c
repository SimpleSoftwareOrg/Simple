#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"
#include "systems/posting/editorial/posting_view/posting_view.h"

enum {
    PA_ERR_ROW_COUNT = 18,
    PA_ERR_ARGS_MAX = 256,
    PA_ERR_REPLY_MAX = 4096,
    PA_ERR_OUTS_MAX = 4,
    PA_ERR_EVENT_S = 216000
};

enum pa_err_setup {
    PA_ERR_BASE = 0,
    PA_ERR_ALREADY_APPROVED = 2,
    PA_ERR_BEING_SENT = 3,
    PA_ERR_CUT_FIELD = 4,
    PA_ERR_RESTRICTED_TERM = 5,
    PA_ERR_FORBIDDEN_PRICE = 6,
    PA_ERR_INVALID_UTF8 = 7,
    PA_ERR_TOO_FEW_PICTURES = 8,
    PA_ERR_STALE_HASH = 9,
    PA_ERR_PLACE_CHANGED = 10,
    PA_ERR_DAY_CHANGED = 11,
    PA_ERR_RULE_CHANGED = 12
};

typedef struct pa_err_row {
    const char *label;
    uint32_t person;
    uint32_t setup;
    uint8_t caller;
    uint8_t outcome;
    uint8_t reason;
    uint8_t needs_hash;
    const char *args_format;
} pa_err_row;

typedef struct pa_err_snap {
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
} pa_err_snap;

typedef struct pa_err_sink {
    uint16_t kinds[PA_ERR_OUTS_MAX];
    uint32_t lengths[PA_ERR_OUTS_MAX];
    unsigned char bytes[PA_ERR_OUTS_MAX][PA_ERR_REPLY_MAX];
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
} pa_err_sink;

static const char pa_err_post_hex[] = "10000000000000000000000000000001";
static const char pa_err_missing_hex[] = "10000000000000000000000000000099";
static const char pa_err_nonzero_hash[] = "1111111111111111111111111111111111111111111111111111111111111111";
static const char pa_err_audit_selector[] = "editorial.posting_access";
static const char pa_err_audit_fields[] = "audits,audit_head,audit_count,audit_total";

static const pa_err_row pa_err_rows[PA_ERR_ROW_COUNT] = {
    {.label = "caller_not_person", .person = 5u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_READER,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_CALLER_CLASS, .args_format = "{}"},
    {.label = "person_zero", .person = 0u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_CALLER_CLASS, .args_format = "{}"},
    {.label = "not_approver", .person = 6u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_NOT_APPROVER, .args_format = "{}"},
    {.label = "bad_json", .person = 5u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS, .args_format = "{"},
    {.label = "non_object", .person = 5u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS, .args_format = "[]"},
    {.label = "missing_post_id", .person = 5u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS,
     .args_format = "{\"content_hash\":\"%s\"}"},
    {.label = "missing_hash", .person = 5u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS,
     .args_format = "{\"post_id\":\"%s\"}"},
    {.label = "unknown_arg", .person = 5u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_INVALID, .reason = POSTING_REASON_BAD_ARGS, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\",\"extra\":1}"},
    {.label = "post_not_found", .person = 5u, .setup = PA_ERR_BASE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_NOT_FOUND, .reason = POSTING_REASON_POST_NOT_FOUND,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "already_approved", .person = 5u, .setup = PA_ERR_ALREADY_APPROVED, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_BAD_TRANSITION, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "being_sent", .person = 5u, .setup = PA_ERR_BEING_SENT, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_APPROVAL_REFUSED, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "cut_field", .person = 5u, .setup = PA_ERR_CUT_FIELD, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_CUT_FIELD, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "restricted_term", .person = 5u, .setup = PA_ERR_RESTRICTED_TERM, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_RESTRICTED_TERM, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "forbidden_price", .person = 5u, .setup = PA_ERR_FORBIDDEN_PRICE, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_FORBIDDEN_PRICE, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "invalid_utf8_text", .person = 5u, .setup = PA_ERR_INVALID_UTF8, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_INVALID_UTF8, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "too_few_pictures", .person = 5u, .setup = PA_ERR_TOO_FEW_PICTURES, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_TOO_FEW_PICTURES, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "stale_hash", .person = 5u, .setup = PA_ERR_STALE_HASH, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_STALE_HASH, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
    {.label = "place_changed", .person = 5u, .setup = PA_ERR_PLACE_CHANGED, .caller = CALL_CALLER_PERSON,
     .outcome = POSTING_OUTCOME_REFUSED, .reason = POSTING_REASON_PLACE_CHANGED, .needs_hash = 1u,
     .args_format = "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}"},
};

static posting_ask_bench pa_err_bench;
static pa_err_snap pa_err_before;
static posting_facts_state pa_err_messages;
static posting_setup_state pa_err_owners;
static posting_view_scratch pa_err_view_scratch;
static pa_err_sink pa_err_sink_state;
static unsigned char pa_err_answer_buf[sizeof(editorial_posting_answered) + PA_ERR_REPLY_MAX];
static char pa_err_args[PA_ERR_ARGS_MAX];
static char pa_err_hash_hex[65];

static unsigned char *pa_err_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    pa_err_sink *sink = out->host;
    uint32_t slot = sink->reserves;
    sink->reserves += 1u;
    if (slot >= PA_ERR_OUTS_MAX || length > PA_ERR_REPLY_MAX) return NULL;
    sink->kinds[slot] = kind;
    sink->lengths[slot] = length;
    memset(sink->bytes[slot], 0, length);
    return sink->bytes[slot];
}

static void pa_err_commit(ev_out *out) {
    pa_err_sink *sink = out->host;
    sink->commits += 1u;
}

static void *pa_err_get_scratch(ev_out *out, uint32_t *bytes) {
    pa_err_sink *sink = out->host;
    *bytes = sink->scratch_bytes;
    return sink->scratch_bytes == 0u ? NULL : &pa_err_view_scratch;
}

static void pa_err_capture(pa_err_snap *snap) {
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

static void pa_err_apply_audit(posting_ask_access *access, const editorial_posting_audited *audit) {
    uint32_t slot = access->audit_head % POSTING_ASK_AUDIT_CAP;
    access->audits[slot] = *audit;
    access->audit_head = (slot + 1u) % POSTING_ASK_AUDIT_CAP;
    if (access->audit_count < POSTING_ASK_AUDIT_CAP) access->audit_count += 1u;
    if (access->audit_total < UINT32_MAX) access->audit_total += 1u;
}

static void pa_err_check_reads_first(ctest_t *test) {
    CHECK(test, memcmp(posting_ask_bench_posts(), &pa_err_before.posts, sizeof pa_err_before.posts) == 0);
    CHECK(test, memcmp(posting_ask_bench_pubs(), &pa_err_before.pubs, sizeof pa_err_before.pubs) == 0);
    CHECK(test, memcmp(posting_ask_bench_drafting(), &pa_err_before.drafting, sizeof pa_err_before.drafting) == 0);
    CHECK(test, memcmp(posting_ask_bench_rules(), &pa_err_before.rules, sizeof pa_err_before.rules) == 0);
    CHECK(test, memcmp(posting_ask_bench_content(), &pa_err_before.content, sizeof pa_err_before.content) == 0);
}

static void pa_err_check_reads_same(ctest_t *test) {
    pa_err_check_reads_first(test);
    CHECK(test, memcmp(posting_ask_bench_schedule(), &pa_err_before.schedule, sizeof pa_err_before.schedule) == 0);
    CHECK(test, memcmp(posting_ask_bench_week_batch(), &pa_err_before.week_batch, sizeof pa_err_before.week_batch) == 0);
    CHECK(test, memcmp(posting_ask_bench_follow(), &pa_err_before.follow, sizeof pa_err_before.follow) == 0);
    CHECK(test, memcmp(posting_ask_bench_marks(), &pa_err_before.marks, sizeof pa_err_before.marks) == 0);
    CHECK(test, memcmp(posting_ask_bench_alerts(), &pa_err_before.alerts, sizeof pa_err_before.alerts) == 0);
}

static void pa_err_check_unchanged(ctest_t *test, const editorial_posting_audited *audit) {
    static posting_ask_access expected_access;
    expected_access = pa_err_before.access;
    CHECK(test, strcmp(pa_err_audit_selector, "editorial.posting_access") == 0);
    CHECK(test, strlen(pa_err_audit_fields) > 0u);
    if (audit != NULL) pa_err_apply_audit(&expected_access, audit);
    CHECK(test, memcmp(posting_ask_bench_access(), &expected_access, sizeof expected_access) == 0);
    pa_err_check_reads_same(test);
}

static void pa_err_seed_rules(ctest_t *test, uint32_t setup) {
    static const uint8_t term[] = {'b', 'a', 'n', 'n', 'e', 'd'};
    static const rules_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800,
                                        .dst_start = {.month = 3, .hour_utc = 1},
                                        .dst_end = {.month = 10, .hour_utc = 1}};
    rules_cadence_set cadence = {.lead_s = 86400, .max_per_day = 1, .channel = 1, .pref_hour = 18};
    if (setup == PA_ERR_RESTRICTED_TERM) {
        CHECK_EQ_U64(test, rules_apply_term_add(posting_ask_bench_rules(), term, 6u), RULES_OK);
    }
    if (setup == PA_ERR_FORBIDDEN_PRICE) cadence.forbid_prices = 1u;
    CHECK_EQ_U64(test, rules_apply_zone(posting_ask_bench_rules(), &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_ask_bench_rules(), &cadence), RULES_OK);
}

static const char *pa_err_body_for(uint32_t setup) {
    if (setup == PA_ERR_RESTRICTED_TERM) return "has banned word";
    if (setup == PA_ERR_FORBIDDEN_PRICE) return "entry 25 EUR";
    if (setup == PA_ERR_INVALID_UTF8) return "bad \xFF byte";
    return "Draft body";
}

static void pa_err_setup_sheet(ctest_t *test, uint32_t setup, uint8_t hash[EDITORIAL_HASH_BYTES]) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    if (setup == PA_ERR_CUT_FIELD) {
        posting_ask_bench_id(event_id, 0x20u, 1u);
        CHECK(test, posting_ask_bench_seed_event_cut(event_id, 0x0002u));
        posting_ask_bench_drafting()->events[0].description_en_bytes = 14u;
    }
    if (setup == PA_ERR_TOO_FEW_PICTURES) {
        posting_ask_bench_content()->channels[0].has_desc = 1u;
        posting_ask_bench_content()->channels[0].desc.image_min = 1u;
    }
    if (setup == PA_ERR_STALE_HASH) hash[0] ^= 1u;
    if (setup == PA_ERR_PLACE_CHANGED) CHECK(test, posting_ask_bench_seed_place(1u, EDITORIAL_ROUTE_ID_CHAT, "222"));
}

static void pa_err_setup_more(ctest_t *test, uint32_t setup, uint8_t hash[EDITORIAL_HASH_BYTES]) {
    posting_ask_bench_pub_spec pub = {.due_utc = POSTING_ASK_BENCH_START_UTC, .num = 1u, .post = 1u,
                                      .revision = 2u, .channel = 1u, .state = EDITORIAL_PUB_IN_FLIGHT_STATE,
                                      .mode = EDITORIAL_MODE_API};
    if (setup == PA_ERR_ALREADY_APPROVED) CHECK(test, posting_ask_bench_mark_approved(0u));
    if (setup == PA_ERR_BEING_SENT) {
        CHECK(test, posting_ask_bench_mark_approved(0u));
        CHECK(test, posting_ask_bench_seed_pub(&pub));
        posting_ask_bench_content()->pubs[0].sent.has_left = 1u;
    }
    pa_err_setup_sheet(test, setup, hash);
}

static void pa_err_prepare(ctest_t *test, uint32_t setup, uint8_t hash[EDITORIAL_HASH_BYTES]) {
    posting_ask_bench_post_spec post = {.num = 1u, .channel = 1u,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + PA_ERR_EVENT_S,
                                        .text = pa_err_body_for(setup)};
    CHECK(test, posting_ask_bench_open(&pa_err_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&pa_err_bench, 5u, POSTING_ROLE_EDITOR), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&pa_err_bench, 5u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&pa_err_bench, 6u, POSTING_ROLE_EDITOR), EVTEST_OK);
    pa_err_seed_rules(test, setup);
    if (setup == PA_ERR_PLACE_CHANGED) {
        CHECK(test, posting_ask_bench_seed_place(1u, EDITORIAL_ROUTE_ID_CHAT, "111"));
    }
    CHECK(test, posting_ask_bench_seed_post(&post, NULL));
    CHECK(test, posting_ask_bench_approval_hash(0u, hash));
    pa_err_setup_more(test, setup, hash);
}

static void pa_err_fill_view_reads(ev_view_read reads[12]) {
    reads[0] = (ev_view_read){.state = posting_ask_bench_posts(), .bytes = sizeof(posts_state)};
    reads[1] = (ev_view_read){.state = posting_ask_bench_pubs(), .bytes = sizeof(publications_book)};
    reads[2] = (ev_view_read){.state = posting_ask_bench_drafting(), .bytes = sizeof(drafting_state)};
    reads[3] = (ev_view_read){.state = posting_ask_bench_alerts(), .bytes = sizeof(posting_alerts_state)};
    reads[4] = (ev_view_read){.state = posting_ask_bench_marks(), .bytes = sizeof(pub_marks_state)};
    reads[5] = (ev_view_read){.state = posting_ask_bench_content(), .bytes = sizeof(posting_content_state)};
    reads[6] = (ev_view_read){.state = posting_ask_bench_rules(), .bytes = sizeof(rules_state)};
    reads[7] = (ev_view_read){.state = posting_ask_bench_week_batch(), .bytes = sizeof(week_batch_state)};
    reads[8] = (ev_view_read){.state = posting_ask_bench_follow(), .bytes = sizeof(pub_follow_state)};
    reads[9] = (ev_view_read){.state = &pa_err_messages, .bytes = sizeof pa_err_messages};
    reads[10] = (ev_view_read){.state = &pa_err_owners, .bytes = sizeof pa_err_owners};
    reads[11] = (ev_view_read){.state = posting_ask_bench_schedule(), .bytes = sizeof(schedule_state)};
}

static void pa_err_check_view_error(ctest_t *test, bool with_facts) {
    static const uint16_t indices[12] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u};
    static ev_view_read reads[12];
    editorial_posting_answered answer;
    ev_view view = {.reads = reads, .slots = indices, .read_count = with_facts ? 12u : 0u,
                    .slot_count = with_facts ? 12u : 0u, .system = 1u};
    static const ev_out_ops pa_err_out_ops = {.reserve = pa_err_reserve, .commit = pa_err_commit, .scratch = pa_err_get_scratch};
    ev_out out = {.ops = &pa_err_out_ops, .host = &pa_err_sink_state};
    ev_head head;
    call_reply fixed;
    pa_err_fill_view_reads(reads);
    memset(&pa_err_messages, 0, sizeof pa_err_messages);
    memset(&pa_err_owners, 0, sizeof pa_err_owners);
    memset(&pa_err_sink_state, 0, sizeof pa_err_sink_state);
    CHECK(test, posting_ask_bench_answer(&pa_err_bench, &answer));
    CHECK(test, posting_ask_bench_copy(&pa_err_bench, EDITORIAL_POSTING_ANSWERED, pa_err_answer_buf,
                                       sizeof pa_err_answer_buf));
    view.tail = pa_err_answer_buf + sizeof answer;
    view.tail_bytes = answer.tail_bytes;
    pa_err_sink_state.scratch_bytes = with_facts ? sizeof pa_err_view_scratch : 0u;
    head = (ev_head){.kind = EDITORIAL_POSTING_ANSWERED, .len = (uint32_t)sizeof answer + answer.tail_bytes,
                     .seq = 2u, .time_us = (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000};
    posting_view_module.handlers[0].handle(&view, &head, pa_err_answer_buf, &out);
    CHECK_EQ_U64(test, pa_err_sink_state.reserves, 1u);
    CHECK_EQ_U64(test, pa_err_sink_state.commits, 1u);
    CHECK_EQ_U64(test, pa_err_sink_state.kinds[0], EDITORIAL_CALL_REPLY);
    memcpy(&fixed, pa_err_sink_state.bytes[0], sizeof fixed);
    CHECK_EQ_U64(test, fixed.is_error, 1u);
}

static void pa_err_format_args(const pa_err_row *row) {
    if (strcmp(row->label, "missing_post_id") == 0) {
        (void)snprintf(pa_err_args, sizeof pa_err_args, "{\"content_hash\":\"%s\"}", pa_err_nonzero_hash);
    } else if (strcmp(row->label, "missing_hash") == 0) {
        (void)snprintf(pa_err_args, sizeof pa_err_args, "{\"post_id\":\"%s\"}", pa_err_post_hex);
    } else if (strcmp(row->label, "unknown_arg") == 0) {
        (void)snprintf(pa_err_args, sizeof pa_err_args,
                       "{\"post_id\":\"%s\",\"content_hash\":\"%s\",\"extra\":1}", pa_err_post_hex, pa_err_hash_hex);
    } else if (strcmp(row->label, "post_not_found") == 0) {
        (void)snprintf(pa_err_args, sizeof pa_err_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                       pa_err_missing_hex, pa_err_nonzero_hash);
    } else if (row->needs_hash != 0u) {
        (void)snprintf(pa_err_args, sizeof pa_err_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                       pa_err_post_hex, pa_err_hash_hex);
    } else {
        (void)snprintf(pa_err_args, sizeof pa_err_args, "%s", row->args_format);
    }
}

static void pa_err_run_row(ctest_t *test, const pa_err_row *row) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    editorial_posting_answered answer;
    editorial_posting_audited audit;
    call_request req;
    uint32_t args_bytes = 0u;
    pa_err_prepare(test, row->setup, hash);
    posting_ask_bench_hex(hash, sizeof hash, pa_err_hash_hex);
    pa_err_format_args(row);
    args_bytes = (uint32_t)strlen(pa_err_args);
    req = (call_request){.ticket = {.conn = 11u, .person = row->person, .tool = POSTING_TOOL_APPROVE,
                                    .caller = row->caller},
                         .starts = 100u,
                         .address = {.system = 1u, .slot = EDITORIAL_SCOPE},
                         .args_bytes = args_bytes};
    pa_err_capture(&pa_err_before);
    CHECK_EQ_I64(test, posting_ask_bench_ask_raw(&pa_err_bench, &req,
                                                 (const unsigned char *)pa_err_args, args_bytes),
                 EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&pa_err_bench.kit.bench), 2u);
    CHECK_EQ_U64(test, posting_ask_bench_count(&pa_err_bench, EDITORIAL_POSTING_ANSWERED), 1u);
    CHECK_EQ_U64(test, posting_ask_bench_count(&pa_err_bench, EDITORIAL_POSTING_AUDITED), 1u);
    CHECK(test, posting_ask_bench_answer(&pa_err_bench, &answer));
    CHECK(test, posting_ask_bench_audit(&pa_err_bench, &audit));
    CHECK_EQ_U64(test, answer.outcome, row->outcome);
    CHECK_EQ_U64(test, answer.reason, row->reason);
    pa_err_check_view_error(test, true);
    pa_err_check_unchanged(test, &audit);
}

static void t_posting_approve_errors_table_changes_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < PA_ERR_ROW_COUNT; index++) {
        pa_err_run_row(test, &pa_err_rows[index]);
    }
}

static void t_posting_approve_unavailable_changes_nothing(ctest_t *test) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    call_request req = {.ticket = {.conn = 11u, .person = 5u, .tool = POSTING_TOOL_APPROVE,
                                   .caller = CALL_CALLER_PERSON},
                        .starts = 100u,
                        .address = {.system = 1u, .slot = EDITORIAL_SCOPE},
                        .args_bytes = 2u};
    ev_view view = {.system = 1u, .base = EDITORIAL_SCOPE * EV_SCOPE_KINDS,
                    .tail = (const unsigned char *)"{}", .tail_bytes = 2u};
    static const ev_out_ops pa_err_out_ops = {.reserve = pa_err_reserve, .commit = pa_err_commit, .scratch = pa_err_get_scratch};
    ev_out out = {.ops = &pa_err_out_ops, .host = &pa_err_sink_state};
    ev_head head = {.kind = EDITORIAL_CALL_ASKED, .len = CALL_REQUEST_BYTES + 2u, .seq = 1u,
                    .time_us = (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000};
    editorial_posting_answered answer;
    pa_err_prepare(test, PA_ERR_BASE, hash);
    pa_err_capture(&pa_err_before);
    memset(&pa_err_sink_state, 0, sizeof pa_err_sink_state);
    memcpy(pa_err_answer_buf, &req, sizeof req);
    memcpy(pa_err_answer_buf + sizeof req, "{}", 2u);
    posting_ask_module.handlers[0].handle(&view, &head, pa_err_answer_buf, &out);
    CHECK_EQ_U64(test, pa_err_sink_state.reserves, 2u);
    CHECK_EQ_U64(test, pa_err_sink_state.kinds[0], EDITORIAL_POSTING_ANSWERED);
    CHECK_EQ_U64(test, pa_err_sink_state.kinds[1], EDITORIAL_POSTING_AUDITED);
    memcpy(&answer, pa_err_sink_state.bytes[0], sizeof answer);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_UNAVAILABLE);
    pa_err_check_unchanged(test, NULL);
}

static void t_posting_approve_view_unavailable_changes_nothing(ctest_t *test) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    pa_err_prepare(test, PA_ERR_BASE, hash);
    pa_err_format_args(&pa_err_rows[8]);
    pa_err_capture(&pa_err_before);
    CHECK_EQ_I64(test, posting_ask_bench_ask_raw(&pa_err_bench,
                                                 &(call_request){.ticket = {.conn = 11u, .person = 5u,
                                                                            .tool = POSTING_TOOL_APPROVE,
                                                                            .caller = CALL_CALLER_PERSON},
                                                                 .starts = 100u,
                                                                 .address = {.system = 1u, .slot = EDITORIAL_SCOPE},
                                                                 .args_bytes = (uint32_t)strlen(pa_err_args)},
                                                 (const unsigned char *)pa_err_args, (uint32_t)strlen(pa_err_args)),
                 EVTEST_OK);
    pa_err_check_view_error(test, false);
    {
        editorial_posting_audited audit;
        CHECK(test, posting_ask_bench_audit(&pa_err_bench, &audit));
        pa_err_check_unchanged(test, &audit);
    }
}

static posting_ask_scratch pa_err_ask_scratch;

static void *pa_err_get_ask_scratch(ev_out *out, uint32_t *bytes) {
    pa_err_sink *sink = out->host;
    *bytes = sink->scratch_bytes;
    return sink->scratch_bytes == 0u ? NULL : &pa_err_ask_scratch;
}

static void pa_err_fill_ask_reads(ev_view_read reads[11]) {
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

static void pa_err_run_direct(ctest_t *test, ev_view *view, const call_request *req, uint8_t outcome) {
    static const ev_out_ops pa_err_ask_out_ops = {.reserve = pa_err_reserve, .commit = pa_err_commit, .scratch = pa_err_get_ask_scratch};
    ev_out out = {.ops = &pa_err_ask_out_ops, .host = &pa_err_sink_state};
    ev_head head = {.kind = EDITORIAL_CALL_ASKED, .len = CALL_REQUEST_BYTES + 2u, .seq = 1u,
                    .time_us = (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000};
    editorial_posting_answered answer;
    pa_err_capture(&pa_err_before);
    memset(&pa_err_sink_state, 0, sizeof pa_err_sink_state);
    pa_err_sink_state.scratch_bytes = sizeof pa_err_ask_scratch;
    memcpy(pa_err_answer_buf, req, sizeof *req);
    memcpy(pa_err_answer_buf + sizeof *req, "{}", 2u);
    posting_ask_module.handlers[0].handle(view, &head, pa_err_answer_buf, &out);
    CHECK_EQ_U64(test, pa_err_sink_state.reserves, 2u);
    CHECK_EQ_U64(test, pa_err_sink_state.kinds[0], EDITORIAL_POSTING_ANSWERED);
    CHECK_EQ_U64(test, pa_err_sink_state.kinds[1], EDITORIAL_POSTING_AUDITED);
    memcpy(&answer, pa_err_sink_state.bytes[0], sizeof answer);
    CHECK_EQ_U64(test, answer.outcome, outcome);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_BAD_ARGS);
    pa_err_check_unchanged(test, NULL);
}

static void t_posting_approve_tail_mismatch_changes_nothing(ctest_t *test) {
    static const uint16_t indices[11] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u};
    static ev_view_read reads[11];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    call_request req = {.ticket = {.conn = 11u, .person = 5u, .tool = POSTING_TOOL_APPROVE,
                                   .caller = CALL_CALLER_PERSON},
                        .starts = 100u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}, .args_bytes = 3u};
    ev_view view = {.reads = reads, .slots = indices, .read_count = 11u, .slot_count = 11u, .system = 1u,
                    .base = EDITORIAL_SCOPE * EV_SCOPE_KINDS, .tail = (const unsigned char *)"{}",
                    .tail_bytes = 2u};
    pa_err_prepare(test, PA_ERR_BASE, hash);
    pa_err_fill_ask_reads(reads);
    pa_err_run_direct(test, &view, &req, POSTING_OUTCOME_INVALID);
}

CTEST_SUITE("posting_approve_errors_change_nothing",
            {"errors_table_changes_nothing", t_posting_approve_errors_table_changes_nothing},
            {"tail_mismatch_changes_nothing", t_posting_approve_tail_mismatch_changes_nothing},
            {"unavailable_changes_nothing", t_posting_approve_unavailable_changes_nothing},
            {"view_unavailable_changes_nothing", t_posting_approve_view_unavailable_changes_nothing})
