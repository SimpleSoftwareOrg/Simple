#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_inbox_support.h"
#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"
#include "lib/fmt/hmac/hmac.h"

enum {
    CLUB_INBOX_HOOKS_TEST_REQUEST_BYTES = 2048,
    CLUB_INBOX_HOOKS_TEST_LOG_BYTES = 4194304,
    CLUB_INBOX_HOOKS_TEST_BLOBS_VISIBLE = 8
};

typedef struct club_inbox_hooks_test_tally {
    uint32_t messages;
    uint32_t ready;
    uint32_t hooks;
} club_inbox_hooks_test_tally;

static const char club_inbox_hooks_test_account_id[] = "page_acct_fixture_01";
static const char club_inbox_hooks_test_comment_body[] =
    "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_fixture_01\",\"time\":1769940000,"
    "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"cmt_fixture_101\","
    "\"post_id\":\"post_fixture_201\",\"from\":{\"id\":\"guest_fixture_301\"},"
    "\"message\":\"Fixture page comment\",\"created_time\":1769940000}}]}]}";
static const char club_inbox_hooks_test_wrong_secret[] = "fixture-wrong-secret-01";
static unsigned char club_inbox_hooks_test_request[CLUB_INBOX_HOOKS_TEST_REQUEST_BYTES];
static unsigned char club_inbox_hooks_test_log_before[CLUB_INBOX_HOOKS_TEST_LOG_BYTES];
static unsigned char club_inbox_hooks_test_log_after[CLUB_INBOX_HOOKS_TEST_LOG_BYTES];
static uint8_t club_inbox_hooks_test_sign_key[64];
static uint8_t club_inbox_hooks_test_sign_message[512];
static char club_inbox_hooks_test_signature[65];
static char club_inbox_hooks_test_signature_line[128];
static char club_inbox_hooks_test_length_text[16];
static char club_inbox_hooks_test_target[256];
static char club_inbox_hooks_test_preimage[128];
static char club_inbox_hooks_test_account_hex[65];
static char club_inbox_hooks_test_args[256];
static club_inbox_hooks_test_tally club_inbox_hooks_test_tally_room;
static ports_kfs_dirent_t club_inbox_hooks_test_dirents[CLUB_INBOX_HOOKS_TEST_BLOBS_VISIBLE];

static bool club_inbox_hooks_test_account_hash(const char *account_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    int written = snprintf(club_inbox_hooks_test_preimage, sizeof club_inbox_hooks_test_preimage,
                           "hook:acct:%s", account_id);
    if (written <= 0 || (size_t)written >= sizeof club_inbox_hooks_test_preimage) return false;
    return sha256_of(club_inbox_hooks_test_preimage, (size_t)written, out_hash);
}

static void club_inbox_hooks_test_hex(const uint8_t *bytes, size_t count, char *out) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        out[index * 2u] = digits[(bytes[index] >> 4u) & 0x0Fu];
        out[index * 2u + 1u] = digits[bytes[index] & 0x0Fu];
    }
    out[count * 2u] = '\0';
}

static bool club_inbox_hooks_test_enable_through_owner(void) {
    uint8_t digest[SOURCES_HASH_BYTES];
    int written;
    if (!club_inbox_hooks_test_account_hash(club_inbox_hooks_test_account_id, digest)) return false;
    club_inbox_hooks_test_hex(digest, sizeof digest, club_inbox_hooks_test_account_hex);
    if (!club_inbox_test_ok("caller01", "inbox",
                            "\"action\":\"source_set\",\"source\":\"hooks\",\"enabled\":true")) return false;
    written = snprintf(club_inbox_hooks_test_args, sizeof club_inbox_hooks_test_args,
                       "\"action\":\"caller_add\",\"source\":\"hooks\",\"product\":1,\"account_hash\":\"%s\"",
                       club_inbox_hooks_test_account_hex);
    if (written <= 0 || (size_t)written >= sizeof club_inbox_hooks_test_args) return false;
    return club_inbox_test_ok("caller01", "inbox", club_inbox_hooks_test_args);
}

static size_t club_inbox_hooks_test_sign(const char *body, const char *secret, char *signature) {
    uint8_t tag[32];
    size_t secret_len = strlen(secret);
    size_t body_len = strlen(body);
    if (secret_len > sizeof club_inbox_hooks_test_sign_key ||
        body_len > sizeof club_inbox_hooks_test_sign_message) return 0;
    memcpy(club_inbox_hooks_test_sign_key, secret, secret_len);
    memcpy(club_inbox_hooks_test_sign_message, body, body_len);
    if (!hmac_sha256((hmac_bytes_t){club_inbox_hooks_test_sign_key, secret_len},
                     (hmac_bytes_t){club_inbox_hooks_test_sign_message, body_len}, tag)) return 0;
    club_inbox_hooks_test_hex(tag, sizeof tag, signature);
    return body_len;
}

static size_t club_inbox_hooks_test_post_request(const char *body, const char *secret,
                                                  unsigned char *out, size_t capacity) {
    size_t body_len = club_inbox_hooks_test_sign(body, secret, club_inbox_hooks_test_signature);
    mediakit_head spec;
    size_t head_len;
    int written;
    if (body_len == 0u) return 0;
    written = snprintf(club_inbox_hooks_test_length_text, sizeof club_inbox_hooks_test_length_text,
                       "%zu", body_len);
    if (written <= 0 || (size_t)written >= sizeof club_inbox_hooks_test_length_text) return 0;
    written = snprintf(club_inbox_hooks_test_signature_line, sizeof club_inbox_hooks_test_signature_line,
                       "X-Hub-Signature-256: sha256=%s\r\n", club_inbox_hooks_test_signature);
    if (written <= 0 || (size_t)written >= sizeof club_inbox_hooks_test_signature_line) return 0;
    spec = (mediakit_head){.method = "POST", .target = "/hooks/page", .type = "application/json",
                           .length = club_inbox_hooks_test_length_text,
                           .extra = club_inbox_hooks_test_signature_line};
    head_len = mediakit_build(&spec, out, capacity);
    if (head_len == 0u || head_len + body_len > capacity) return 0;
    memcpy(out + head_len, body, body_len);
    return head_len + body_len;
}

static size_t club_inbox_hooks_test_get_request(unsigned char *out, size_t capacity) {
    mediakit_head spec;
    int written = snprintf(club_inbox_hooks_test_target, sizeof club_inbox_hooks_test_target,
                           "/hooks/page?hub.mode=subscribe&hub.verify_token=%s&hub.challenge=challenge-abc-123",
                           club_inbox_test_page_token);
    if (written <= 0 || (size_t)written >= sizeof club_inbox_hooks_test_target) return 0;
    spec = (mediakit_head){.method = "GET", .target = club_inbox_hooks_test_target};
    return mediakit_build(&spec, out, capacity);
}

static porter_client *club_inbox_hooks_test_send(const unsigned char *request, size_t length) {
    porter_client *client;
    if (length == 0u || length > PORTER_HEAD_BYTES) return NULL;
    client = porter_connect(request, length);
    if (client == NULL) return NULL;
    for (uint32_t turn = 0; turn < 16u && !client->closed; turn++) {
        if (hostsim_turn(&club_sim_host) != HOSTSIM_RUNNING) return NULL;
    }
    if (!client->closed) return NULL;
    if (hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return NULL;
    return client;
}

static bool club_inbox_hooks_test_answer_has(const porter_client *client, const char *text) {
    size_t length = client == NULL ? 0u : client->out_len;
    const unsigned char *bytes = client == NULL ? NULL : porter_out(client);
    size_t needle_len = strlen(text);
    if (needle_len == 0u || length < needle_len) return false;
    for (size_t index = 0; index + needle_len <= length; index++) {
        if (memcmp(bytes + index, text, needle_len) == 0) return true;
    }
    return false;
}

static bool club_inbox_hooks_test_read_log(unsigned char *buffer, size_t capacity, size_t *length) {
    ports_kfs_t files = hostsim_files(&club_sim_host, HOSTSIM_PLACE_DATA);
    return files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){buffer, capacity}, length) == PORTS_KFS_OK;
}

static uint32_t club_inbox_hooks_test_blob_count(void) {
    ports_kfs_t files = hostsim_files(&club_sim_host, HOSTSIM_PLACE_BLOBS);
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, (core_str_t){NULL, 0},
            (ports_kfs_page_t){club_inbox_hooks_test_dirents, CLUB_INBOX_HOOKS_TEST_BLOBS_VISIBLE, &count, &more}) != PORTS_KFS_OK) {
        return UINT32_MAX;
    }
    return more ? CLUB_INBOX_HOOKS_TEST_BLOBS_VISIBLE : count;
}

static bool club_inbox_hooks_test_log_has(const unsigned char *bytes, size_t length, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || needle_len > length) return false;
    for (size_t index = 0; index + needle_len <= length; index++) {
        if (memcmp(bytes + index, needle, needle_len) == 0) return true;
    }
    return false;
}

static bool club_inbox_hooks_test_secrets_absent(const unsigned char *log, size_t length) {
    return !club_inbox_hooks_test_log_has(log, length, club_inbox_test_page_secret) &&
           !club_inbox_hooks_test_log_has(log, length, club_inbox_test_page_token) &&
           !club_inbox_hooks_test_log_has(log, length, club_inbox_test_instagram_secret) &&
           !club_inbox_hooks_test_log_has(log, length, club_inbox_test_instagram_token);
}

static void club_inbox_hooks_test_check_stored_answer(ctest_t *test, const porter_client *client) {
    CHECK(test, client != NULL);
    CHECK_EQ_U64(test, porter_status(client), 200u);
    CHECK(test, club_inbox_hooks_test_answer_has(client, "Content-Length: 0\r\n"));
}

static bool club_inbox_hooks_test_count_record(void *context, const rawfile_record *record) {
    club_inbox_hooks_test_tally *tally = context;
    if (record->system != CLUB_INBOX + 1u) return true;
    if (record->head.kind == MAIL_MESSAGE_RECEIVED) tally->messages++;
    if (record->head.kind == SOURCES_MESSAGE_READY) tally->ready++;
    if (record->head.kind == SOURCES_HOOKS_RECEIVED) tally->hooks++;
    return true;
}

static void club_inbox_hooks_test_t_without_flag_starts_unchanged_and_never_listens(ctest_t *test) {
    static const char *const expected[] = {
        "clubd: no alarms: the application has no plan for the watch",
        "serving http://127.0.0.1:8080/mcp, events replayed 0, torn bytes cut 0",
        "ready",
        "clubd: https: api.cloudflare.com: the path could not be filled (no secret); last secret asked: D1_ACCOUNT",
        "clubd: https: www.vivapayments.com: the authorization could not be filled (no secret); last secret asked: VIVA_MERCHANT_ID",
        "clubd: https: v5.icash.bg: the body could not be filled (no secret); last secret asked: ICASH_KEY"};
    CHECK(test, club_inbox_test_start());
    CHECK_EQ_U64(test, hostsim_line_count(&club_sim_host), sizeof expected / sizeof expected[0]);
    for (uint32_t index = 0; index < sizeof expected / sizeof expected[0]; index++) {
        const hostsim_line *line = hostsim_line_at(&club_sim_host, index);
        CHECK(test, line != NULL && strcmp(line->text, expected[index]) == 0);
    }
    CHECK_EQ_U64(test, hostsim_said(&club_sim_host, "serving hooks"), 0);
    CHECK(test, club_sim_host.world.hooks_listener == NULL);
    CHECK(test, club_sim_host.memory.hooks.server.config.host == NULL);
    CHECK(test, !club_sim_host.memory.hooks.listening);
    CHECK(test, club_sim_stopped());
}

static void club_inbox_hooks_test_t_signed_post_stores_one_message_without_secrets(ctest_t *test) {
    uint32_t blobs_before;
    porter_client *client;
    size_t log_len = 0;
    size_t request_len;
    memset(&club_inbox_hooks_test_tally_room, 0, sizeof club_inbox_hooks_test_tally_room);
    CHECK(test, club_inbox_test_start());
    CHECK(test, club_inbox_hooks_test_enable_through_owner());
    CHECK(test, club_sim_stopped());
    CHECK(test, club_inbox_test_restart_hooks());
    blobs_before = club_inbox_hooks_test_blob_count();
    request_len = club_inbox_hooks_test_post_request(club_inbox_hooks_test_comment_body,
                                                    club_inbox_test_page_secret, club_inbox_hooks_test_request,
                                                    sizeof club_inbox_hooks_test_request);
    CHECK(test, request_len > 0u);
    client = club_inbox_hooks_test_send(club_inbox_hooks_test_request, request_len);
    club_inbox_hooks_test_check_stored_answer(test, client);
    CHECK_EQ_U64(test, club_inbox_hooks_test_blob_count(), blobs_before + 1u);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_inbox_hooks_test_count_record,
                                       &club_inbox_hooks_test_tally_room), RAWFILE_OK);
    CHECK_EQ_U64(test, club_inbox_hooks_test_tally_room.messages, 1u);
    CHECK_EQ_U64(test, club_inbox_hooks_test_tally_room.ready, 1u);
    CHECK(test, club_inbox_hooks_test_read_log(club_inbox_hooks_test_log_before,
                                             sizeof club_inbox_hooks_test_log_before, &log_len));
    CHECK(test, club_inbox_hooks_test_secrets_absent(club_inbox_hooks_test_log_before, log_len));
}

static void club_inbox_hooks_test_t_bad_signature_is_forbidden_and_changes_nothing(ctest_t *test) {
    porter_client *client;
    size_t before_len = 0;
    size_t after_len = 0;
    size_t request_len;
    memset(&club_inbox_hooks_test_tally_room, 0, sizeof club_inbox_hooks_test_tally_room);
    CHECK(test, club_inbox_test_start_hooks());
    CHECK(test, club_inbox_hooks_test_read_log(club_inbox_hooks_test_log_before,
                                             sizeof club_inbox_hooks_test_log_before, &before_len));
    request_len = club_inbox_hooks_test_post_request(club_inbox_hooks_test_comment_body,
                                                    club_inbox_hooks_test_wrong_secret, club_inbox_hooks_test_request,
                                                    sizeof club_inbox_hooks_test_request);
    CHECK(test, request_len > 0u);
    client = club_inbox_hooks_test_send(club_inbox_hooks_test_request, request_len);
    CHECK(test, client != NULL);
    CHECK_EQ_U64(test, porter_status(client), 403u);
    CHECK(test, club_inbox_hooks_test_answer_has(client, "Forbidden\n"));
    CHECK(test, club_inbox_hooks_test_read_log(club_inbox_hooks_test_log_after,
                                             sizeof club_inbox_hooks_test_log_after, &after_len));
    CHECK_EQ_U64(test, after_len, before_len);
    CHECK(test, after_len == before_len &&
               memcmp(club_inbox_hooks_test_log_before, club_inbox_hooks_test_log_after, before_len) == 0);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_inbox_hooks_test_count_record,
                                       &club_inbox_hooks_test_tally_room), RAWFILE_OK);
    CHECK_EQ_U64(test, club_inbox_hooks_test_tally_room.messages, 0u);
    CHECK_EQ_U64(test, club_inbox_hooks_test_tally_room.ready, 0u);
}

static void club_inbox_hooks_test_t_handshake_answers_challenge_and_stores_nothing(ctest_t *test) {
    uint32_t blobs_before;
    porter_client *client;
    size_t before_len = 0;
    size_t after_len = 0;
    size_t request_len;
    memset(&club_inbox_hooks_test_tally_room, 0, sizeof club_inbox_hooks_test_tally_room);
    CHECK(test, club_inbox_test_start_hooks());
    CHECK(test, club_inbox_hooks_test_read_log(club_inbox_hooks_test_log_before,
                                             sizeof club_inbox_hooks_test_log_before, &before_len));
    blobs_before = club_inbox_hooks_test_blob_count();
    request_len = club_inbox_hooks_test_get_request(club_inbox_hooks_test_request,
                                                    sizeof club_inbox_hooks_test_request);
    CHECK(test, request_len > 0u);
    client = club_inbox_hooks_test_send(club_inbox_hooks_test_request, request_len);
    CHECK(test, client != NULL);
    CHECK_EQ_U64(test, porter_status(client), 200u);
    CHECK(test, club_inbox_hooks_test_answer_has(client, "challenge-abc-123"));
    CHECK(test, club_inbox_hooks_test_read_log(club_inbox_hooks_test_log_after,
                                             sizeof club_inbox_hooks_test_log_after, &after_len));
    CHECK_EQ_U64(test, club_inbox_hooks_test_blob_count(), blobs_before);
    CHECK_EQ_U64(test, after_len, before_len);
    CHECK(test, after_len == before_len &&
               memcmp(club_inbox_hooks_test_log_before, club_inbox_hooks_test_log_after, before_len) == 0);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_inbox_hooks_test_count_record,
                                       &club_inbox_hooks_test_tally_room), RAWFILE_OK);
    CHECK_EQ_U64(test, club_inbox_hooks_test_tally_room.messages, 0u);
    CHECK_EQ_U64(test, club_inbox_hooks_test_tally_room.ready, 0u);
}

CTEST_SUITE("club_inbox_hooks",
            {"without_flag_starts_unchanged_and_never_listens",
             club_inbox_hooks_test_t_without_flag_starts_unchanged_and_never_listens},
            {"signed_post_stores_one_message_without_secrets",
             club_inbox_hooks_test_t_signed_post_stores_one_message_without_secrets},
            {"bad_signature_is_forbidden_and_changes_nothing",
             club_inbox_hooks_test_t_bad_signature_is_forbidden_and_changes_nothing},
            {"handshake_answers_challenge_and_stores_nothing",
             club_inbox_hooks_test_t_handshake_answers_challenge_and_stores_nothing})
