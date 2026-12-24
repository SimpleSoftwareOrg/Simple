#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

enum {
    CLUB_PSETUP_TEXT_BYTES = 2048,
    CLUB_PSETUP_BODY_BYTES = 8192,
    CLUB_PSETUP_DAY_MS = 86400000,
    CLUB_PSETUP_HOUR_S = 3600,
    CLUB_PSETUP_TEN_MIN_MS = 600000,
    CLUB_PSETUP_SYNC_MS = 30000,
    CLUB_PSETUP_BLOBS_STORE = 201326592,
    CLUB_PSETUP_NON_OWNER_ACTIONS = 19
};

typedef struct club_psetup_capture {
    uint32_t posting_calls;
    uint32_t other_calls;
    uint32_t d1_event_calls;
    uint32_t body_len;
    const char *d1_status;
    const char *d1_name;
    char d1_id[40];
    char body[CLUB_PSETUP_BODY_BYTES];
} club_psetup_capture;

static const char club_psetup_owner[] = "caller01@example.org";
static const char club_psetup_d1_empty[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
    "\"errors\":[],\"messages\":[],\"success\":true}";
static const char club_psetup_tg_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char club_psetup_creds_extra[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n"
    "TELEGRAM_BOT_TOKEN=fake-posting-token-001\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n";

static club_psetup_capture club_psetup_net;
static char club_psetup_text[CLUB_PSETUP_TEXT_BYTES];
static char club_psetup_reply[CLUB_PSETUP_BODY_BYTES];
static char club_psetup_d1_buf[CLUB_PSETUP_TEXT_BYTES];
static _Alignas(16) unsigned char club_psetup_blobs[CLUB_PSETUP_BLOBS_STORE];

static const char *const club_psetup_refused_args[CLUB_PSETUP_NON_OWNER_ACTIONS] = {
    "\"action\":\"setup_show\"",
    "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"",
    "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,"
    "\"enabled\":true,\"langs\":[\"en\"],\"name\":\"tg_main\"",
    "\"action\":\"route_set\",\"route_id\":1,\"channel\":1,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]",
    "\"action\":\"image_base_set\",\"base_url\":\"https://images.example/club\"",
    "\"action\":\"limits_set\",\"missed_limit_s\":600",
    "\"action\":\"editors_set\",\"person\":1,\"role\":2",
    "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true",
    "\"action\":\"rule_set\",\"kind\":\"quiet_date_add\",\"local_day\":20000",
    "\"action\":\"chan_setup_show\"",
    "\"action\":\"switch_set\",\"channel\":1,\"enabled\":false",
    "\"action\":\"watch_set\",\"watch_days\":7",
    "\"action\":\"desk_setup_show\"",
    "\"action\":\"desk_caller_set\",\"person\":5,\"enabled\":true",
    "\"action\":\"desk_site_set\",\"channel\":2,\"site_id\":10,\"flags\":1",
    "\"action\":\"desk_lease_set\",\"lease_minutes\":30",
    "\"action\":\"playbook_set\",\"channel\":2,\"name\":\"site_pb\","
    "\"playbook_hash\":\"abababababababababababababababababababababababababababababababab\"",
    "\"action\":\"status\"",
};

static bool club_psetup_is_posting_host(core_str_t host) {
    static const char *const hosts[] = {
        "api.telegram.org", "chatapi.viber.com", "graph.facebook.com",
        "graph.instagram.com", "mybusiness.googleapis.com"};
    for (uint32_t index = 0; index < 5u; index++) {
        if (core_str_eq(host, core_str_from_cstr(hosts[index]))) return true;
    }
    return false;
}

static https_outcome club_psetup_answer_d1(const https_exchange *call, https_reply *reply,
                                            club_psetup_capture *capture) {
    int written;
    reply->exchanged = 1u;
    reply->status = 200u;
    if (capture->d1_status == NULL ||
        core_str_find(call->wire->body, core_str_from_cstr("FROM event)")) == CORE_NPOS) {
        if (sizeof club_psetup_d1_empty - 1u > call->capacity) return HTTPS_TOO_LARGE;
        memcpy(call->answer, club_psetup_d1_empty, sizeof club_psetup_d1_empty - 1u);
        reply->body_len = sizeof club_psetup_d1_empty - 1u;
        return HTTPS_ANSWERED;
    }
    capture->d1_event_calls++;
    written = snprintf(club_psetup_d1_buf, sizeof club_psetup_d1_buf,
                       "{\"result\":[{\"results\":["
                       "{\"id\":\"%s\",\"starts\":\"2027-01-16T19:30:00+00:00\","
                       "\"ends\":\"2027-01-17T01:30:00+00:00\","
                       "\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                       "\"status\":\"%s\",\"name\":\"%s\",\"series\":null,\"extra\":null,"
                       "\"sold_out\":0,\"kind\":\"concert\"}],\"success\":true,\"meta\":{\"changes\":0}}],"
                       "\"errors\":[],\"messages\":[],\"success\":true}",
                       capture->d1_id, capture->d1_status, capture->d1_name);
    if (written <= 0 || (size_t)written > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_psetup_d1_buf, (size_t)written);
    reply->body_len = (size_t)written;
    return HTTPS_ANSWERED;
}

static https_outcome club_psetup_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_psetup_capture *capture = context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return club_psetup_answer_d1(call, reply, capture);
    }
    if (!club_psetup_is_posting_host(call->wire->host)) {
        capture->other_calls++;
        return HTTPS_UNREACHABLE;
    }
    capture->posting_calls++;
    capture->body_len = call->wire->body.len < CLUB_PSETUP_BODY_BYTES - 1u
                            ? (uint32_t)call->wire->body.len
                            : CLUB_PSETUP_BODY_BYTES - 1u;
    if (capture->body_len > 0u) memcpy(capture->body, call->wire->body.ptr, capture->body_len);
    capture->body[capture->body_len] = '\0';
    reply->exchanged = 1u;
    reply->status = 200u;
    if (sizeof club_psetup_tg_ok - 1u > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_psetup_tg_ok, sizeof club_psetup_tg_ok - 1u);
    reply->body_len = sizeof club_psetup_tg_ok - 1u;
    return HTTPS_ANSWERED;
}

static bool club_psetup_write_creds(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_psetup_text, sizeof club_psetup_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_psetup_owner,
                           club_psetup_creds_extra);
    if (written <= 0 || (size_t)written >= sizeof club_psetup_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"),
                              club_psetup_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static bool club_psetup_start(void) {
    const root_config *root = club_sim_root(0);
    uint64_t mark = hostsim_push_mark(root);
    uint32_t blob_bytes = (uint32_t)mark + 16777216u;
    size_t blob_need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    hostsim_config given = {.root = root, .serve = club_psetup_serve, .serve_context = &club_psetup_net,
                            .blobs = {club_psetup_blobs, sizeof club_psetup_blobs, blob_bytes}};
    if (mark == 0u || blob_need == 0u || blob_need > sizeof club_psetup_blobs) return false;
    memset(&club_psetup_net, 0, sizeof club_psetup_net);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_psetup_write_creds()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static void club_psetup_call_as(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    uint32_t client;
    int written = snprintf(club_psetup_text, sizeof club_psetup_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}",
                           tool, arguments);
    club_psetup_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_psetup_text) return;
    request.body = (core_str_t){club_psetup_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_psetup_reply - 1u ? answer.len : sizeof club_psetup_reply - 1u;
    if (copy > 0u) memcpy(club_psetup_reply, answer.ptr + answer.len - copy, copy);
    club_psetup_reply[copy] = '\0';
}

static bool club_psetup_call_ok(const char *token_name, const char *tool, const char *arguments) {
    club_psetup_call_as(token_name, tool, arguments);
    return club_sim_served(core_str_from_cstr(club_psetup_reply));
}

static bool club_psetup_call_refused(const char *token_name, const char *tool, const char *arguments) {
    club_psetup_call_as(token_name, tool, arguments);
    return strstr(club_psetup_reply, "\"isError\":true") != NULL ||
           strstr(club_psetup_reply, "\"isError\": true") != NULL;
}

static bool club_psetup_hex_char(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

static bool club_psetup_extract_hex(const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(club_psetup_reply, marker);
    if (found == NULL) return false;
    found += strlen(marker);
    for (uint32_t idx = 0; idx < digits; idx++) {
        if (!club_psetup_hex_char((unsigned char)found[idx])) return false;
        dest[idx] = found[idx];
    }
    dest[digits] = '\0';
    return true;
}

static void club_psetup_check_non_owner_refusals(ctest_t *test) {
    CHECK(test, club_psetup_call_ok("caller01", "people",
                                    "\"action\":\"add\",\"name\":\"guest\",\"email\":\"caller02@example.org\""));
    for (uint32_t idx = 0; idx < CLUB_PSETUP_NON_OWNER_ACTIONS; idx++) {
        CHECK(test, club_psetup_call_refused("caller02", "posting", club_psetup_refused_args[idx]));
    }
}

static void club_psetup_configure_channel(ctest_t *test) {
    CHECK(test, club_psetup_call_refused("caller01", "posting",
                                         "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true"));
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\""));
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,"
                                    "\"enabled\":true,\"text_max_chars\":2200,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\""));
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"route_set\",\"route_id\":1,\"channel\":1,\"brand\":1,"
                                    "\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\""));
    CHECK(test, club_psetup_call_refused("caller01", "posting",
                                         "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true"));
}

static void club_psetup_wrong_route_first(ctest_t *test) {
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"route_set\",\"route_id\":2,\"channel\":1,\"brand\":0,"
                                    "\"kind_mask\":0,\"enabled\":true,\"lang\":\"en\""));
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"route_ids_set\",\"route_id\":2,\"channel\":1,"
                                    "\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]"));
    CHECK(test, club_psetup_call_refused("caller01", "posting",
                                         "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true"));
}

static void club_psetup_configure_roles_and_switch(ctest_t *test) {
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,"
                                    "\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]"));
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"image_base_set\",\"base_url\":\"https://images.example/club\""));
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"editors_set\",\"person\":1,\"role\":2"));
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true"));
    CHECK(test, club_psetup_call_refused("caller01", "posting",
                                         "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true"));
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true"));
}

static bool club_psetup_publish_event(void) {
    (void)snprintf(club_psetup_net.d1_id, sizeof club_psetup_net.d1_id,
                   "e1000000-0000-0000-0000-000000000007");
    club_psetup_net.d1_status = "published";
    club_psetup_net.d1_name = "Approved setup concert";
    if (!club_psetup_call_ok("caller01", "sync", "\"action\":\"run\"")) return false;
    return hostsim_run_for(&club_sim_host, CLUB_PSETUP_SYNC_MS) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_psetup_approve_schedule_and_send(ctest_t *test, const char *hex_post, const char *hex_hash) {
    static char args[256];
    int64_t due_utc = (int64_t)hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_PSETUP_HOUR_S;
    (void)snprintf(args, sizeof args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"",
                   hex_post, hex_hash);
    CHECK(test, club_psetup_call_ok("caller01", "posting", args));
    (void)snprintf(args, sizeof args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   hex_post, (long long)due_utc);
    CHECK(test, club_psetup_call_ok("caller01", "posting", args));
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host,
                                       CLUB_PSETUP_HOUR_S * 1000u + CLUB_PSETUP_TEN_MIN_MS), HOSTSIM_RUNNING);
}

static void club_psetup_t_empty_allows_setup_but_refuses_people(ctest_t *test) {
    CHECK(test, club_psetup_start());
    CHECK(test, club_psetup_call_ok("caller01", "posting", "\"action\":\"setup_show\""));
    CHECK(test, club_psetup_call_ok("caller01", "posting", "\"action\":\"chan_setup_show\""));
    CHECK(test, club_psetup_call_ok("caller01", "posting", "\"action\":\"desk_setup_show\""));
    CHECK(test, club_psetup_call_refused("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, club_psetup_call_refused("caller01", "posting",
        "\"action\":\"show\",\"post_id\":\"00000000000000000000000000000001\""));
    CHECK(test, club_psetup_call_refused("caller01", "posting",
        "\"action\":\"where\",\"event_id\":\"e1000000000000000000000000000007\""));
    CHECK(test, club_sim_stopped());
}

static void club_psetup_t_non_owner_refused_every_setup_action(ctest_t *test) {
    CHECK(test, club_psetup_start());
    club_psetup_check_non_owner_refusals(test);
    CHECK_EQ_U64(test, club_psetup_net.posting_calls, 0u);
    CHECK(test, club_sim_stopped());
}

static void club_psetup_fetch_waiting_hash(ctest_t *test, char *hex_post, char *hex_hash) {
    static char args[128];
    CHECK(test, club_psetup_call_ok("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, club_psetup_extract_hex("post ", hex_post, 32u));
    (void)snprintf(args, sizeof args, "\"action\":\"show\",\"post_id\":\"%s\"", hex_post);
    CHECK(test, club_psetup_call_ok("caller01", "posting", args));
    CHECK(test, club_psetup_extract_hex("content_hash: ", hex_hash, 64u));
}

static void club_psetup_check_remote_id(ctest_t *test) {
    uint32_t bytes = 0;
    const publications_book *pubs = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.publications", &bytes);
    CHECK(test, pubs != NULL);
    if (pubs == NULL) return;
    CHECK_EQ_U64(test, pubs->count, 1u);
    if (pubs->count == 0u) return;
    CHECK_EQ_U64(test, pubs->records[0].remote_id_bytes, 17u);
    CHECK(test, memcmp(pubs->remote_ids[0], "-1009998887776:42", 17u) == 0);
}

static void club_psetup_check_live_publication(ctest_t *test) {
    CHECK_EQ_U64(test, club_psetup_net.posting_calls, 1u);
    CHECK(test, strstr(club_psetup_net.body, "Approved setup concert") != NULL);
    CHECK(test, club_psetup_call_ok("caller01", "posting",
                                    "\"action\":\"where\",\"event_id\":\"e1000000000000000000000000000007\""));
    CHECK(test, strstr(club_psetup_reply, "state=live") != NULL);
    club_psetup_check_remote_id(test);
    CHECK(test, club_psetup_call_ok("caller01", "posting", "\"action\":\"status\""));
    CHECK(test, strstr(club_psetup_reply, "ch=1 mode=api switch=on halted=no why=none") != NULL);
    CHECK(test, strstr(club_psetup_reply, "ok_id=-1009998887776:42") != NULL);
    CHECK(test, strstr(club_psetup_reply, "fail_utc=none") != NULL);
}

static const rules_state *club_psetup_rule_send(ctest_t *test, const char *args) {
    uint32_t bytes = 0u;
    CHECK(test, club_psetup_call_ok("caller01", "posting", args));
    return hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.rules", &bytes);
}

static void club_psetup_rule_week_batch_through_endpoint(ctest_t *test) {
    const rules_state *rules = NULL;
    CHECK(test, club_psetup_start());
    rules = club_psetup_rule_send(test,
                                  "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":0,"
                                  "\"dst_offset_s\":0,\"dst_start_month\":0,\"dst_start_hour_utc\":0,"
                                  "\"dst_end_month\":0,\"dst_end_hour_utc\":0");
    CHECK(test, rules != NULL);
    rules = club_psetup_rule_send(test,
                                  "\"action\":\"rule_set\",\"kind\":\"week_batch_add\",\"channel\":1");
    CHECK(test, rules != NULL);
    if (rules != NULL) CHECK(test, rules_week_batch_enabled(rules, 1u));
    rules = club_psetup_rule_send(test,
                                  "\"action\":\"rule_set\",\"kind\":\"week_batch_remove\",\"channel\":1");
    CHECK(test, rules != NULL);
    if (rules != NULL) CHECK(test, !rules_week_batch_enabled(rules, 1u));
    CHECK(test, club_sim_stopped());
}

static void club_psetup_t_full_path_through_endpoint(ctest_t *test) {
    static char hex_post[33];
    static char hex_hash[65];
    CHECK(test, club_psetup_start());
    club_psetup_configure_channel(test);
    club_psetup_wrong_route_first(test);
    club_psetup_configure_roles_and_switch(test);
    CHECK(test, club_psetup_publish_event());
    club_psetup_fetch_waiting_hash(test, hex_post, hex_hash);
    club_psetup_approve_schedule_and_send(test, hex_post, hex_hash);
    club_psetup_check_live_publication(test);
    CHECK(test, club_sim_stopped());
}


static void club_psetup_reader_setup(ctest_t *test, char hex_post[33], char hex_hash[65]) {
    CHECK(test, club_psetup_start());
    CHECK(test, club_psetup_call_ok("caller01", "people",
                                    "\"action\":\"add\",\"name\":\"guest\",\"email\":\"caller02@example.org\""));
    club_psetup_configure_channel(test);
    club_psetup_wrong_route_first(test);
    club_psetup_configure_roles_and_switch(test);
    CHECK(test, club_psetup_call_ok("caller01", "posting", "\"action\":\"editors_set\",\"person\":2,\"role\":1"));
    CHECK(test, club_psetup_publish_event());
    club_psetup_fetch_waiting_hash(test, hex_post, hex_hash);
    club_psetup_approve_schedule_and_send(test, hex_post, hex_hash);
}

static void club_psetup_t_reader_sees_where_and_status(ctest_t *test) {
    static char hex_post[33];
    static char hex_hash[65];
    club_psetup_reader_setup(test, hex_post, hex_hash);
    CHECK(test, club_psetup_call_ok("caller02", "posting",
                                    "\"action\":\"where\",\"event_id\":\"e1000000000000000000000000000007\""));
    CHECK(test, strstr(club_psetup_reply, "state=live") != NULL);
    CHECK(test, club_psetup_call_ok("caller02", "posting", "\"action\":\"status\""));
    CHECK(test, strstr(club_psetup_reply, "ch=1 mode=api switch=on") != NULL);
    CHECK(test, strstr(club_psetup_reply, "ok_id=-1009998887776:42") != NULL);
    CHECK(test, club_sim_stopped());
}

static void club_psetup_help_answers(ctest_t *test, const char *token_name, char *body) {
    const char *found = NULL;
    CHECK(test, club_psetup_call_ok(token_name, "posting", "\"action\":\"help\",\"about\":\"approve\""));
    found = strstr(club_psetup_reply, "{\"jsonrpc\"");
    CHECK(test, found != NULL && strstr(found, "- approve (posting_approve): ") != NULL);
    (void)snprintf(body, CLUB_PSETUP_BODY_BYTES, "%s", found == NULL ? "" : found);
}

static void club_psetup_t_help_is_the_same_with_a_channel_and_a_post(ctest_t *test) {
    static char hex_post[33];
    static char hex_hash[65];
    static char empty[CLUB_PSETUP_BODY_BYTES];
    static char filled[CLUB_PSETUP_BODY_BYTES];
    CHECK(test, club_psetup_start());
    club_psetup_help_answers(test, "caller01", empty);
    CHECK(test, club_sim_stopped());
    club_psetup_reader_setup(test, hex_post, hex_hash);
    club_psetup_help_answers(test, "caller01", filled);
    CHECK_EQ_STR(test, filled, empty);
    club_psetup_help_answers(test, "caller02", filled);
    CHECK_EQ_STR(test, filled, empty);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_setup",
            {"empty_allows_setup_but_refuses_people", club_psetup_t_empty_allows_setup_but_refuses_people},
            {"non_owner_refused_every_setup_action", club_psetup_t_non_owner_refused_every_setup_action},
            {"rule_week_batch_through_endpoint", club_psetup_rule_week_batch_through_endpoint},
            {"full_path_through_endpoint", club_psetup_t_full_path_through_endpoint},
            {"reader_sees_where_and_status", club_psetup_t_reader_sees_where_and_status},
            {"help_is_the_same_with_a_channel_and_a_post", club_psetup_t_help_is_the_same_with_a_channel_and_a_post})
