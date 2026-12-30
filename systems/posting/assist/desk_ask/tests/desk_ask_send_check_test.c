#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

typedef struct send_check_row {
    void (*change)(void);
    const char *renew_text;
} send_check_row;

static desk_ask_bench send_check_bench;
static char send_check_args[1024];
static char send_check_job[33];
static char send_check_pub[33];
static char send_check_text_hash[65];

static posting_content_post *send_check_post(void) {
    return &desk_ask_bench_content()->posts[0];
}

static void send_check_close_post(uint8_t state) {
    send_check_post()->state = state;
    send_check_post()->has_approval = 0u;
}

static void send_check_set_nothing(void) {}

static void send_check_set_withdrawn(void) { send_check_close_post(EDITORIAL_POST_WITHDRAWN_STATE); }

static void send_check_set_not_approved(void) { send_check_close_post(EDITORIAL_POST_DRAFT); }

static void send_check_set_cancelled(void) { desk_ask_bench_content()->events[0].status = POSTING_CONTENT_STATUS_CANCELLED; }

static void send_check_set_cancelled_and_withdrawn(void) {
    send_check_set_cancelled();
    send_check_set_withdrawn();
}

static void send_check_set_moved(void) { desk_ask_bench_content()->events[0].start_utc += 3600; }

static void send_check_set_moved_and_stale(void) {
    send_check_set_moved();
    send_check_close_post(EDITORIAL_POST_STALE_STATE);
}

static void send_check_set_event_gone(void) { desk_ask_bench_content()->events[0].used = 0u; }

static void send_check_set_event_over(void) { desk_ask_bench_content()->events[0].status = POSTING_CONTENT_STATUS_COMPLETED; }

static void send_check_set_event_hidden(void) { desk_ask_bench_content()->events[0].status = 0u; }

static void send_check_set_text(void) { send_check_post()->text[0] = 'Z'; }

static void send_check_set_revision(void) { send_check_post()->revision = 2u; }

static void send_check_set_job_hash(void) { desk_ask_bench_jobs()->open_jobs[0].approval_hash[0] ^= 1u; }

static void send_check_set_channel_off(void) { desk_ask_bench_content()->channels[6].enabled = 0u; }

static void send_check_set_channel_mode(void) { desk_ask_bench_content()->channels[6].mode = EDITORIAL_MODE_MANUAL; }

static void send_check_set_channel_lost(void) { desk_ask_bench_content()->channels[6].has_set = 0u; }

static void send_check_set_pub_live(void) { desk_ask_bench_content()->pubs[0].state = EDITORIAL_PUB_LIVE_STATE; }

static void send_check_set_pub_failed(void) { desk_ask_bench_content()->pubs[0].state = EDITORIAL_PUB_FAILED_STATE; }

static void send_check_set_pub_unknown(void) { desk_ask_bench_content()->pubs[0].state = EDITORIAL_PUB_UNKNOWN_STATE; }

static void send_check_set_pub_lost(void) { desk_ask_bench_content()->pubs[0].used = 0u; }

static void send_check_set_post_lost(void) { send_check_post()->used = 0u; }

static const send_check_row send_check_rows[] = {
    {send_check_set_withdrawn, "bad_content: the post was withdrawn"},
    {send_check_set_not_approved, "bad_content: nobody has approved this post"},
    {send_check_set_cancelled, "bad_content: the event was cancelled"},
    {send_check_set_cancelled_and_withdrawn, "bad_content: the event was cancelled"},
    {send_check_set_moved, "bad_content: the event moved"},
    {send_check_set_moved_and_stale, "bad_content: the event moved"},
    {send_check_set_event_gone, "bad_content: the event is gone"},
    {send_check_set_event_over, "bad_content: the event is over"},
    {send_check_set_event_hidden, "bad_content: the event is not public"},
    {send_check_set_text, "bad_content: the post changed after the approval"},
    {send_check_set_revision, "bad_content: the post changed after the approval"},
    {send_check_set_job_hash, "bad_content: the post changed after the approval"},
    {send_check_set_channel_off, "bad_content: the channel is switched off"},
    {send_check_set_channel_mode, "bad_content: the channel is switched off"},
    {send_check_set_channel_lost, "bad_content: the channel is switched off"},
    {send_check_set_pub_live, "bad_content: the post is already closed"},
    {send_check_set_pub_failed, "bad_content: the post is already closed"},
    {send_check_set_pub_unknown, "bad_content: the post is already closed"},
    {send_check_set_pub_lost, "bad_content: the post is not known here"},
    {send_check_set_post_lost, "bad_content: the post is not known here"},
};

static void send_check_ask(ctest_t *test, uint16_t tool, int64_t after_s) {
    desk_ask_bench_call call = {.tool = tool, .caller = 4u, .person = DESK_ASK_BENCH_WORKER, .conn = 5u,
                                .now_utc = DESK_ASK_BENCH_START_UTC + after_s, .args = send_check_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&send_check_bench, &call), EVTEST_OK);
    CHECK(test, desk_ask_bench_records_valid(&send_check_bench));
}

static void send_check_open(ctest_t *test) {
    desk_ask_bench_job_spec spec = {.num = 1u, .channel = 7u, .approved = 1u, .due_utc = 1800000050,
                                    .text = "Approved body", .playbook_byte = 0xAAu};
    uint8_t event_id[ASSIST_ID_BYTES];
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    CHECK(test, desk_ask_bench_open(&send_check_bench));
    desk_ask_bench_id(event_id, 0x20u, 1u);
    CHECK(test, posting_content_kit_event(desk_ask_bench_content(), event_id, 1800127800));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&send_check_bench, DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&spec, job_id, pub_id));
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, send_check_job);
    desk_ask_bench_hex(pub_id, ASSIST_ID_BYTES, send_check_pub);
}

static void send_check_claim(ctest_t *test) {
    const char *found;
    send_check_open(test);
    (void)snprintf(send_check_args, sizeof send_check_args, "{}");
    send_check_ask(test, 0u, 0);
    CHECK_EQ_U64(test, send_check_bench.reply_error, 0u);
    found = strstr(send_check_bench.reply_text, "\"text_hash\":\"");
    CHECK(test, found != NULL);
    if (found == NULL) return;
    memcpy(send_check_text_hash, found + strlen("\"text_hash\":\""), 64u);
    send_check_text_hash[64] = '\0';
}

static void send_check_renew(ctest_t *test) {
    (void)snprintf(send_check_args, sizeof send_check_args, "{\"job_id\":\"%s\",\"lease_seq\":1}", send_check_job);
    send_check_ask(test, 2u, 30);
}

static void send_check_blob(ctest_t *test) {
    (void)snprintf(send_check_args, sizeof send_check_args, "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\"}",
                   send_check_job, send_check_text_hash);
    send_check_ask(test, 12u, 40);
}

static void send_check_report(ctest_t *test) {
    (void)snprintf(send_check_args, sizeof send_check_args,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,\"result\":\"live\",\"stop_reason\":0,"
                   "\"submitted\":true,\"url\":\"https://desk.example/p/1\",\"evidence_hashes\":[]}",
                   send_check_job, send_check_pub);
    send_check_ask(test, 1u, 50);
}

static void send_check_audited(ctest_t *test, uint8_t outcome, uint8_t reason) {
    assist_desk_audited audit = {0};
    CHECK(test, desk_ask_bench_audit(&send_check_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, outcome);
    CHECK_EQ_U64(test, audit.reason, reason);
}

static void t_send_check_renew_says_why_and_keeps_no_lease(ctest_t *test) {
    for (size_t index = 0; index < sizeof send_check_rows / sizeof send_check_rows[0]; index++) {
        send_check_claim(test);
        send_check_rows[index].change();
        send_check_renew(test);
        CHECK_EQ_U64(test, send_check_bench.reply_error, 1u);
        CHECK_EQ_STR(test, send_check_bench.reply_text, send_check_rows[index].renew_text);
        CHECK_EQ_U64(test, desk_ask_bench_count(&send_check_bench, ASSIST_LEASE_RENEWED), 0u);
        CHECK_EQ_U64(test, desk_ask_bench_state()->leases[0].lease_end_utc, DESK_ASK_BENCH_START_UTC + 900);
        send_check_audited(test, ASSIST_AUDIT_REFUSED, 7u);
    }
}

static void t_send_check_blob_is_not_found_for_every_reason(ctest_t *test) {
    for (size_t index = 0; index < sizeof send_check_rows / sizeof send_check_rows[0]; index++) {
        send_check_claim(test);
        send_check_rows[index].change();
        send_check_blob(test);
        CHECK_EQ_U64(test, send_check_bench.reply_error, 1u);
        CHECK_EQ_STR(test, send_check_bench.reply_text, "not_found");
    }
}

static void t_send_check_claim_and_offer_again_refuse(ctest_t *test) {
    for (size_t index = 0; index < sizeof send_check_rows / sizeof send_check_rows[0]; index++) {
        send_check_claim(test);
        send_check_rows[index].change();
        (void)snprintf(send_check_args, sizeof send_check_args, "{}");
        send_check_ask(test, 0u, 30);
        CHECK_EQ_STR(test, send_check_bench.reply_text, "bad_content");
        send_check_open(test);
        send_check_rows[index].change();
        send_check_ask(test, 0u, 0);
        CHECK_EQ_STR(test, send_check_bench.reply_text, "bad_content");
        CHECK_EQ_U64(test, desk_ask_bench_count(&send_check_bench, ASSIST_JOB_CLAIMED), 0u);
    }
}

static void t_send_check_report_is_kept_and_marked(ctest_t *test) {
    assist_job_reported reported = {0};
    static unsigned char tail[512];
    uint32_t tail_len = 0;
    for (size_t index = 0; index < sizeof send_check_rows / sizeof send_check_rows[0]; index++) {
        send_check_claim(test);
        send_check_rows[index].change();
        send_check_report(test);
        CHECK_EQ_STR(test, send_check_bench.reply_text, "{\"status\":\"ok\"}");
        CHECK(test, desk_ask_bench_reported(&send_check_bench, &reported, tail, &tail_len));
        CHECK_EQ_U64(test, reported.url_bytes, 24u);
        CHECK_EQ_MEM(test, tail, tail_len, "https://desk.example/p/1", 24u);
        send_check_audited(test, ASSIST_AUDIT_ALLOWED, 7u);
    }
}

static void t_send_check_nothing_changed_passes_all_four(ctest_t *test) {
    send_check_claim(test);
    send_check_set_nothing();
    send_check_renew(test);
    CHECK_EQ_STR(test, send_check_bench.reply_text, "{\"status\":\"ok\",\"lease_end_utc\":1800000930}");
    desk_ask_bench_content()->pubs[0].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    send_check_renew(test);
    CHECK_EQ_U64(test, send_check_bench.reply_error, 0u);
    send_check_blob(test);
    CHECK_EQ_U64(test, send_check_bench.reply_error, 0u);
    send_check_report(test);
    CHECK_EQ_U64(test, send_check_bench.reply_error, 0u);
    send_check_audited(test, ASSIST_AUDIT_ALLOWED, 0u);
}

static void t_send_check_lost_lease_is_said_before_the_post(ctest_t *test) {
    send_check_claim(test);
    send_check_set_withdrawn();
    (void)snprintf(send_check_args, sizeof send_check_args, "{\"job_id\":\"%s\",\"lease_seq\":2}", send_check_job);
    send_check_ask(test, 2u, 30);
    CHECK_EQ_STR(test, send_check_bench.reply_text, "lease_lost");
}

static void t_send_check_dead_job_does_not_hold_the_queue(ctest_t *test) {
    desk_ask_bench_job_spec next = {.num = 2u, .channel = 8u, .approved = 1u, .due_utc = 1800000060,
                                    .text = "Second body", .playbook_byte = 0xAAu};
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    char next_hex[33];
    send_check_open(test);
    CHECK(test, desk_ask_bench_seed_job(&next, job_id, pub_id));
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, next_hex);
    send_check_set_channel_off();
    (void)snprintf(send_check_args, sizeof send_check_args, "{}");
    send_check_ask(test, 0u, 0);
    CHECK_EQ_U64(test, send_check_bench.reply_error, 0u);
    CHECK(test, strstr(send_check_bench.reply_text, next_hex) != NULL);
}

CTEST_SUITE("desk_ask_send_check",
            {"renew_says_why_and_keeps_no_lease", t_send_check_renew_says_why_and_keeps_no_lease},
            {"blob_is_not_found_for_every_reason", t_send_check_blob_is_not_found_for_every_reason},
            {"claim_and_offer_again_refuse", t_send_check_claim_and_offer_again_refuse},
            {"report_is_kept_and_marked", t_send_check_report_is_kept_and_marked},
            {"nothing_changed_passes_all_four", t_send_check_nothing_changed_passes_all_four},
            {"lost_lease_is_said_before_the_post", t_send_check_lost_lease_is_said_before_the_post},
            {"dead_job_does_not_hold_the_queue", t_send_check_dead_job_does_not_hold_the_queue})
