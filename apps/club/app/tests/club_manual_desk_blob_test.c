#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum {
    CLUB_MDB_TEXT_BYTES = 2048,
    CLUB_MDB_BODY_BYTES = 8192,
    CLUB_MDB_HOUR_S = 3600,
    CLUB_MDB_TEN_MIN_MS = 600000,
    CLUB_MDB_SYNC_MS = 30000,
    CLUB_MDB_BLOBS_STORE = 201326592
};

typedef struct club_mdb_capture {
    uint32_t d1_event_calls;
    const char *d1_status;
    const char *d1_name;
    char d1_id[40];
} club_mdb_capture;

static const char club_mdb_owner[] = "caller01@example.org";
static const char club_mdb_d1_empty[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
    "\"errors\":[],\"messages\":[],\"success\":true}";
static const char club_mdb_creds_extra[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n";

static club_mdb_capture club_mdb_net;
static char club_mdb_text[CLUB_MDB_TEXT_BYTES];
static char club_mdb_reply[CLUB_MDB_BODY_BYTES];
static char club_mdb_d1_buf[CLUB_MDB_TEXT_BYTES];
static char club_mdb_args[512];
static _Alignas(16) unsigned char club_mdb_blobs[CLUB_MDB_BLOBS_STORE];

static https_outcome club_mdb_answer_d1(const https_exchange *call, https_reply *reply,
                                        club_mdb_capture *capture) {
    int written;
    reply->exchanged = 1u;
    reply->status = 200u;
    if (capture->d1_status == NULL ||
        core_str_find(call->wire->body, core_str_from_cstr("FROM event)")) == CORE_NPOS) {
        if (sizeof club_mdb_d1_empty - 1u > call->capacity) return HTTPS_TOO_LARGE;
        memcpy(call->answer, club_mdb_d1_empty, sizeof club_mdb_d1_empty - 1u);
        reply->body_len = sizeof club_mdb_d1_empty - 1u;
        return HTTPS_ANSWERED;
    }
    capture->d1_event_calls++;
    written = snprintf(club_mdb_d1_buf, sizeof club_mdb_d1_buf,
                       "{\"result\":[{\"results\":["
                       "{\"id\":\"%s\",\"starts\":\"2027-01-16T19:30:00+00:00\","
                       "\"ends\":\"2027-01-17T01:30:00+00:00\","
                       "\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                       "\"status\":\"%s\",\"name\":\"%s\",\"series\":null,\"extra\":null,"
                       "\"sold_out\":0,\"kind\":\"concert\"}],\"success\":true,\"meta\":{\"changes\":0}}],"
                       "\"errors\":[],\"messages\":[],\"success\":true}",
                       capture->d1_id, capture->d1_status, capture->d1_name);
    if (written <= 0 || (size_t)written > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_mdb_d1_buf, (size_t)written);
    reply->body_len = (size_t)written;
    return HTTPS_ANSWERED;
}

static https_outcome club_mdb_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_mdb_capture *capture = context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return club_mdb_answer_d1(call, reply, capture);
    }
    return HTTPS_UNREACHABLE;
}

static const char club_mdb_desk_client_id[] = "5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access";

static bool club_mdb_write_creds(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_mdb_text, sizeof club_mdb_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_DESK_CLIENT_ID=%s\nACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_mdb_desk_client_id, club_mdb_owner, club_mdb_creds_extra);
    if (written <= 0 || (size_t)written >= sizeof club_mdb_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"),
                              club_mdb_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static const hostsim_serve_ops club_mdb_serve_ops = {.serve = club_mdb_serve};

static bool club_mdb_start(void) {
    const root_config *root = club_sim_root(0);
    uint64_t mark = hostsim_push_mark(root);
    uint32_t blob_bytes = (uint32_t)mark + 16777216u;
    size_t blob_need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    hostsim_config given = {.root = root, .serve = &club_mdb_serve_ops, .serve_context = &club_mdb_net,
                            .blobs = {club_mdb_blobs, sizeof club_mdb_blobs, blob_bytes}};
    if (mark == 0u || blob_need == 0u || blob_need > sizeof club_mdb_blobs) return false;
    memset(&club_mdb_net, 0, sizeof club_mdb_net);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_mdb_write_creds()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static void club_mdb_call_as(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    uint32_t client;
    int written = snprintf(club_mdb_text, sizeof club_mdb_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    club_mdb_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_mdb_text) return;
    request.body = (core_str_t){club_mdb_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_mdb_reply - 1u ? answer.len : sizeof club_mdb_reply - 1u;
    if (copy > 0u) memcpy(club_mdb_reply, answer.ptr + answer.len - copy, copy);
    club_mdb_reply[copy] = '\0';
}

static bool club_mdb_ok(const char *token_name, const char *tool, const char *arguments) {
    club_mdb_call_as(token_name, tool, arguments);
    return club_sim_served(core_str_from_cstr(club_mdb_reply));
}

static bool club_mdb_refused(const char *token_name, const char *tool, const char *arguments) {
    club_mdb_call_as(token_name, tool, arguments);
    return strstr(club_mdb_reply, "\"isError\":true") != NULL ||
           strstr(club_mdb_reply, "\"isError\": true") != NULL;
}

static bool club_mdb_hex_char(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

static bool club_mdb_extract_hex_from(const char *start, const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(start, marker);
    if (found == NULL) return false;
    found += strlen(marker);
    for (uint32_t idx = 0; idx < digits; idx++) {
        if (!club_mdb_hex_char((unsigned char)found[idx])) return false;
        dest[idx] = found[idx];
    }
    dest[digits] = '\0';
    return true;
}

static bool club_mdb_extract_u64(const char *marker, uint64_t *out) {
    const char *found = strstr(club_mdb_reply, marker);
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

static void club_mdb_setup_channels(ctest_t *test) {
    CHECK(test, club_mdb_ok("caller01", "people", "\"action\":\"add\",\"name\":\"guest\",\"email\":\"caller02@example.org\""));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"channel_set\",\"channel\":2,\"mode\":2,\"enabled\":true,\"lang_count\":1,\"name\":\"board_manual\""));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"channel_desc_set\",\"channel\":2,\"mode\":2,\"outcome_class\":3,\"service\":0,"
                            "\"enabled\":true,\"text_max_chars\":2200,\"image_rule\":0,\"langs\":[\"en\"],\"name\":\"board_manual\""));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"route_set\",\"route_id\":1,\"channel\":2,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\""));
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"editors_set\",\"person\":1,\"role\":2"));
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true"));
}

static void club_mdb_setup_desk(ctest_t *test) {
    CHECK(test, club_mdb_ok("caller01", "people", "\"action\":\"add\",\"name\":\"desk\",\"email\":\"invoice-reader@service.invalid\""));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"channel_set\",\"channel\":3,\"mode\":3,\"enabled\":true,\"lang_count\":1,\"name\":\"site_desk\""));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"channel_desc_set\",\"channel\":3,\"mode\":3,\"outcome_class\":3,\"service\":0,"
                            "\"enabled\":true,\"text_max_chars\":2200,\"image_rule\":0,\"langs\":[\"en\"],\"name\":\"site_desk\""));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"route_set\",\"route_id\":2,\"channel\":3,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\""));
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"desk_caller_set\",\"person\":3,\"enabled\":true"));
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"desk_site_set\",\"channel\":3,\"site_id\":10,\"flags\":1"));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"playbook_set\",\"channel\":3,\"name\":\"site_pb\","
                            "\"playbook_hash\":\"abababababababababababababababababababababababababababababababab\""));
}

static bool club_mdb_publish_event(void) {
    (void)snprintf(club_mdb_net.d1_id, sizeof club_mdb_net.d1_id, "e2000000-0000-0000-0000-000000000009");
    club_mdb_net.d1_status = "published";
    club_mdb_net.d1_name = "Manual and desk concert";
    if (!club_mdb_ok("caller01", "sync", "\"action\":\"run\"")) return false;
    return hostsim_run_for(&club_sim_host, CLUB_MDB_SYNC_MS) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_mdb_approve_one(ctest_t *test, const char *hex_post, int64_t due_utc) {
    static char hex_hash[65];
    (void)snprintf(club_mdb_args, sizeof club_mdb_args, "\"action\":\"show\",\"post_id\":\"%s\"", hex_post);
    CHECK(test, club_mdb_ok("caller01", "posting", club_mdb_args));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "content_hash: ", hex_hash, 64u));
    (void)snprintf(club_mdb_args, sizeof club_mdb_args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", hex_post, hex_hash);
    CHECK(test, club_mdb_ok("caller01", "posting", club_mdb_args));
    (void)snprintf(club_mdb_args, sizeof club_mdb_args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld", hex_post, (long long)due_utc);
    CHECK(test, club_mdb_ok("caller01", "posting", club_mdb_args));
}

static void club_mdb_approve_all_waiting(ctest_t *test) {
    static char first_post[33];
    static char second_post[33];
    const char *after_first;
    int64_t due_utc = (int64_t)hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_MDB_HOUR_S;
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "post ", first_post, 32u));
    after_first = strstr(club_mdb_reply, first_post);
    CHECK(test, after_first != NULL);
    CHECK(test, club_mdb_extract_hex_from(after_first + 32u, "post ", second_post, 32u));
    club_mdb_approve_one(test, first_post, due_utc);
    club_mdb_approve_one(test, second_post, due_utc);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_MDB_HOUR_S * 1000u + CLUB_MDB_TEN_MIN_MS), HOSTSIM_RUNNING);
}

static void club_mdb_check_manual_read(ctest_t *test, char pub_hex[33]) {
    CHECK(test, club_mdb_refused("caller02", "posting", "\"action\":\"manual_list\""));
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"manual_list\""));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "\\\"pub_id\\\":\\\"", pub_hex, 32u));
    CHECK(test, strstr(club_mdb_reply, "Manual and desk concert") == NULL);
    (void)snprintf(club_mdb_args, sizeof club_mdb_args, "\"action\":\"manual_pack\",\"pub_id\":\"%s\"", pub_hex);
    CHECK(test, club_mdb_refused("caller02", "posting", club_mdb_args));
    CHECK(test, club_mdb_ok("caller01", "posting", club_mdb_args));
    CHECK(test, strstr(club_mdb_reply, "text_hash") != NULL);
    CHECK(test, strstr(club_mdb_reply, "text:") != NULL);
    CHECK(test, strstr(club_mdb_reply, "Manual and desk concert") != NULL);
}

static void club_mdb_check_manual_flow(ctest_t *test) {
    static char pub_hex[33];
    club_mdb_check_manual_read(test, pub_hex);
    (void)snprintf(club_mdb_args, sizeof club_mdb_args,
                   "\"action\":\"manual_posted\",\"pub_id\":\"%s\",\"url\":\"https://board.example/posts/77\"",
                   pub_hex);
    CHECK(test, club_mdb_refused("caller02", "posting", club_mdb_args));
    CHECK(test, club_mdb_ok("caller01", "posting", club_mdb_args));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"where\",\"event_id\":\"e2000000000000000000000000000009\""));
    CHECK(test, strstr(club_mdb_reply, "state=live") != NULL);
    CHECK(test, strstr(club_mdb_reply, "https://board.example/posts/77") != NULL);
}

static void club_mdb_format_hex(const uint8_t *bytes, size_t len, char *out) {
    for (size_t idx = 0; idx < len; idx++) {
        (void)snprintf(out + idx * 2u, 3u, "%02x", (unsigned)bytes[idx]);
    }
}

static char club_mdb_unwrapped[CLUB_MDB_BODY_BYTES];

typedef struct club_mdb_cursor { const char *src; size_t pos; size_t len; } club_mdb_cursor;
typedef struct club_mdb_out { char *buf; size_t used; } club_mdb_out;

static bool club_mdb_decode_escape(club_mdb_cursor *cur, club_mdb_out *dst) {
    char esc;
    if (cur->pos >= cur->len) return false;
    esc = cur->src[cur->pos];
    cur->pos += 1u;
    if (esc == '"' || esc == '\\' || esc == '/') dst->buf[dst->used] = esc;
    else if (esc == 'n') dst->buf[dst->used] = '\n';
    else if (esc == 't') dst->buf[dst->used] = '\t';
    else if (esc == 'r') dst->buf[dst->used] = '\r';
    else if (esc == 'b') dst->buf[dst->used] = '\b';
    else if (esc == 'f') dst->buf[dst->used] = '\f';
    else return false;
    dst->used += 1u;
    return true;
}

static bool club_mdb_read_json_str(club_mdb_cursor *cur, char *out, size_t *out_len) {
    club_mdb_out dst = {.buf = out, .used = 0u};
    if (cur->pos >= cur->len || cur->src[cur->pos] != '"') return false;
    cur->pos += 1u;
    while (cur->pos < cur->len && cur->src[cur->pos] != '"') {
        if (dst.used + 1u >= CLUB_MDB_BODY_BYTES) return false;
        if (cur->src[cur->pos] == '\\') {
            cur->pos += 1u;
            if (!club_mdb_decode_escape(cur, &dst)) return false;
            continue;
        }
        dst.buf[dst.used] = cur->src[cur->pos];
        dst.used += 1u;
        cur->pos += 1u;
    }
    if (cur->pos >= cur->len || cur->src[cur->pos] != '"') return false;
    cur->pos += 1u;
    dst.buf[dst.used] = '\0';
    *out_len = dst.used;
    return true;
}

static uint32_t club_mdb_field_bit(const char *name, size_t len) {
    static const char *const names[9] = {
        "title", "short_text", "body_text", "event_date", "event_time",
        "lineup", "dress_code", "ticket_note", "event_url"};
    for (uint32_t idx = 0u; idx < 9u; idx++) {
        if (strlen(names[idx]) == len && memcmp(names[idx], name, len) == 0) return UINT32_C(1) << idx;
    }
    return 0u;
}

static bool club_mdb_all_typeable(const char *text, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, text + idx, 1u);
        if (byte == '\n' || byte == '\t') continue;
        if (byte < 0x20u || byte > 0x7Eu) return false;
    }
    return true;
}

static bool club_mdb_read_pair(club_mdb_cursor *cur, uint32_t *seen) {
    static char key_buf[64];
    static char val_buf[CLUB_MDB_BODY_BYTES];
    size_t klen = 0u;
    size_t vlen = 0u;
    uint32_t bit;
    if (*seen != 0u) {
        if (cur->src[cur->pos] != ',') return false;
        cur->pos += 1u;
    }
    if (!club_mdb_read_json_str(cur, key_buf, &klen)) return false;
    bit = club_mdb_field_bit(key_buf, klen);
    if (bit == 0u || (*seen & bit) != 0u || cur->pos >= cur->len || cur->src[cur->pos] != ':') return false;
    cur->pos += 1u;
    if (!club_mdb_read_json_str(cur, val_buf, &vlen) || !club_mdb_all_typeable(val_buf, vlen)) return false;
    *seen |= bit;
    return true;
}

static bool club_mdb_valid_desk_object(const char *doc, size_t len) {
    club_mdb_cursor cur = {.src = doc, .pos = 1u, .len = len};
    uint32_t seen = 0u;
    if (len == 0u || len > 8192u || doc[0] != '{') return false;
    while (cur.pos < cur.len && cur.src[cur.pos] != '}') {
        if (!club_mdb_read_pair(&cur, &seen)) return false;
    }
    return cur.pos + 1u == cur.len && cur.src[cur.pos] == '}';
}

static bool club_mdb_unwrap_mcp_text(const char *envelope, char *out, size_t *out_len) {
    const char *found = strstr(envelope, "\"text\":\"");
    club_mdb_cursor cur;
    if (found == NULL) return false;
    cur = (club_mdb_cursor){.src = found + 7u, .pos = 0u, .len = strlen(found + 7u)};
    return club_mdb_read_json_str(&cur, out, out_len);
}

static void club_mdb_check_wrong_hash_refused(ctest_t *test, const char *job_hex, uint64_t lease_seq) {
    static char other_hex[65];
    uint8_t other_digest[32];
    CHECK(test, sha256_of("not the job text", 16u, other_digest));
    club_mdb_format_hex(other_digest, 32u, other_hex);
    (void)snprintf(club_mdb_args, sizeof club_mdb_args,
                   "\"action\":\"desk_blob\",\"job_id\":\"%s\",\"lease_seq\":%llu,\"hash\":\"%s\"",
                   job_hex, (unsigned long long)lease_seq, other_hex);
    CHECK(test, club_mdb_refused("service_other", "posting", club_mdb_args));
    CHECK(test, strstr(club_mdb_reply, "not_found") != NULL);
}

static void club_mdb_check_desk_object_matches(ctest_t *test, const char *expected, size_t expected_len) {
    static char job_hex[33], text_hash[65], actual_hex[65];
    uint8_t actual_digest[32];
    uint64_t lease_seq = 0u, text_bytes = 0u;
    size_t unwrapped_len = 0u;
    CHECK(test, club_mdb_ok("service_other", "posting", "\"action\":\"desk_claim\""));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "\\\"job_id\\\":\\\"", job_hex, 32u));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "\\\"text_hash\\\":\\\"", text_hash, 64u));
    CHECK(test, club_mdb_extract_u64("\\\"lease_seq\\\":", &lease_seq));
    CHECK(test, club_mdb_extract_u64("\\\"text_bytes\\\":", &text_bytes));
    (void)snprintf(club_mdb_args, sizeof club_mdb_args,
                   "\"action\":\"desk_blob\",\"job_id\":\"%s\",\"lease_seq\":%llu,\"hash\":\"%s\"",
                   job_hex, (unsigned long long)lease_seq, text_hash);
    CHECK(test, club_mdb_ok("service_other", "posting", club_mdb_args));
    CHECK(test, club_mdb_unwrap_mcp_text(club_mdb_reply, club_mdb_unwrapped, &unwrapped_len));
    CHECK_EQ_U64(test, unwrapped_len, text_bytes);
    CHECK_EQ_MEM(test, club_mdb_unwrapped, unwrapped_len, expected, expected_len);
    CHECK(test, club_mdb_valid_desk_object(club_mdb_unwrapped, unwrapped_len));
    CHECK(test, sha256_of(club_mdb_unwrapped, unwrapped_len, actual_digest));
    club_mdb_format_hex(actual_digest, 32u, actual_hex);
    CHECK_EQ_STR(test, actual_hex, text_hash);
}

static void club_mdb_check_desk_blob_flow(ctest_t *test) {
    static const char expected[] =
        "{\"title\":\"Manual and desk concert\",\"body_text\":\"Manual and desk concert\","
        "\"event_date\":\"2027-01-16\",\"event_time\":\"19:30-01:30\"}";
    static char job_hex[33];
    uint64_t lease_seq = 0u;
    club_mdb_check_desk_object_matches(test, expected, sizeof expected - 1u);
    CHECK(test, club_mdb_ok("service_other", "posting", "\"action\":\"desk_claim\""));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "\\\"job_id\\\":\\\"", job_hex, 32u));
    CHECK(test, club_mdb_extract_u64("\\\"lease_seq\\\":", &lease_seq));
    club_mdb_check_wrong_hash_refused(test, job_hex, lease_seq);
}

static void club_mdb_t_manual_and_desk_blob_through_endpoint(ctest_t *test) {
    CHECK(test, club_mdb_start());
    club_mdb_setup_channels(test);
    club_mdb_setup_desk(test);
    CHECK(test, club_mdb_publish_event());
    club_mdb_approve_all_waiting(test);
    club_mdb_check_manual_flow(test);
    club_mdb_check_desk_blob_flow(test);
    CHECK(test, club_sim_stopped());
}

static void club_mdb_open_one_manual_pack(ctest_t *test, char pub_hex[33]) {
    static char post_hex[33];
    int64_t due_utc = (int64_t)hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_MDB_HOUR_S;
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "post ", post_hex, 32u));
    club_mdb_approve_one(test, post_hex, due_utc);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_MDB_HOUR_S * 1000u + CLUB_MDB_TEN_MIN_MS), HOSTSIM_RUNNING);
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"manual_list\""));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "\\\"pub_id\\\":\\\"", pub_hex, 32u));
}

static void club_mdb_t_manual_skip_through_endpoint(ctest_t *test) {
    static char pub_hex[33];
    CHECK(test, club_mdb_start());
    club_mdb_setup_channels(test);
    CHECK(test, club_mdb_publish_event());
    club_mdb_open_one_manual_pack(test, pub_hex);
    (void)snprintf(club_mdb_args, sizeof club_mdb_args,
                   "\"action\":\"manual_skip\",\"pub_id\":\"%s\",\"close_reason\":2", pub_hex);
    CHECK(test, club_mdb_refused("caller02", "posting", club_mdb_args));
    CHECK(test, club_mdb_ok("caller01", "posting", club_mdb_args));
    CHECK(test, club_mdb_ok("caller01", "posting",
                            "\"action\":\"where\",\"event_id\":\"e2000000000000000000000000000009\""));
    CHECK(test, strstr(club_mdb_reply, "state=failed") != NULL);
    CHECK(test, club_sim_stopped());
}

static void club_mdb_setup_untypeable(ctest_t *test) {
    CHECK(test, club_mdb_start());
    club_mdb_setup_desk(test);
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"desk_caller_set\",\"person\":2,\"enabled\":true"));
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"editors_set\",\"person\":1,\"role\":2"));
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true"));
    (void)snprintf(club_mdb_net.d1_id, sizeof club_mdb_net.d1_id, "e2000000-0000-0000-0000-00000000000a");
    club_mdb_net.d1_status = "published";
    club_mdb_net.d1_name = "Cafe \\u202e\\u2066";
    CHECK(test, club_mdb_ok("caller01", "sync", "\"action\":\"run\""));
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_MDB_SYNC_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_settle(&club_sim_host), HOSTSIM_RUNNING);
}

static void club_mdb_t_untypeable_desk_post_refused(ctest_t *test) {
    static const char expected[] = "{\"title\":\"Cafe Show\",\"body_text\":\"Cafe Show\","
                                   "\"event_date\":\"2027-01-16\",\"event_time\":\"19:30-01:30\"}";
    static char post_hex[33], hex_hash[65];
    int64_t due_utc;
    club_mdb_setup_untypeable(test);
    due_utc = (int64_t)hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_MDB_HOUR_S;
    CHECK(test, club_mdb_ok("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "post ", post_hex, 32u));
    (void)snprintf(club_mdb_args, sizeof club_mdb_args, "\"action\":\"show\",\"post_id\":\"%s\"", post_hex);
    CHECK(test, club_mdb_ok("caller01", "posting", club_mdb_args));
    CHECK(test, club_mdb_extract_hex_from(club_mdb_reply, "content_hash: ", hex_hash, 64u));
    (void)snprintf(club_mdb_args, sizeof club_mdb_args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", post_hex, hex_hash);
    CHECK(test, club_mdb_refused("caller01", "posting", club_mdb_args));
    CHECK(test, strstr(club_mdb_reply, "Refused: desk cannot type this post (4 characters, first field title).") != NULL);
    CHECK(test, strstr(club_mdb_reply, "Cafe") == NULL);
    club_mdb_net.d1_name = "Cafe Show";
    CHECK(test, club_mdb_ok("caller01", "sync", "\"action\":\"run\""));
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_MDB_SYNC_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_settle(&club_sim_host), HOSTSIM_RUNNING);
    club_mdb_approve_one(test, post_hex, due_utc);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_MDB_HOUR_S * 1000u + CLUB_MDB_TEN_MIN_MS), HOSTSIM_RUNNING);
    club_mdb_check_desk_object_matches(test, expected, sizeof expected - 1u);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_manual_desk_blob",
            {"manual_and_desk_blob_through_endpoint", club_mdb_t_manual_and_desk_blob_through_endpoint},
            {"manual_skip_through_endpoint", club_mdb_t_manual_skip_through_endpoint},
            {"untypeable_desk_post_refused", club_mdb_t_untypeable_desk_post_refused})
