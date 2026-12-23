#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    CLUB_ALERT_TEXT_BYTES = 2048,
    CLUB_ALERT_BODY_BYTES = 8192,
    CLUB_ALERT_DAY_MS = 86400000,
    CLUB_ALERT_BLOBS_STORE = 201326592
};

static const char club_alert_owner[] = "caller01@example.org";
static const char club_alert_creds_extra[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n";

static char club_alert_text[CLUB_ALERT_TEXT_BYTES];
static char club_alert_reply[CLUB_ALERT_BODY_BYTES];
static char club_alert_args[256];
static _Alignas(8) unsigned char club_alert_buf[8192];
static _Alignas(16) unsigned char club_alert_blobs[CLUB_ALERT_BLOBS_STORE];

static bool club_alert_write_creds(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_alert_text, sizeof club_alert_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_alert_owner, club_alert_creds_extra);
    if (written <= 0 || (size_t)written >= sizeof club_alert_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), club_alert_text, (size_t)written,
                              0600) == PORTS_KFS_OK;
}

static bool club_alert_start(void) {
    const root_config *root = club_sim_root(0);
    uint64_t mark = hostsim_push_mark(root);
    uint32_t blob_bytes = (uint32_t)mark + 16777216u;
    size_t blob_need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    hostsim_config given = {.root = root, .serve = NULL, .serve_context = NULL,
                            .blobs = {club_alert_blobs, sizeof club_alert_blobs, blob_bytes}};
    if (mark == 0u || blob_need == 0u || blob_need > sizeof club_alert_blobs) return false;
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_alert_write_creds()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool club_alert_push(uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = CLUB_POSTING, .kind = kind, .len = len, .payload = payload};
    return evhost_push(&club_sim_host.memory.host, &input) == EVHOST_OK &&
           hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_alert_call_as(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    uint32_t client;
    int written = snprintf(club_alert_text, sizeof club_alert_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    club_alert_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_alert_text) return;
    request.body = (core_str_t){club_alert_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_alert_reply - 1u ? answer.len : sizeof club_alert_reply - 1u;
    if (copy > 0u) memcpy(club_alert_reply, answer.ptr + answer.len - copy, copy);
    club_alert_reply[copy] = '\0';
}

static bool club_alert_ok(const char *token_name, const char *tool, const char *arguments) {
    club_alert_call_as(token_name, tool, arguments);
    return club_sim_served(core_str_from_cstr(club_alert_reply));
}

static bool club_alert_extract_hex(const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(club_alert_reply, marker);
    if (found == NULL) return false;
    found += strlen(marker);
    for (uint32_t idx = 0; idx < digits; idx++) {
        unsigned char byte = (unsigned char)found[idx];
        if (!((byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f'))) return false;
        dest[idx] = found[idx];
    }
    dest[digits] = '\0';
    return true;
}

static void club_alert_roles(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = 1u, .role = 2u};
    editorial_posting_approver_set approver = {.person = 1u, .enabled = 1u};
    CHECK(test, club_alert_push(EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor));
    CHECK(test, club_alert_push(EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver));
}

static void t_silent_day_has_no_alerts_and_both_actions_answer_empty(ctest_t *test) {
    CHECK(test, club_alert_start());
    club_alert_roles(test);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_ALERT_DAY_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_settle(&club_sim_host), HOSTSIM_RUNNING);
    CHECK(test, club_alert_ok("caller01", "posting", "\"action\":\"alerts\""));
    CHECK(test, strstr(club_alert_reply, "alerts: 0 dropped=0") != NULL);
    CHECK(test, club_alert_ok("caller01", "posting", "\"action\":\"waiting_all\""));
    CHECK(test, strstr(club_alert_reply, "waiting_all:") != NULL);
    CHECK(test, strstr(club_alert_reply, "drafts count=0 oldest_age_s=0 action=none") != NULL);
    CHECK(test, strstr(club_alert_reply, "publications_wait count=0 oldest_age_s=0 action=none") != NULL);
    CHECK(test, strstr(club_alert_reply, "channels_halted count=0 oldest_age_s=0 action=none") != NULL);
    CHECK(test, club_sim_stopped());
}

static bool club_alert_draft_wanted(void) {
    editorial_draft_wanted draft;
    static const char body[] = "Alert endpoint draft";
    uint16_t text_len = (uint16_t)(sizeof body - 1u);
    memset(&draft, 0, sizeof draft);
    memset(draft.post_id, 0x11, 16);
    memset(draft.event_id, 0x22, 16);
    posting_approval_mark_no_event(draft.event_id);
    draft.event_start_utc = 1800000000;
    draft.revision = 1u;
    draft.text_bytes = text_len;
    draft.channel = 1u;
    draft.brand = 1u;
    draft.lang[0] = 'e';
    draft.lang[1] = 'n';
    draft.editor = 1u;
    draft.origin = 2u;
    draft.actor = 2u;
    memcpy(club_alert_buf, &draft, sizeof draft);
    memcpy(club_alert_buf + sizeof draft, body, text_len);
    return club_alert_push(EDITORIAL_DRAFT_WANTED, club_alert_buf, (uint32_t)sizeof draft + text_len);
}

static void club_alert_check_raised(ctest_t *test) {
    CHECK(test, club_alert_ok("caller01", "posting", "\"action\":\"alerts\""));
    CHECK(test, strstr(club_alert_reply, "alerts: 1 dropped=0") != NULL);
    CHECK(test, strstr(club_alert_reply, "kind=draft_wait") != NULL);
    CHECK(test, strstr(club_alert_reply, "action=approve post_id=11111111111111111111111111111111") != NULL);
    CHECK(test, club_alert_ok("caller01", "posting", "\"action\":\"waiting_all\""));
    CHECK(test, strstr(club_alert_reply, "drafts count=1") != NULL);
    CHECK(test, strstr(club_alert_reply, "action=approve post_id=11111111111111111111111111111111") != NULL);
}

static void t_failure_alert_raised_and_closed_through_endpoint(ctest_t *test) {
    char hex_post[33], hex_hash[65];
    CHECK(test, club_alert_start());
    club_alert_roles(test);
    CHECK(test, club_alert_draft_wanted());
    club_alert_check_raised(test);
    (void)snprintf(club_alert_args, sizeof club_alert_args,
                   "\"action\":\"show\",\"post_id\":\"11111111111111111111111111111111\"");
    CHECK(test, club_alert_ok("caller01", "posting", club_alert_args));
    CHECK(test, club_alert_extract_hex("content_hash: ", hex_hash, 64u));
    memcpy(hex_post, "11111111111111111111111111111111", 33u);
    (void)snprintf(club_alert_args, sizeof club_alert_args,
                   "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", hex_post, hex_hash);
    CHECK(test, club_alert_ok("caller01", "posting", club_alert_args));
    CHECK(test, club_alert_ok("caller01", "posting", "\"action\":\"alerts\""));
    CHECK(test, strstr(club_alert_reply, "alerts: 0 dropped=0") != NULL);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_alerts",
            {"silent_day_has_no_alerts_and_both_actions_answer_empty",
             t_silent_day_has_no_alerts_and_both_actions_answer_empty},
            {"failure_alert_raised_and_closed_through_endpoint",
             t_failure_alert_raised_and_closed_through_endpoint})
