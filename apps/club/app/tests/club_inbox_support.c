#include "apps/club/app/tests/club_inbox_support.h"

#include "lib/drv/mediaserve/tests/porter.h"

const char club_inbox_test_owner[] = "caller01@example.org";
const char club_inbox_test_creds_extra[] =
    "TELEGRAM_BOT_TOKEN=fake-inbox-token-001\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n";
const char club_inbox_test_chat_digits[] = "55000111222";
const char club_inbox_test_chat_preimage[] = "tg:chat:55000111222";
const char club_inbox_test_inbound[] = "inbox-secret-body-sentinel";
const char club_inbox_test_reply_text[] = "Approved inbox reply sentinel";
const char club_inbox_test_poll_path[] = "/botfake-inbox-token-001/getUpdates";
const char club_inbox_test_send_path[] = "/botfake-inbox-token-001/sendMessage";
const char club_inbox_test_poll_body[] =
    "{\"offset\":0,\"limit\":20,\"timeout\":0,\"allowed_updates\":[\"message\",\"channel_post\"]}";
const char club_inbox_test_send_body[] =
    "{\"chat_id\":\"55000111222\",\"text\":\"Approved inbox reply sentinel\"}";
const char club_inbox_test_poll_answer[] =
    "{\"ok\":true,\"result\":[{\"update_id\":101,\"message\":{\"message_id\":102,\"date\":1769940001,"
    "\"chat\":{\"id\":55000111222,\"type\":\"private\"},\"from\":{\"id\":55000111222},"
    "\"text\":\"inbox-secret-body-sentinel\"}}]}";
const char club_inbox_test_send_answer[] = "{\"ok\":true,\"result\":{\"message_id\":7001}}";
const char club_inbox_test_missing_thread[] = "00000000000000000000000000000001";
const char club_inbox_test_nonce[] = "22222222222222222222222222222222";
const char club_inbox_test_page_secret[] = "fixture-club-page-secret-01";
const char club_inbox_test_page_token[] = "fixture-club-page-token-01";
const char club_inbox_test_instagram_secret[] = "fixture-club-instagram-secret-01";
const char club_inbox_test_instagram_token[] = "fixture-club-instagram-token-01";

club_inbox_test_capture club_inbox_test_net;
club_inbox_test_snap club_inbox_test_snap_seven;
club_inbox_test_snap club_inbox_test_snap_full;
club_inbox_test_seven club_inbox_test_seven_env;
char club_inbox_test_text[CLUB_INBOX_TEST_TEXT_BYTES];
char club_inbox_test_reply[CLUB_INBOX_TEST_REPLY_BYTES];
char club_inbox_test_first_reply[CLUB_INBOX_TEST_REPLY_BYTES];
char club_inbox_test_args[512];
char club_inbox_test_thread[33];
char club_inbox_test_reply_id[33];
char club_inbox_test_reply_hash[65];
char club_inbox_test_chat_hash[65];

static hostsim_config club_inbox_test_given;
static _Alignas(16) unsigned char club_inbox_test_blobs[CLUB_INBOX_TEST_BLOBS_STORE];

static void club_inbox_test_copy(char *dest, size_t cap, core_str_t src) {
    size_t len = src.len < cap - 1u ? src.len : cap - 1u;
    if (len > 0u && src.ptr != NULL) memcpy(dest, src.ptr, len);
    if (cap > 0u) dest[len] = '\0';
}

static void club_inbox_test_hex(const uint8_t *bytes, uint32_t len, char *dest) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < len; index++) {
        dest[index * 2u] = digits[(bytes[index] >> 4u) & 0x0Fu];
        dest[index * 2u + 1u] = digits[bytes[index] & 0x0Fu];
    }
    dest[len * 2u] = '\0';
}

bool club_inbox_test_hash_text(const char *text, char *dest) {
    uint8_t digest[SHA256_BYTES];
    if (!sha256_of(text, strlen(text), digest)) return false;
    club_inbox_test_hex(digest, SHA256_BYTES, dest);
    return true;
}

static bool club_inbox_test_put_blob(const char *content) {
    char name[65];
    ports_kfs_t files = simfs_port(&club_sim_host.blob_fs);
    if (!club_inbox_test_hash_text(content, name)) return false;
    return files.ops->replace(files.ctx, (core_str_t){name, 64u}, content, strlen(content), 0600) == PORTS_KFS_OK;
}

static void club_inbox_test_record(club_inbox_test_seen *seen, const https_wire *wire) {
    seen->calls += 1u;
    seen->body_len = wire->body.len;
    club_inbox_test_copy(seen->path, sizeof seen->path, wire->path);
    club_inbox_test_copy(seen->method, sizeof seen->method, wire->method);
    club_inbox_test_copy(seen->type, sizeof seen->type, wire->content_type);
    club_inbox_test_copy(seen->body, sizeof seen->body, wire->body);
}

static https_outcome club_inbox_test_answer(const https_exchange *call, https_reply *reply, const char *body) {
    size_t len = strlen(body);
    if (len > call->capacity) return HTTPS_TOO_LARGE;
    if (len > 0u) memcpy(call->answer, body, len);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = len;
    return HTTPS_ANSWERED;
}

static https_outcome club_inbox_test_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_inbox_test_capture *capture = context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.telegram.org"))) {
        if (core_str_find(call->wire->path, core_str_from_cstr("getUpdates")) != CORE_NPOS) {
            club_inbox_test_record(&capture->poll, call->wire);
            return club_inbox_test_answer(call, reply, club_inbox_test_poll_answer);
        }
        if (core_str_find(call->wire->path, core_str_from_cstr("sendMessage")) != CORE_NPOS) {
            club_inbox_test_record(&capture->send, call->wire);
            return club_inbox_test_answer(call, reply, club_inbox_test_send_answer);
        }
        capture->other_calls += 1u;
        return HTTPS_UNREACHABLE;
    }
    if (core_str_eq(call->wire->host, core_str_from_cstr("mybusiness.googleapis.com"))) {
        capture->reviews_calls += 1u;
        return HTTPS_UNREACHABLE;
    }
    capture->outside_calls += 1u;
    return HTTPS_UNREACHABLE;
}

static bool club_inbox_test_write_creds(void) {
    static char issuer[128];
    static char audience[128];
    static char reader[128];
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    club_inbox_test_copy(issuer, sizeof issuer, hostsim_setting("issuer"));
    club_inbox_test_copy(audience, sizeof audience, hostsim_setting("audience"));
    club_inbox_test_copy(reader, sizeof reader, hostsim_setting("reader_client_id"));
    int written = snprintf(club_inbox_test_text, sizeof club_inbox_test_text,
                           "ACCESS_ISSUER=%s\nACCESS_AUDIENCE=%s\nACCESS_READER_CLIENT_ID=%s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s"
                           "PAGE_SECRET=%s\nPAGE_TOKEN=%s\nINSTAGRAM_SECRET=%s\nINSTAGRAM_TOKEN=%s\n",
                           issuer, audience, reader, club_inbox_test_owner, club_inbox_test_creds_extra,
                           club_inbox_test_page_secret, club_inbox_test_page_token,
                           club_inbox_test_instagram_secret, club_inbox_test_instagram_token);
    if (written <= 0 || (size_t)written >= sizeof club_inbox_test_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), club_inbox_test_text,
                              (size_t)written, 0600) == PORTS_KFS_OK;
}

static bool club_inbox_test_seed_files(void) {
    return club_inbox_test_write_creds() && club_inbox_test_put_blob(club_inbox_test_chat_digits) &&
           club_inbox_test_put_blob(club_inbox_test_reply_text);
}

static bool club_inbox_test_prepare(const root_config *root) {
    uint64_t mark = hostsim_push_mark(root);
    uint64_t blob_bytes64 = mark + 16777216u;
    uint32_t blob_bytes = 0;
    if (mark == 0u || blob_bytes64 > UINT32_MAX) return false;
    memcpy(&blob_bytes, &blob_bytes64, sizeof blob_bytes);
    club_inbox_test_given = (hostsim_config){.root = root, .serve = club_inbox_test_serve,
        .serve_context = &club_inbox_test_net,
        .blobs = {club_inbox_test_blobs, sizeof club_inbox_test_blobs, blob_bytes}};
    size_t blob_need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    if (blob_need == 0u || blob_need > sizeof club_inbox_test_blobs) return false;
    memset(&club_inbox_test_net, 0, sizeof club_inbox_test_net);
    if (!club_disk_ready(&club_inbox_test_given) || !hostsim_init(&club_sim_host, &club_inbox_test_given)) return false;
    if (!club_inbox_test_seed_files()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u;
}

static bool club_inbox_test_add_hooks_flag(void) {
    static const char option[] = "--hooks-port";
    static const char port[] = "18090";
    if (club_sim_host.words.count != 8) return false;
    memcpy(club_sim_host.word_bytes[8], option, sizeof option);
    memcpy(club_sim_host.word_bytes[9], port, sizeof port);
    club_sim_host.word_list[8] = club_sim_host.word_bytes[8];
    club_sim_host.word_list[9] = club_sim_host.word_bytes[9];
    club_sim_host.words.count = 10;
    return true;
}

static plis_t club_inbox_test_hooks_listener;

bool club_inbox_test_restart_hooks(void) {
    if (!club_inbox_test_add_hooks_flag()) return false;
    porter_net_reset();
    if (!plis_init(&club_inbox_test_hooks_listener, porter_net(), NULL)) return false;
    club_sim_host.world.hooks_listener = &club_inbox_test_hooks_listener;
    return club_sim_again();
}

bool club_inbox_test_start_hooks(void) {
    return club_inbox_test_prepare(club_sim_root(0)) && club_inbox_test_restart_hooks();
}

bool club_inbox_test_start_with(const root_config *root) {
    return club_inbox_test_prepare(root) && club_sim_again();
}

bool club_inbox_test_start(void) {
    return club_inbox_test_start_with(club_sim_root(0));
}

bool club_inbox_test_run_for(uint64_t millis) {
    return hostsim_run_for(&club_sim_host, millis) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_inbox_test_call_tool(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    int written = snprintf(club_inbox_test_text, sizeof club_inbox_test_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    club_inbox_test_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_inbox_test_text) return;
    request.body = (core_str_t){club_inbox_test_text, (size_t)written};
    club_sim_host.client_count = 0;
    uint32_t client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_inbox_test_reply - 1u ? answer.len : sizeof club_inbox_test_reply - 1u;
    if (copy > 0u) memcpy(club_inbox_test_reply, answer.ptr + answer.len - copy, copy);
    club_inbox_test_reply[copy] = '\0';
}

bool club_inbox_test_ok(const char *token_name, const char *tool, const char *arguments) {
    club_inbox_test_call_tool(token_name, tool, arguments);
    return club_inbox_test_reply[0] != '\0' && strstr(club_inbox_test_reply, "\"isError\":true") == NULL &&
           strstr(club_inbox_test_reply, "\"isError\": true") == NULL;
}

bool club_inbox_test_refused(const char *token_name, const char *tool, const char *arguments) {
    club_inbox_test_call_tool(token_name, tool, arguments);
    return strstr(club_inbox_test_reply, "\"isError\":true") != NULL ||
           strstr(club_inbox_test_reply, "\"isError\": true") != NULL;
}

static bool club_inbox_test_hex_byte(char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

bool club_inbox_test_after_hex(const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(club_inbox_test_reply, marker);
    if (found == NULL) return false;
    found += strlen(marker);
    while (*found != '\0' && !club_inbox_test_hex_byte(*found)) {
        if (found[0] == '\\' && found[1] == 'u') found += 6;
        else if (found[0] == '\\') found += 2;
        else found++;
    }
    for (uint32_t index = 0; index < digits; index++) {
        if (!club_inbox_test_hex_byte(found[index])) return false;
        dest[index] = found[index];
    }
    dest[digits] = '\0';
    return true;
}
