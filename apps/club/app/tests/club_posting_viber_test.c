#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_sheet_kit.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    CLUB_VIBER_TEXT_BYTES = 4096,
    CLUB_VIBER_BODY_BYTES = 8192,
    CLUB_VIBER_CALLS_MAX = 4,
    CLUB_VIBER_HOUR_S = 3600,
    CLUB_VIBER_TEN_MIN_MS = 600000,
    CLUB_VIBER_SYNC_MS = 30000,
    CLUB_VIBER_BLOBS_STORE = 201326592
};

typedef struct club_viber_capture {
    uint32_t posting_calls;
    uint32_t other_calls;
    uint32_t d1_event_calls;
    uint32_t body_len;
    uint32_t viber_token_len;
    const char *d1_status;
    const char *d1_name;
    char d1_id[40];
    char body[CLUB_VIBER_BODY_BYTES];
    char viber_token[128];
} club_viber_capture;

static const char club_viber_owner[] = "caller01@example.org";
static const char club_viber_token[] = "fake-viber-token-001";
static const char club_viber_d1_empty[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
    "\"errors\":[],\"messages\":[],\"success\":true}";
static const char club_viber_ok[] =
    "{\"status\":0,\"status_message\":\"ok\",\"message_token\":5741311803571721087}";
static const char club_viber_creds_extra[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n"
    "VIBER_AUTH_TOKEN=fake-viber-token-001\nVIBER_AUTH_TOKEN_HOSTS=chatapi.viber.com\n";

static club_viber_capture club_viber_net;
static char club_viber_text[CLUB_VIBER_TEXT_BYTES];
static char club_viber_reply[CLUB_VIBER_BODY_BYTES];
static char club_viber_d1_buf[CLUB_VIBER_TEXT_BYTES];
static _Alignas(16) unsigned char club_viber_blobs[CLUB_VIBER_BLOBS_STORE];
static _Alignas(8) unsigned char club_viber_buf[4096];

static https_outcome club_viber_answer_d1(const https_exchange *call, https_reply *reply,
                                          club_viber_capture *capture) {
    int written;
    reply->exchanged = 1u;
    reply->status = 200u;
    if (capture->d1_status == NULL ||
        core_str_find(call->wire->body, core_str_from_cstr("FROM event)")) == CORE_NPOS) {
        if (sizeof club_viber_d1_empty - 1u > call->capacity) return HTTPS_TOO_LARGE;
        memcpy(call->answer, club_viber_d1_empty, sizeof club_viber_d1_empty - 1u);
        reply->body_len = sizeof club_viber_d1_empty - 1u;
        return HTTPS_ANSWERED;
    }
    capture->d1_event_calls++;
    written = snprintf(club_viber_d1_buf, sizeof club_viber_d1_buf,
                       "{\"result\":[{\"results\":["
                       "{\"id\":\"%s\",\"starts\":\"2027-01-16T19:30:00+00:00\","
                       "\"ends\":\"2027-01-17T01:30:00+00:00\","
                       "\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                       "\"status\":\"%s\",\"name\":\"%s\",\"series\":null,\"extra\":null,"
                       "\"sold_out\":0,\"kind\":\"concert\"}],\"success\":true,\"meta\":{\"changes\":0}}],"
                       "\"errors\":[],\"messages\":[],\"success\":true}",
                       capture->d1_id, capture->d1_status, capture->d1_name);
    if (written <= 0 || (size_t)written > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_viber_d1_buf, (size_t)written);
    reply->body_len = (size_t)written;
    return HTTPS_ANSWERED;
}

static void club_viber_save_header(club_viber_capture *capture, const https_wire *wire) {
    for (uint32_t index = 0; index < wire->header_count && index < HTTPS_HEADERS; index++) {
        if (!core_str_eq(wire->header_names[index], core_str_from_cstr("X-Viber-Auth-Token"))) continue;
        capture->viber_token_len = wire->header_values[index].len < sizeof capture->viber_token - 1u
                                       ? (uint32_t)wire->header_values[index].len : 127u;
        if (capture->viber_token_len > 0u) {
            memcpy(capture->viber_token, wire->header_values[index].ptr, capture->viber_token_len);
        }
        capture->viber_token[capture->viber_token_len] = '\0';
    }
}

static https_outcome club_viber_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_viber_capture *capture = context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return club_viber_answer_d1(call, reply, capture);
    }
    if (!core_str_eq(call->wire->host, core_str_from_cstr("chatapi.viber.com"))) {
        capture->other_calls++;
        return HTTPS_UNREACHABLE;
    }
    capture->posting_calls++;
    club_viber_save_header(capture, call->wire);
    capture->body_len = call->wire->body.len < CLUB_VIBER_BODY_BYTES - 1u
                            ? (uint32_t)call->wire->body.len : CLUB_VIBER_BODY_BYTES - 1u;
    if (capture->body_len > 0u) memcpy(capture->body, call->wire->body.ptr, capture->body_len);
    capture->body[capture->body_len] = '\0';
    reply->exchanged = 1u;
    reply->status = 200u;
    if (sizeof club_viber_ok - 1u > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_viber_ok, sizeof club_viber_ok - 1u);
    reply->body_len = sizeof club_viber_ok - 1u;
    return HTTPS_ANSWERED;
}

static bool club_viber_write_creds(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_viber_text, sizeof club_viber_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_viber_owner, club_viber_creds_extra);
    if (written <= 0 || (size_t)written >= sizeof club_viber_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), club_viber_text,
                              (size_t)written, 0600) == PORTS_KFS_OK;
}

static const hostsim_serve_ops club_viber_serve_ops = {.serve = club_viber_serve};

static bool club_viber_start(void) {
    const root_config *root = club_sim_root(0);
    uint64_t mark = hostsim_push_mark(root);
    uint32_t blob_bytes = (uint32_t)mark + 16777216u;
    size_t blob_need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    hostsim_config given = {.root = root, .serve = &club_viber_serve_ops, .serve_context = &club_viber_net,
                            .blobs = {club_viber_blobs, sizeof club_viber_blobs, blob_bytes}};
    if (mark == 0u || blob_need == 0u || blob_need > sizeof club_viber_blobs) return false;
    memset(&club_viber_net, 0, sizeof club_viber_net);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_viber_write_creds()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool club_viber_push(uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = CLUB_POSTING, .kind = kind, .len = len, .payload = payload};
    return evhost_push(&club_sim_host.memory.host, &input) == EVHOST_OK &&
           hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING && hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_viber_call_as(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    uint32_t client;
    int written = snprintf(club_viber_text, sizeof club_viber_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    club_viber_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_viber_text) return;
    request.body = (core_str_t){club_viber_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_viber_reply - 1u ? answer.len : sizeof club_viber_reply - 1u;
    if (copy > 0u) memcpy(club_viber_reply, answer.ptr + answer.len - copy, copy);
    club_viber_reply[copy] = '\0';
}

static bool club_viber_call_ok(const char *tool, const char *arguments) {
    club_viber_call_as("caller01", tool, arguments);
    return club_sim_served(core_str_from_cstr(club_viber_reply));
}

static bool club_viber_setup_events(void) {
    editorial_channel_set set = {.channel = 2u, .mode = 1u, .enabled = 1u, .lang_count = 1u, .name_bytes = 5u};
    editorial_channel_desc desc = {
        .text_max_chars = 768u, .caption_max_chars = 768u, .image_max_bytes = 1048576u,
        .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = 1u, .channel = 2u, .mode = 1u,
        .outcome_class = 2u, .service = 2u, .enabled = 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS,
        .lang_count = 1u, .langs = {'e', 'n'}, .name_bytes = 5u
    };
    editorial_route_set route = {.route_id = 1u, .channel = 2u, .brand = 1u, .kind_mask = 1u,
                                 .enabled = 1u, .lang = {'e', 'n'}};
    editorial_route_ids_set ids = {.channel = 2u, .id_count = 1u, .kinds = {5u}, .len_0 = 15u};
    editorial_posting_editor_set editor = {.person = 1u, .role = 2u};
    editorial_posting_approver_set approver = {.person = 1u, .enabled = 1u};
    channels_switch_set toggle = {.person = 1u, .channel = 2u, .enabled = 1u};
    memcpy(club_viber_buf, &set, sizeof set);
    memcpy(club_viber_buf + sizeof set, "viber", 5u);
    if (!club_viber_push(EDITORIAL_CHANNEL_SET, club_viber_buf, (uint32_t)sizeof set + 5u)) return false;
    memcpy(club_viber_buf, &desc, sizeof desc);
    memcpy(club_viber_buf + sizeof desc, "viber", 5u);
    if (!club_viber_push(EDITORIAL_CHANNEL_DESC, club_viber_buf, (uint32_t)sizeof desc + 5u)) return false;
    if (!club_viber_push(EDITORIAL_ROUTE_SET, &route, sizeof route)) return false;
    memcpy(club_viber_buf, &ids, sizeof ids);
    memcpy(club_viber_buf + sizeof ids, "viber-member-01", 15u);
    if (!club_viber_push(EDITORIAL_ROUTE_IDS_SET, club_viber_buf, (uint32_t)sizeof ids + 15u)) return false;
    if (!club_viber_push(EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor)) return false;
    if (!club_viber_push(EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver)) return false;
    return club_viber_push(CHANNELS_SWITCH_SET, &toggle, sizeof toggle);
}

static bool club_viber_sync_event(uint32_t number) {
    (void)snprintf(club_viber_net.d1_id, sizeof club_viber_net.d1_id,
                   "e1000000-0000-0000-0000-0000000000%02x", (unsigned)(number & 0xFFu));
    club_viber_net.d1_status = "published";
    club_viber_net.d1_name = "Viber Band Night";
    if (!club_viber_call_ok("sync", "\"action\":\"run\"")) return false;
    return hostsim_run_for(&club_sim_host, CLUB_VIBER_SYNC_MS) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_viber_event_id(uint32_t number, uint8_t target[CALENDAR_ID_BYTES]) {
    memset(target, 0, CALENDAR_ID_BYTES);
    target[0] = 0xE1u;
    target[15] = (uint8_t)(number & 0xFFu);
}

static void club_viber_hex(const uint8_t *bytes, uint32_t len, char *target) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < len; index++) {
        target[index * 2u] = digits[(bytes[index] >> 4) & 0x0Fu];
        target[index * 2u + 1u] = digits[bytes[index] & 0x0Fu];
    }
    target[len * 2u] = '\0';
}

static const void *club_viber_state(const char *selector) {
    uint32_t bytes = 0;
    return hostsim_state(&club_sim_host, CLUB_POSTING, selector, &bytes);
}

static bool club_viber_sheet(const uint8_t post_id[EDITORIAL_ID_BYTES], char hex_hash[65]) {
    const posting_ask_sheet_kit kit = {.state = club_viber_state, .now_us = (int64_t)hostsim_wall_ms(&club_sim_host) * 1000};
    return posting_ask_sheet_kit_hex(&kit, post_id, hex_hash);
}

static bool club_viber_approve_and_schedule(const uint8_t post_id[EDITORIAL_ID_BYTES], const char *hex_post) {
    char hex_hash[65];
    char arguments[256];
    uint32_t bytes = 0;
    const posts_state *posts = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.posts", &bytes);
    const posts_entry *entry = posts == NULL ? NULL : posts_find(posts, post_id);
    int64_t due_utc;
    if (entry == NULL || entry->state != EDITORIAL_POST_DRAFT) return false;
    due_utc = (int64_t)hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_VIBER_HOUR_S;
    if (!club_viber_sheet(post_id, hex_hash)) return false;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"",
                   hex_post, hex_hash);
    if (!club_viber_call_ok("posting", arguments)) return false;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   hex_post, (long long)due_utc);
    return club_viber_call_ok("posting", arguments);
}

static void club_viber_check_request(ctest_t *test) {
    CHECK_EQ_U64(test, club_viber_net.posting_calls, 1u);
    CHECK_EQ_STR(test, club_viber_net.viber_token, club_viber_token);
    CHECK(test, strstr(club_viber_net.body, "Viber Band Night") != NULL);
}

static void club_viber_check_publication(ctest_t *test) {
    uint32_t bytes = 0;
    const publications_book *pubs = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.publications", &bytes);
    CHECK(test, pubs != NULL);
    if (pubs == NULL) return;
    CHECK_EQ_U64(test, pubs->count, 1u);
    if (pubs->count == 0u) return;
    CHECK_EQ_U64(test, pubs->records[0].state, 3u);
    CHECK_EQ_U64(test, pubs->records[0].channel, 2u);
    CHECK(test, core_str_eq(publications_remote_id(pubs, &pubs->records[0]),
                            core_str_from_cstr("5741311803571721087")));
}

static void club_viber_test_t_publication_goes_out_once_and_is_live(ctest_t *test) {
    static uint8_t event_id[CALENDAR_ID_BYTES];
    static uint8_t post_id[EDITORIAL_ID_BYTES];
    static char hex_post[33];
    CHECK(test, club_viber_start());
    CHECK(test, club_viber_setup_events());
    CHECK(test, club_viber_sync_event(2u));
    club_viber_event_id(2u, event_id);
    CHECK(test, drafting_post_id(event_id, 2u, "en", post_id));
    club_viber_hex(post_id, EDITORIAL_ID_BYTES, hex_post);
    CHECK(test, club_viber_approve_and_schedule(post_id, hex_post));
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_VIBER_HOUR_S * 1000u + CLUB_VIBER_TEN_MIN_MS),
                 HOSTSIM_RUNNING);
    club_viber_check_request(test);
    club_viber_check_publication(test);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_viber",
            {"publication_goes_out_once_and_is_live",
             club_viber_test_t_publication_goes_out_once_and_is_live})
