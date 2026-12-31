#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"

enum {
    CP_TEXT_BYTES = 2048,
    CP_BODY_BYTES = 8192,
    CP_HOUR_S = 3600,
    CP_TEN_MIN_MS = 600000,
    CP_SYNC_MS = 30000,
    CP_BLOBS_STORE = 201326592
};

typedef struct cp_capture {
    uint32_t event_calls;
    const char *status;
    const char *name;
    char d1_id[40];
} cp_capture;

static const char cp_owner[] = "caller01@example.org";
static const char cp_d1_empty[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
    "\"errors\":[],\"messages\":[],\"success\":true}";
static const char cp_creds_extra[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n";

static cp_capture cp_net;
static char cp_text[CP_TEXT_BYTES];
static char cp_reply[CP_BODY_BYTES];
static char cp_d1_buf[CP_TEXT_BYTES];
static char cp_args[512];
static char cp_job_hex[33];
static char cp_pub_hex[33];
static uint64_t cp_lease_seq;
static _Alignas(16) unsigned char cp_blobs[CP_BLOBS_STORE];

static https_outcome cp_answer_d1(const https_exchange *call, https_reply *reply, cp_capture *capture) {
    int written;
    reply->exchanged = 1u;
    reply->status = 200u;
    if (capture->status == NULL ||
        core_str_find(call->wire->body, core_str_from_cstr("FROM event)")) == CORE_NPOS) {
        if (sizeof cp_d1_empty - 1u > call->capacity) return HTTPS_TOO_LARGE;
        memcpy(call->answer, cp_d1_empty, sizeof cp_d1_empty - 1u);
        reply->body_len = sizeof cp_d1_empty - 1u;
        return HTTPS_ANSWERED;
    }
    capture->event_calls++;
    written = snprintf(cp_d1_buf, sizeof cp_d1_buf,
                       "{\"result\":[{\"results\":["
                       "{\"id\":\"%s\",\"starts\":\"2027-01-16T19:30:00+00:00\","
                       "\"ends\":\"2027-01-17T01:30:00+00:00\","
                       "\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                       "\"status\":\"%s\",\"name\":\"%s\",\"series\":null,\"extra\":null,"
                       "\"sold_out\":0,\"kind\":\"concert\"}],\"success\":true,\"meta\":{\"changes\":0}}],"
                       "\"errors\":[],\"messages\":[],\"success\":true}",
                       capture->d1_id, capture->status, capture->name);
    if (written <= 0 || (size_t)written > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, cp_d1_buf, (size_t)written);
    reply->body_len = (size_t)written;
    return HTTPS_ANSWERED;
}

static https_outcome cp_serve(void *context, const https_exchange *call, https_reply *reply) {
    cp_capture *capture = context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return cp_answer_d1(call, reply, capture);
    }
    return HTTPS_UNREACHABLE;
}

static const char cp_desk_client_id[] = "5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access";

static bool cp_write_creds(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(cp_text, sizeof cp_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_DESK_CLIENT_ID=%s\nACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, cp_desk_client_id, cp_owner, cp_creds_extra);
    if (written <= 0 || (size_t)written >= sizeof cp_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), cp_text, (size_t)written,
                              0600) == PORTS_KFS_OK;
}

static const hostsim_serve_ops cp_serve_ops = {.serve = cp_serve};

static bool cp_start(void) {
    const root_config *root = club_sim_root(0);
    uint64_t mark = hostsim_push_mark(root);
    uint32_t blob_bytes = (uint32_t)mark + 16777216u;
    size_t blob_need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    hostsim_config given = {.root = root, .serve = &cp_serve_ops, .serve_context = &cp_net,
                            .blobs = {cp_blobs, sizeof cp_blobs, blob_bytes}};
    if (mark == 0u || blob_need == 0u || blob_need > sizeof cp_blobs) return false;
    memset(&cp_net, 0, sizeof cp_net);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!cp_write_creds()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static void cp_call_as(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    uint32_t client;
    int written = snprintf(cp_text, sizeof cp_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    cp_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof cp_text) return;
    request.body = (core_str_t){cp_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof cp_reply - 1u ? answer.len : sizeof cp_reply - 1u;
    if (copy > 0u) memcpy(cp_reply, answer.ptr + answer.len - copy, copy);
    cp_reply[copy] = '\0';
}

static bool cp_ok(const char *token_name, const char *tool, const char *arguments) {
    cp_call_as(token_name, tool, arguments);
    return club_sim_served(core_str_from_cstr(cp_reply));
}

static bool cp_refused(const char *token_name, const char *tool, const char *arguments) {
    cp_call_as(token_name, tool, arguments);
    return strstr(cp_reply, "HTTP/1.1 200 OK") != NULL &&
           (strstr(cp_reply, "\"isError\":true") != NULL || strstr(cp_reply, "\"isError\": true") != NULL);
}

static bool cp_hex_char(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

static bool cp_extract_hex(const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(cp_reply, marker);
    if (found == NULL) return false;
    found += strlen(marker);
    for (uint32_t idx = 0; idx < digits; idx++) {
        if (!cp_hex_char((unsigned char)found[idx])) return false;
        dest[idx] = found[idx];
    }
    dest[digits] = '\0';
    return true;
}

static bool cp_extract_u64(const char *marker, uint64_t *out) {
    const char *found = strstr(cp_reply, marker);
    uint64_t value = 0u;
    if (found == NULL) return false;
    found += strlen(marker);
    if (*found < '0' || *found > '9') return false;
    while (*found >= '0' && *found <= '9') {
        value = value * 10u + (uint64_t)(*found - '0');
        found++;
    }
    *out = value;
    return true;
}

static void cp_setup_people(ctest_t *test) {
    CHECK(test, cp_ok("caller01", "people", "\"action\":\"add\",\"name\":\"guest\",\"email\":\"caller02@example.org\""));
    CHECK(test, cp_ok("caller01", "people", "\"action\":\"add\",\"name\":\"desk\",\"email\":\"invoice-reader@service.invalid\""));
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"editors_set\",\"person\":1,\"role\":2"));
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"editors_set\",\"person\":2,\"role\":2"));
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true"));
}

static void cp_setup_channel(ctest_t *test) {
    CHECK(test, cp_ok("caller01", "posting",
                      "\"action\":\"channel_set\",\"channel\":3,\"mode\":3,\"enabled\":true,\"lang_count\":1,\"name\":\"site_desk\""));
    CHECK(test, cp_ok("caller01", "posting",
                      "\"action\":\"channel_desc_set\",\"channel\":3,\"mode\":3,\"outcome_class\":3,\"service\":0,"
                      "\"enabled\":true,\"text_max_chars\":2200,\"image_rule\":0,\"langs\":[\"en\"],\"name\":\"site_desk\""));
    CHECK(test, cp_ok("caller01", "posting",
                      "\"action\":\"route_set\",\"route_id\":1,\"channel\":3,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\""));
}

static void cp_setup_desk(ctest_t *test) {
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"desk_caller_set\",\"person\":3,\"enabled\":true"));
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"desk_site_set\",\"channel\":3,\"site_id\":10,\"flags\":1"));
    CHECK(test, cp_ok("caller01", "posting",
                      "\"action\":\"playbook_set\",\"channel\":3,\"name\":\"site_pb\","
                      "\"playbook_hash\":\"abababababababababababababababababababababababababababababababab\""));
}

static bool cp_publish_event(void) {
    (void)snprintf(cp_net.d1_id, sizeof cp_net.d1_id, "e2000000-0000-0000-0000-000000000009");
    cp_net.status = "published";
    cp_net.name = "Desk stop concert";
    if (!cp_ok("caller01", "sync", "\"action\":\"run\"")) return false;
    return hostsim_run_for(&club_sim_host, CP_SYNC_MS) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void cp_open_desk_job(ctest_t *test) {
    static char post_hex[33];
    static char hash_hex[65];
    int64_t due_utc = (int64_t)hostsim_wall_ms(&club_sim_host) / 1000 + CP_HOUR_S;
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, cp_extract_hex("post ", post_hex, 32u));
    (void)snprintf(cp_args, sizeof cp_args, "\"action\":\"show\",\"post_id\":\"%s\"", post_hex);
    CHECK(test, cp_ok("caller01", "posting", cp_args));
    CHECK(test, cp_extract_hex("content_hash: ", hash_hex, 64u));
    (void)snprintf(cp_args, sizeof cp_args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"",
                   post_hex, hash_hex);
    CHECK(test, cp_ok("caller01", "posting", cp_args));
    (void)snprintf(cp_args, sizeof cp_args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   post_hex, (long long)due_utc);
    CHECK(test, cp_ok("caller01", "posting", cp_args));
}

static void cp_report_stopped(ctest_t *test) {
    CHECK(test, cp_ok("service_other", "posting", "\"action\":\"desk_claim\""));
    CHECK(test, cp_extract_hex("\\\"job_id\\\":\\\"", cp_job_hex, 32u));
    CHECK(test, cp_extract_hex("\\\"pub_id\\\":\\\"", cp_pub_hex, 32u));
    CHECK(test, cp_extract_u64("\\\"lease_seq\\\":", &cp_lease_seq));
    (void)snprintf(cp_args, sizeof cp_args,
                   "\"action\":\"desk_report\",\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":%llu,"
                   "\"result\":\"stopped\",\"stop_reason\":4,\"submitted\":false,\"evidence_hashes\":[]",
                   cp_job_hex, cp_pub_hex, (unsigned long long)cp_lease_seq);
    CHECK(test, cp_ok("service_other", "posting", cp_args));
}

static void cp_check_alerts_view(ctest_t *test) {
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"alerts\""));
    CHECK(test, strstr(cp_reply, "kind=desk_stopped") != NULL);
    CHECK(test, strstr(cp_reply, "site=10") != NULL);
    CHECK(test, strstr(cp_reply, "event=e2000000000000000000000000000009") != NULL);
    CHECK(test, strstr(cp_reply, "action=clear site_id=10 reason=4") != NULL);
}

static void cp_check_where_and_all(ctest_t *test) {
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"where\",\"event_id\":\"e2000000000000000000000000000009\""));
    CHECK(test, strstr(cp_reply, "waits for a person reason=sign-in needed site=10") != NULL);
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"waiting_all\""));
    CHECK(test, strstr(cp_reply, "needs_person site=10 reason=sign-in needed") != NULL);
    CHECK(test, strstr(cp_reply, "do=Sign in at the console.") != NULL);
}

static void cp_check_open_views(ctest_t *test) {
    cp_check_alerts_view(test);
    cp_check_where_and_all(test);
}

static void cp_check_unsent_post(ctest_t *test) {
    CHECK(test, strstr(cp_reply, "alerts: 1 dropped=0") != NULL && strstr(cp_reply, "kind=desk_stopped") == NULL);
    CHECK(test, strstr(cp_reply, "kind=post_failed") != NULL && strstr(cp_reply, "action=withdraw post_id=") != NULL);
}

static void cp_check_clear(ctest_t *test) {
    CHECK(test, cp_refused("caller02", "posting", "\"action\":\"clear\",\"site_id\":10,\"reason\":4"));
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"clear\",\"site_id\":10,\"reason\":4"));
    CHECK(test, strstr(cp_reply, "Cleared stop site_id=10 reason=4") != NULL);
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"alerts\""));
    cp_check_unsent_post(test);
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"waiting_all\""));
    CHECK(test, strstr(cp_reply, "desk_runs count=0 oldest_age_s=0 action=none") != NULL);
    CHECK(test, strstr(cp_reply, "needs_person site=10") == NULL);
}

static void cp_check_close(ctest_t *test) {
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"where\",\"event_id\":\"e2000000000000000000000000000009\""));
    CHECK(test, strstr(cp_reply, "site=10") == NULL);
}

static void t_stop_alert_views_and_clear_through_endpoint(ctest_t *test) {
    uint64_t wait_ms = (uint64_t)CP_HOUR_S * 1000u + CP_TEN_MIN_MS;
    CHECK(test, cp_start());
    cp_setup_people(test);
    cp_setup_channel(test);
    cp_setup_desk(test);
    CHECK(test, cp_publish_event());
    cp_open_desk_job(test);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, wait_ms), HOSTSIM_RUNNING);
    cp_report_stopped(test);
    cp_check_open_views(test);
    cp_check_clear(test);
    cp_check_close(test);
    CHECK(test, club_sim_stopped());
}

static void cp_describe_channel(ctest_t *test, const char *pictures) {
    (void)snprintf(cp_args, sizeof cp_args,
                   "\"action\":\"channel_desc_set\",\"channel\":3,\"mode\":3,\"outcome_class\":3,\"service\":0,"
                   "\"enabled\":true,\"text_max_chars\":2200,%s,\"langs\":[\"en\"],\"name\":\"site_desk\"", pictures);
    CHECK(test, cp_ok("caller01", "posting", cp_args));
}

static void cp_show_post(ctest_t *test, char post_hex[33], char hash_hex[65]) {
    CHECK(test, cp_ok("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, cp_extract_hex("post ", post_hex, 32u));
    (void)snprintf(cp_args, sizeof cp_args, "\"action\":\"show\",\"post_id\":\"%s\"", post_hex);
    CHECK(test, cp_ok("caller01", "posting", cp_args));
    CHECK(test, cp_extract_hex("content_hash: ", hash_hex, 64u));
}

static bool cp_schedule(const char *post_hex, const char *more) {
    (void)snprintf(cp_args, sizeof cp_args, "\"action\":\"schedule\",\"post_id\":\"%s\"%s", post_hex, more);
    return cp_ok("caller01", "posting", cp_args);
}

static void cp_check_new_look(ctest_t *test, const char *old_approve) {
    static char post_hex[33];
    static char hash_hex[65];
    CHECK(test, !cp_ok("caller01", "posting", old_approve));
    CHECK(test, strstr(cp_reply, "Call show, read it, and approve with the hash it gives.") != NULL);
    cp_show_post(test, post_hex, hash_hex);
    (void)snprintf(cp_args, sizeof cp_args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", post_hex, hash_hex);
    CHECK(test, cp_ok("caller01", "posting", cp_args));
}

static void cp_check_missing_settings(ctest_t *test, const char *post_hex, const char *approve) {
    CHECK(test, !cp_schedule(post_hex, ""));
    CHECK(test, strstr(cp_reply, "the venue's time zone is not set") != NULL);
    CHECK(test, cp_ok("caller01", "posting",
                      "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
                      "\"dst_start_month\":3,\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1"));
    CHECK(test, !cp_schedule(post_hex, ""));
    CHECK(test, strstr(cp_reply, "after this post was approved, the time zone was changed. To post it after all, approve it again") != NULL);
    cp_check_new_look(test, approve);
    CHECK(test, !cp_schedule(post_hex, ""));
    CHECK(test, strstr(cp_reply, "site_desk has no rhythm, so say when") != NULL);
}

static void cp_check_plan_words(ctest_t *test, const char *post_hex) {
    CHECK(test, !cp_schedule(post_hex, ",\"at\":\"2027-01-16 21:31\""));
    CHECK(test, strstr(cp_reply, "starts before that, on Saturday, 16 January 2027 at 21:30") != NULL);
    CHECK(test, cp_schedule(post_hex, ",\"at\":\"2027-01-16 20:30\""));
    CHECK(test, strstr(cp_reply, "Desk stop concert") != NULL);
    CHECK(test, strstr(cp_reply, "Saturday, 16 January 2027 at 20:30 venue time (due_utc 1800124200)") != NULL);
}

static void t_pictures_and_time_in_words_through_endpoint(ctest_t *test) {
    char post_hex[33];
    char hash_hex[65];
    char approve[192];
    CHECK(test, cp_start());
    cp_setup_people(test);
    cp_setup_channel(test);
    cp_describe_channel(test, "\"image_rule\":1,\"image_min\":1,\"image_max\":4");
    CHECK(test, cp_publish_event());
    cp_show_post(test, post_hex, hash_hex);
    (void)snprintf(approve, sizeof approve, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", post_hex,
                   hash_hex);
    CHECK(test, cp_refused("caller01", "posting", approve));
    CHECK(test, strstr(cp_reply, "this post has 0 pictures, but site_desk needs at least 1") != NULL);
    cp_describe_channel(test, "\"image_rule\":0");
    cp_check_new_look(test, approve);
    cp_check_missing_settings(test, post_hex, approve);
    cp_check_plan_words(test, post_hex);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_person",
            {"pictures_and_time_in_words_through_endpoint", t_pictures_and_time_in_words_through_endpoint},
            {"stop_alert_views_and_clear_through_endpoint",
             t_stop_alert_views_and_clear_through_endpoint})
