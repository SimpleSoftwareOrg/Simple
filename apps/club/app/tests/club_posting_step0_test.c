#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_inbox.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"

enum {
    CLUB_STEP0_TEXT_BYTES = 2048,
    CLUB_STEP0_REPLY_BYTES = 8192,
    CLUB_STEP0_DUE_S = 600,
    CLUB_STEP0_WAIT_MS = 900000,
    CLUB_STEP0_START_S = 86400,
    CLUB_STEP0_BLOBS_STORE = 201326592,
    CLUB_STEP0_ONCE_CALLS = 9,
    CLUB_STEP0_CHANNEL_CALLS = 4
};

typedef struct club_step0_capture {
    uint32_t sends;
    uint32_t deletes;
    uint32_t polls;
    uint32_t others;
    char body[CLUB_STEP0_TEXT_BYTES];
} club_step0_capture;

static const char club_step0_owner[] = "caller01@example.org";
static const char club_step0_token[] =
    "TELEGRAM_BOT_TOKEN=1000001:fake-test-token\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n";
static const char club_step0_d1_empty[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
    "\"errors\":[],\"messages\":[],\"success\":true}";
static const char club_step0_sent_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char club_step0_deleted_ok[] = "{\"ok\":true,\"result\":true}";
static const char club_step0_updates[] = "{\"ok\":true,\"result\":[]}";

static const char *const club_step0_once[CLUB_STEP0_ONCE_CALLS] = {
    "\"action\":\"limits_set\",\"missed_limit_s\":3600,\"planning_window_days\":42",
    ("\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
     "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1"),
    "\"action\":\"editors_set\",\"person\":6,\"role\":2",
    "\"action\":\"editors_set\",\"person\":1,\"role\":2",
    "\"action\":\"approvers_set\",\"person\":6,\"enabled\":true",
    "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true",
    "\"action\":\"rule_set\",\"kind\":\"term_add\",\"term\":\"inventedword\"",
    "\"action\":\"setup_show\",\"section\":\"all\"",
    "\"action\":\"waiting_all\"",
};

static const char *const club_step0_channel[CLUB_STEP0_CHANNEL_CALLS] = {
    "\"action\":\"channel_set\",\"channel\":10,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"telegram_test\"",
    ("\"action\":\"channel_desc_set\",\"channel\":10,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"telegram_test\",\"flags\":3,\"text_max_chars\":4096,\"caption_max_chars\":1024,"
     "\"image_rule\":1,\"image_max\":1"),
    "\"action\":\"route_set\",\"route_id\":10,\"channel\":10,\"brand\":0,\"kind_mask\":0,\"enabled\":true,\"lang\":\"en\"",
    ("\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":10,"
     "\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]"),
};

static club_step0_capture club_step0_net;
static char club_step0_text[CLUB_STEP0_TEXT_BYTES];
static char club_step0_reply[CLUB_STEP0_REPLY_BYTES];
static _Alignas(16) unsigned char club_step0_blobs[CLUB_STEP0_BLOBS_STORE];

static https_outcome club_step0_give(const https_exchange *call, https_reply *reply, const char *body) {
    size_t length = strlen(body);
    if (length > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, body, length);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = length;
    return HTTPS_ANSWERED;
}

static bool club_step0_path_has(core_str_t path, const char *part) {
    return core_str_find(path, core_str_from_cstr(part)) != CORE_NPOS;
}

static https_outcome club_step0_telegram(club_step0_capture *net, const https_exchange *call, https_reply *reply) {
    size_t copy = call->wire->body.len < sizeof net->body - 1u ? call->wire->body.len : sizeof net->body - 1u;
    if (club_step0_path_has(call->wire->path, "/getUpdates")) {
        net->polls++;
        return club_step0_give(call, reply, club_step0_updates);
    }
    if (copy > 0u) memcpy(net->body, call->wire->body.ptr, copy);
    net->body[copy] = '\0';
    if (club_step0_path_has(call->wire->path, "/sendMessage")) {
        net->sends++;
        return club_step0_give(call, reply, club_step0_sent_ok);
    }
    if (club_step0_path_has(call->wire->path, "/deleteMessage")) {
        net->deletes++;
        return club_step0_give(call, reply, club_step0_deleted_ok);
    }
    net->others++;
    return HTTPS_UNREACHABLE;
}

static https_outcome club_step0_serve(void *context, const https_exchange *call, https_reply *reply) {
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return club_step0_give(call, reply, club_step0_d1_empty);
    }
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.telegram.org"))) {
        return club_step0_telegram(context, call, reply);
    }
    return HTTPS_UNREACHABLE;
}

static bool club_step0_credentials(const char *extra) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_step0_text, sizeof club_step0_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_step0_owner, extra);
    if (written <= 0 || (size_t)written >= sizeof club_step0_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"),
                              club_step0_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static bool club_step0_boot(const char *extra) {
    const root_config *root = club_sim_root(0);
    uint32_t blob_bytes = (uint32_t)hostsim_push_mark(root) + 16777216u;
    hostsim_config given = {.root = root, .serve = club_step0_serve, .serve_context = &club_step0_net,
                            .blobs = {club_step0_blobs, sizeof club_step0_blobs, blob_bytes}};
    memset(&club_step0_net, 0, sizeof club_step0_net);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_step0_credentials(extra)) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool club_step0_restart(const char *extra) {
    return club_sim_stopped() && club_step0_credentials(extra) && club_sim_again();
}

static bool club_step0_call(const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    uint32_t client;
    int written = snprintf(club_step0_text, sizeof club_step0_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}",
                           tool, arguments);
    club_step0_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_step0_text) return false;
    request.body = (core_str_t){club_step0_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    core_str_t answer = hostsim_body_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_step0_reply - 1u ? answer.len : sizeof club_step0_reply - 1u;
    if (copy > 0u) memcpy(club_step0_reply, answer.ptr, copy);
    club_step0_reply[copy] = '\0';
    return copy > 0u && strstr(club_step0_reply, "\"isError\":true") == NULL;
}

static void club_step0_prepare(ctest_t *test) {
    static char person[128];
    for (uint32_t number = 2u; number <= 6u; number++) {
        (void)snprintf(person, sizeof person, "\"action\":\"add\",\"name\":\"person %u\",\"email\":\"caller0%u@example.org\"",
                       (unsigned)number, (unsigned)number);
        CHECK(test, club_step0_call("people", person));
    }
    for (uint32_t index = 0; index < CLUB_STEP0_ONCE_CALLS; index++) {
        CHECK(test, club_step0_call("posting", club_step0_once[index]));
    }
    for (uint32_t index = 0; index < CLUB_STEP0_CHANNEL_CALLS; index++) {
        CHECK(test, club_step0_call("posting", club_step0_channel[index]));
    }
}

static void club_step0_token_then_switch(ctest_t *test) {
    CHECK(test, club_step0_restart(club_step0_token));
    CHECK(test, club_step0_call("posting", "\"action\":\"chan_setup_show\",\"channel\":10"));
    CHECK(test, strstr(club_step0_reply, "route=1 ids=1 switch=0 halted=0") != NULL);
    CHECK(test, club_step0_call("posting",
                                "\"action\":\"switch_set\",\"channel\":10,\"enabled\":true,\"old_publisher_stopped\":true"));
}

static void club_step0_setup(ctest_t *test) {
    club_step0_prepare(test);
    club_step0_token_then_switch(test);
}

static bool club_step0_hex_after(const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(club_step0_reply, marker);
    if (found == NULL || strlen(found) < strlen(marker) + digits) return false;
    memcpy(dest, found + strlen(marker), digits);
    dest[digits] = '\0';
    return strspn(dest, "0123456789abcdef") == digits;
}

static void club_step0_compose(ctest_t *test, const char *key, char post[33]) {
    static char args[256];
    int64_t start_utc = hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_STEP0_START_S;
    (void)snprintf(args, sizeof args,
                   "\"action\":\"compose\",\"key\":\"%s\",\"channel\":10,\"lang\":\"en\",\"brand\":1,"
                   "\"start_utc\":%lld,\"text\":\"Test message %s\"",
                   key, (long long)start_utc, key);
    CHECK(test, club_step0_call("posting", args));
    CHECK(test, club_step0_hex_after("post: ", post, 32u));
}

static void club_step0_approve(ctest_t *test, const char *post) {
    static char args[256];
    static char hash[65];
    (void)snprintf(args, sizeof args, "\"action\":\"show\",\"post_id\":\"%s\"", post);
    CHECK(test, club_step0_call("posting", args));
    CHECK(test, club_step0_hex_after("content_hash: ", hash, 64u));
    (void)snprintf(args, sizeof args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", post, hash);
    CHECK(test, club_step0_call("posting", args));
}

static void club_step0_schedule(ctest_t *test, const char *post) {
    static char args[128];
    int64_t due_utc = hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_STEP0_DUE_S;
    (void)snprintf(args, sizeof args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   post, (long long)due_utc);
    CHECK(test, club_step0_call("posting", args));
}

static void club_step0_wait(ctest_t *test) {
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_STEP0_WAIT_MS), HOSTSIM_RUNNING);
}

static void club_step0_show(ctest_t *test, const char *post) {
    static char args[128];
    (void)snprintf(args, sizeof args, "\"action\":\"show\",\"post_id\":\"%s\"", post);
    CHECK(test, club_step0_call("posting", args));
}

static void club_step0_switch(ctest_t *test, const char *enabled) {
    static char args[128];
    (void)snprintf(args, sizeof args,
                   "\"action\":\"switch_set\",\"channel\":10,\"enabled\":%s,\"old_publisher_stopped\":true", enabled);
    CHECK(test, club_step0_call("posting", args));
}

static void club_step0_t_calls_as_written_send_one_message_and_withdraw_one(ctest_t *test) {
    static char post[33];
    static char args[256];
    CHECK(test, club_step0_boot(""));
    club_step0_setup(test);
    club_step0_compose(test, "first-test", post);
    club_step0_approve(test, post);
    club_step0_schedule(test, post);
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_step0_net.sends, 1u);
    CHECK(test, strstr(club_step0_net.body, "Test message first-test") != NULL);
    CHECK(test, strstr(club_step0_net.body, "-1009998887776") != NULL);
    club_step0_show(test, post);
    CHECK(test, strstr(club_step0_reply, "live") != NULL);
    (void)snprintf(args, sizeof args,
                   "\"action\":\"compose\",\"key\":\"first-test\",\"channel\":10,\"lang\":\"en\",\"brand\":1,"
                   "\"start_utc\":1900000000,\"text\":\"Again\"");
    CHECK(test, !club_step0_call("posting", args));
    CHECK(test, strstr(club_step0_reply, "a post with this key exists") != NULL);
    (void)snprintf(args, sizeof args, "\"action\":\"withdraw\",\"post_id\":\"%s\"", post);
    CHECK(test, club_step0_call("posting", args));
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_step0_net.deletes, 1u);
    CHECK_EQ_U64(test, club_step0_net.sends, 1u);
    club_step0_show(test, post);
    CHECK(test, club_sim_stopped());
}

static void club_step0_t_switch_off_holds_the_post_until_switched_on(ctest_t *test) {
    static char post[33];
    CHECK(test, club_step0_boot(""));
    club_step0_setup(test);
    club_step0_compose(test, "switch-test", post);
    club_step0_approve(test, post);
    club_step0_switch(test, "false");
    club_step0_schedule(test, post);
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_step0_net.sends, 0u);
    club_step0_show(test, post);
    club_step0_switch(test, "true");
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_step0_net.sends, 1u);
    club_step0_show(test, post);
    CHECK(test, club_sim_stopped());
}

static void club_step0_t_restart_before_the_due_time_sends_once(ctest_t *test) {
    static char post[33];
    CHECK(test, club_step0_boot(""));
    club_step0_setup(test);
    club_step0_compose(test, "restart-test", post);
    club_step0_approve(test, post);
    club_step0_schedule(test, post);
    CHECK(test, club_step0_restart(club_step0_token));
    CHECK_EQ_U64(test, club_step0_net.sends, 0u);
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_step0_net.sends, 1u);
    CHECK(test, club_step0_restart(club_step0_token));
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_step0_net.sends, 1u);
    CHECK(test, club_sim_stopped());
}

static void club_step0_quiet(ctest_t *test) {
    uint32_t bytes = 0u;
    const telegram_in_poll *poll;
    club_step0_wait(test);
    poll = hostsim_state(&club_sim_host, CLUB_INBOX, "sources.telegram_in", &bytes);
    CHECK(test, poll != NULL && poll->disabled == 1u && poll->call == 0u);
    CHECK_EQ_U64(test, club_step0_net.polls, 0u);
}

static void club_step0_t_inbox_never_polls_when_the_token_appears(ctest_t *test) {
    CHECK(test, club_step0_boot(""));
    club_step0_quiet(test);
    CHECK(test, club_step0_restart(club_step0_token));
    club_step0_quiet(test);
    CHECK(test, club_step0_call("inbox", "\"action\":\"source_settings\""));
    CHECK(test, strstr(club_step0_reply, "\\\"telegram\\\":{\\\"enabled\\\":0") != NULL);
    CHECK(test, club_step0_call("inbox", "\"action\":\"source_set\",\"source\":\"telegram\",\"enabled\":false"));
    CHECK(test, club_step0_restart(club_step0_token));
    club_step0_quiet(test);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_step0",
            {"calls_as_written_send_one_message_and_withdraw_one", club_step0_t_calls_as_written_send_one_message_and_withdraw_one},
            {"switch_off_holds_the_post_until_switched_on", club_step0_t_switch_off_holds_the_post_until_switched_on},
            {"restart_before_the_due_time_sends_once", club_step0_t_restart_before_the_due_time_sends_once},
            {"inbox_never_polls_when_the_token_appears", club_step0_t_inbox_never_polls_when_the_token_appears})
