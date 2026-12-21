#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum {
    CLUB_POSTING_TEST_OWNER_NUM = 1, CLUB_POSTING_TEST_TEXT_BYTES = 2048,
    CLUB_POSTING_TEST_BODY_BYTES = 8192, CLUB_POSTING_TEST_EVENT_BYTES = 4096,
    CLUB_POSTING_TEST_RECS = 4096, CLUB_POSTING_TEST_KEEP_BYTES = 2097152,
    CLUB_POSTING_TEST_SIX_SYSTEMS = 6, CLUB_POSTING_TEST_SIX_ROUTES = CLUB_ROUTES - 30,
    CLUB_POSTING_TEST_SIX_BINDINGS = CLUB_BINDINGS - 41,
    CLUB_POSTING_TEST_POSTING_NUMBER = CLUB_POSTING + 1, CLUB_POSTING_TEST_DAY_MS = 86400000,
    CLUB_POSTING_TEST_ONE_HOUR_S = 3600, CLUB_POSTING_TEST_TEN_MIN_MS = 600000,
    CLUB_POSTING_TEST_SYNC_MS = 30000, CLUB_POSTING_TEST_POSTING_ACTIONS = 39,
    CLUB_POSTING_TEST_BLOBS_STORE = 201326592
};

typedef struct club_posting_test_capture {
    uint32_t posting_calls, other_calls, d1_event_calls, body_len;
    const char *d1_status, *d1_name;
    char d1_id[40];
    char body[CLUB_POSTING_TEST_BODY_BYTES];
} club_posting_test_capture;

typedef struct club_posting_test_tally {
    uint32_t drafted, pub_due, outcall_req, event_set, event_named, event_slugged;
} club_posting_test_tally;

typedef struct club_posting_test_rec {
    uint16_t system;
    uint16_t kind;
    uint32_t offset;
    uint32_t len;
} club_posting_test_rec;

typedef struct club_posting_test_snap {
    uint32_t count;
    uint32_t used;
    club_posting_test_rec recs[CLUB_POSTING_TEST_RECS];
    unsigned char bytes[CLUB_POSTING_TEST_KEEP_BYTES];
} club_posting_test_snap;

typedef struct club_posting_test_six {
    evhost_config host;
    root_config root;
    ev_application application;
    const ev_system *systems[CLUB_POSTING_TEST_SIX_SYSTEMS];
    ev_system front;
    ev_subsystem parts[2];
    ev_instance instances[FRONT_INSTANCES];
    ev_bind binds[10];
    declare_state declared;
} club_posting_test_six;

static const char club_posting_test_owner[] = "caller01@example.org";
static const char club_posting_test_d1_empty[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
    "\"errors\":[],\"messages\":[],\"success\":true}";
static const char club_posting_test_tg_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char club_posting_test_creds_extra[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n"
    "TELEGRAM_BOT_TOKEN=fake-posting-token-001\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n";

static club_posting_test_capture club_posting_test_net;
static club_posting_test_snap club_posting_test_snap_six;
static club_posting_test_snap club_posting_test_snap_seven;
static club_posting_test_six club_posting_test_six_env;
static char club_posting_test_text[CLUB_POSTING_TEST_TEXT_BYTES];
static char club_posting_test_reply[CLUB_POSTING_TEST_BODY_BYTES];
static char club_posting_test_d1_buf[CLUB_POSTING_TEST_TEXT_BYTES];
static _Alignas(8) unsigned char club_posting_test_buf[CLUB_POSTING_TEST_EVENT_BYTES];
static _Alignas(16) unsigned char club_posting_test_blobs[CLUB_POSTING_TEST_BLOBS_STORE];

static bool club_posting_test_is_posting_host(core_str_t host) {
    static const char *const hosts[] = {
        "api.telegram.org", "chatapi.viber.com", "graph.facebook.com",
        "graph.instagram.com", "mybusiness.googleapis.com"};
    for (uint32_t index = 0; index < 5u; index++) {
        if (core_str_eq(host, core_str_from_cstr(hosts[index]))) return true;
    }
    return false;
}

static https_outcome club_posting_test_answer_d1(const https_exchange *call, https_reply *reply,
                                                 club_posting_test_capture *capture) {
    int written;
    reply->exchanged = 1u;
    reply->status = 200u;
    if (capture->d1_status == NULL ||
        core_str_find(call->wire->body, core_str_from_cstr("FROM event)")) == CORE_NPOS) {
        if (sizeof club_posting_test_d1_empty - 1u > call->capacity) return HTTPS_TOO_LARGE;
        memcpy(call->answer, club_posting_test_d1_empty, sizeof club_posting_test_d1_empty - 1u);
        reply->body_len = sizeof club_posting_test_d1_empty - 1u;
        return HTTPS_ANSWERED;
    }
    capture->d1_event_calls++;
    written = snprintf(club_posting_test_d1_buf, sizeof club_posting_test_d1_buf,
                       "{\"result\":[{\"results\":["
                       "{\"id\":\"%s\",\"starts\":\"2027-01-16T19:30:00+00:00\","
                       "\"ends\":\"2027-01-17T01:30:00+00:00\","
                       "\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                       "\"status\":\"%s\",\"name\":\"%s\",\"series\":null,\"extra\":null,"
                       "\"sold_out\":0,\"kind\":\"concert\"}],\"success\":true,\"meta\":{\"changes\":0}}],"
                       "\"errors\":[],\"messages\":[],\"success\":true}",
                       capture->d1_id, capture->d1_status, capture->d1_name);
    if (written <= 0 || (size_t)written > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_posting_test_d1_buf, (size_t)written);
    reply->body_len = (size_t)written;
    return HTTPS_ANSWERED;
}

static https_outcome club_posting_test_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_posting_test_capture *capture = context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return club_posting_test_answer_d1(call, reply, capture);
    }
    if (!club_posting_test_is_posting_host(call->wire->host)) {
        capture->other_calls++;
        return HTTPS_UNREACHABLE;
    }
    capture->posting_calls++;
    capture->body_len = call->wire->body.len < CLUB_POSTING_TEST_BODY_BYTES - 1u
                            ? (uint32_t)call->wire->body.len
                            : CLUB_POSTING_TEST_BODY_BYTES - 1u;
    if (capture->body_len > 0u) memcpy(capture->body, call->wire->body.ptr, capture->body_len);
    capture->body[capture->body_len] = '\0';
    reply->exchanged = 1u;
    reply->status = 200u;
    if (sizeof club_posting_test_tg_ok - 1u > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_posting_test_tg_ok, sizeof club_posting_test_tg_ok - 1u);
    reply->body_len = sizeof club_posting_test_tg_ok - 1u;
    return HTTPS_ANSWERED;
}

static bool club_posting_test_write_creds(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_posting_test_text, sizeof club_posting_test_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_posting_test_owner,
                           club_posting_test_creds_extra);
    if (written <= 0 || (size_t)written >= sizeof club_posting_test_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), club_posting_test_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static bool club_posting_test_start_with(const root_config *root) {
    uint64_t mark = hostsim_push_mark(root);
    uint32_t blob_bytes = (uint32_t)mark + 16777216u;
    size_t blob_need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    hostsim_config given = {.root = root, .serve = club_posting_test_serve, .serve_context = &club_posting_test_net,
                            .blobs = {club_posting_test_blobs, sizeof club_posting_test_blobs, blob_bytes}};
    if (mark == 0u || blob_need == 0u || blob_need > sizeof club_posting_test_blobs) return false;
    memset(&club_posting_test_net, 0, sizeof club_posting_test_net);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_posting_test_write_creds()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool club_posting_test_start(void) {
    return club_posting_test_start_with(club_sim_root(0));
}

static bool club_posting_test_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = system, .kind = kind, .len = len, .payload = payload};
    return evhost_push(&club_sim_host.memory.host, &input) == EVHOST_OK &&
           hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_posting_test_call_as(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    uint32_t client;
    int written = snprintf(club_posting_test_text, sizeof club_posting_test_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}",
                           tool, arguments);
    club_posting_test_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_posting_test_text) return;
    request.body = (core_str_t){club_posting_test_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_posting_test_reply - 1u ? answer.len : sizeof club_posting_test_reply - 1u;
    if (copy > 0u) memcpy(club_posting_test_reply, answer.ptr + answer.len - copy, copy);
    club_posting_test_reply[copy] = '\0';
}

static bool club_posting_test_call_ok(const char *token_name, const char *tool, const char *arguments) {
    club_posting_test_call_as(token_name, tool, arguments);
    return club_posting_test_reply[0] != '\0' && strstr(club_posting_test_reply, "\"isError\":true") == NULL &&
           strstr(club_posting_test_reply, "\"isError\": true") == NULL;
}

static bool club_posting_test_call_refused(const char *token_name, const char *tool, const char *arguments) {
    club_posting_test_call_as(token_name, tool, arguments);
    return strstr(club_posting_test_reply, "\"isError\":true") != NULL ||
           strstr(club_posting_test_reply, "\"isError\": true") != NULL;
}

static void club_posting_test_event_id(uint32_t num, uint8_t target[CALENDAR_ID_BYTES]) {
    memset(target, 0, CALENDAR_ID_BYTES);
    target[0] = 0xE1u;
    target[15] = (uint8_t)(num & 0xFFu);
}

static void club_posting_test_hex(const uint8_t *bytes, uint32_t len, char *target) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < len; index++) {
        target[index * 2u] = digits[(bytes[index] >> 4) & 0x0Fu];
        target[index * 2u + 1u] = digits[bytes[index] & 0x0Fu];
    }
    target[len * 2u] = '\0';
}

static bool club_posting_test_sync_event(uint32_t num, const char *status, const char *name) {
    (void)snprintf(club_posting_test_net.d1_id, sizeof club_posting_test_net.d1_id,
                   "e1000000-0000-0000-0000-0000000000%02x", (unsigned)(num & 0xFFu));
    club_posting_test_net.d1_status = status;
    club_posting_test_net.d1_name = name;
    if (!club_posting_test_call_ok("caller01", "sync", "\"action\":\"run\"")) {
        return false;
    }
    return hostsim_run_for(&club_sim_host, CLUB_POSTING_TEST_SYNC_MS) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static bool club_posting_test_setup_channel(void) {
    editorial_channel_set chset = {.channel = 1u, .mode = 1u, .enabled = 1u, .lang_count = 1u,
                                   .name_bytes = 4u};
    editorial_channel_desc desc = {
        .text_max_chars = 2200u, .caption_max_chars = 1024u, .image_max_bytes = 5242880u,
        .sched_min_s = 0u, .sched_max_s = 86400u, .media_formats = EDITORIAL_MEDIA_JPEG,
        .image_max = 1u, .channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u,
        .enabled = 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u,
        .langs = {'e', 'n'}, .name_bytes = 4u};
    memcpy(club_posting_test_buf, &chset, sizeof chset);
    memcpy(club_posting_test_buf + sizeof chset, "chan", 4u);
    if (!club_posting_test_push(CLUB_POSTING, EDITORIAL_CHANNEL_SET, club_posting_test_buf,
                                (uint32_t)sizeof chset + 4u)) return false;
    memcpy(club_posting_test_buf, &desc, sizeof desc);
    memcpy(club_posting_test_buf + sizeof desc, "chan", 4u);
    return club_posting_test_push(CLUB_POSTING, EDITORIAL_CHANNEL_DESC, club_posting_test_buf,
                                  (uint32_t)sizeof desc + 4u);
}

static bool club_posting_test_setup_posting(uint8_t switch_on) {
    editorial_route_set route = {.route_id = 1u, .channel = 1u, .brand = 1u, .kind_mask = 1u,
                                 .enabled = 1u, .lang = {'e', 'n'}};
    editorial_route_ids_set rids = {.channel = 1u, .id_count = 1u, .kinds = {1u}, .len_0 = 14u};
    editorial_posting_editor_set editor = {.person = CLUB_POSTING_TEST_OWNER_NUM, .role = 2u};
    editorial_posting_approver_set approver = {.person = CLUB_POSTING_TEST_OWNER_NUM, .enabled = 1u};
    channels_switch_set toggle = {.person = CLUB_POSTING_TEST_OWNER_NUM, .channel = 1u, .enabled = switch_on};
    if (!club_posting_test_setup_channel()) return false;
    if (!club_posting_test_push(CLUB_POSTING, EDITORIAL_ROUTE_SET, &route, sizeof route)) return false;
    memcpy(club_posting_test_buf, &rids, sizeof rids);
    memcpy(club_posting_test_buf + sizeof rids, "-1009998887776", 14u);
    if (!club_posting_test_push(CLUB_POSTING, EDITORIAL_ROUTE_IDS_SET, club_posting_test_buf, (uint32_t)sizeof rids + 14u)) return false;
    if (!club_posting_test_push(CLUB_POSTING, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor)) return false;
    if (!club_posting_test_push(CLUB_POSTING, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver)) return false;
    return switch_on == 0u || club_posting_test_push(CLUB_POSTING, CHANNELS_SWITCH_SET, &toggle, sizeof toggle);
}

static bool club_posting_test_ignored_venue_kind(uint16_t kind) {
    static const uint16_t ignored[] = {
        CALENDAR_CLOCK_TICK, CALENDAR_CLOCK_WAKE, PEOPLE_CLOCK_TICK, PEOPLE_CLOCK_WAKE,
        RESERVATIONS_CLOCK_TICK, RESERVATIONS_CLOCK_WAKE, STAFF_CLOCK_TICK, STAFF_CLOCK_WAKE,
        FEEDBACK_CLOCK_TICK, FEEDBACK_CLOCK_WAKE, VENUE_FOREIGN_ENDPOINTS_VERDICT,
        CALENDAR_DECLARE_ROW, PEOPLE_DECLARE_ROW, RESERVATIONS_DECLARE_ROW, STAFF_DECLARE_ROW, FEEDBACK_DECLARE_ROW};
    for (size_t idx = 0; idx < sizeof ignored / sizeof ignored[0]; idx++) {
        if (ignored[idx] == kind) return true;
    }
    return false;
}

static bool club_posting_test_keep_record(void *context, const rawfile_record *rec) {
    club_posting_test_snap *snap = context;
    if (rec->system != CLUB_VENUE + 1u || club_posting_test_ignored_venue_kind(rec->head.kind)) return true;
    if (snap->count >= CLUB_POSTING_TEST_RECS || rec->head.len > CLUB_POSTING_TEST_KEEP_BYTES - snap->used) return false;
    snap->recs[snap->count] = (club_posting_test_rec){rec->system, rec->head.kind, snap->used, rec->head.len};
    if (rec->head.len > 0u) memcpy(snap->bytes + snap->used, rec->payload, rec->head.len);
    snap->used += rec->head.len;
    snap->count++;
    return true;
}

static void club_posting_test_build_six_front(club_posting_test_six *six) {
    six->front = front_system;
    memcpy(six->parts, front_system.subsystems, sizeof six->parts);
    memcpy(six->instances, six->parts[0].instances, sizeof six->instances);
    memcpy(six->binds, six->instances[1].binds, sizeof six->binds);
    six->binds[6] = six->instances[1].binds[8];
    six->binds[7] = six->instances[1].binds[9];
    six->binds[8] = six->instances[1].binds[10];
    six->instances[1].binds = six->binds;
    six->instances[1].bind_count = 9u;
    memcpy(&six->declared, six->instances[5].initial, sizeof six->declared);
    six->declared.table.family_count = FRONT_FAMILIES - 2u;
    six->declared.table.action_count = FRONT_ACTIONS - CLUB_POSTING_TEST_POSTING_ACTIONS - 25u;
    six->instances[5].initial = &six->declared;
    six->parts[0].instances = six->instances;
    six->front.subsystems = six->parts;
}

static void club_posting_test_build_six(void) {
    club_posting_test_six *six = &club_posting_test_six_env;
    six->host = club_host;
    six->application = club_application;
    six->application.system_count = CLUB_POSTING_TEST_SIX_SYSTEMS;
    six->application.route_count = CLUB_POSTING_TEST_SIX_ROUTES;
    for (uint16_t idx = 0; idx < CLUB_POSTING_TEST_SIX_SYSTEMS; idx++) {
        six->systems[idx] = club_application.systems[idx];
    }
    club_posting_test_build_six_front(six);
    six->systems[CLUB_FRONT] = &six->front;
    six->application.systems = six->systems;
    six->host.application = &six->application;
    six->root = *club_sim_root(0);
    six->root.host = &six->host;
    six->root.binding_count = CLUB_POSTING_TEST_SIX_BINDINGS;
    six->root.check = NULL;
}

static bool club_posting_test_run_day(void) {
    if (!club_posting_test_sync_event(1u, "published", "Winter Night")) return false;
    if (!club_posting_test_sync_event(1u, "published", "Winter Night Late")) return false;
    if (!club_posting_test_sync_event(1u, "cancelled", "Winter Night Cancelled")) return false;
    return hostsim_run_for(&club_sim_host, CLUB_POSTING_TEST_DAY_MS) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static bool club_posting_test_count_posting(void *context, const rawfile_record *rec) {
    club_posting_test_tally *tally = context;
    if (rec->system != CLUB_POSTING_TEST_POSTING_NUMBER) return true;
    if (rec->head.kind == EDITORIAL_POST_DRAFTED) tally->drafted++;
    else if (rec->head.kind == EDITORIAL_PUB_DUE) tally->pub_due++;
    else if (rec->head.kind == CHANNELS_OUTCALL_REQUEST) tally->outcall_req++;
    else if (rec->head.kind == POSTING_FOREIGN_CALENDAR_EVENT_SET) tally->event_set++;
    else if (rec->head.kind == POSTING_FOREIGN_CALENDAR_EVENT_NAMED) tally->event_named++;
    else if (rec->head.kind == POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED) tally->event_slugged++;
    return true;
}

static void club_posting_test_t_silent_day_and_empty_lists_refuse_owner(ctest_t *test) {
    club_posting_test_tally tally = {0};
    CHECK(test, club_posting_test_start());
    CHECK(test, club_posting_test_run_day());
    CHECK(test, club_posting_test_call_refused("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, club_posting_test_call_refused("caller01", "posting",
        "\"action\":\"show\",\"post_id\":\"00000000000000000000000000000001\""));
    CHECK_EQ_U64(test, club_posting_test_net.posting_calls, 0u);
    CHECK_EQ_U64(test, club_posting_test_net.other_calls, 0u);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_posting_test_count_posting, &tally), RAWFILE_OK);
    CHECK_EQ_U64(test, tally.drafted, 0u);
    CHECK_EQ_U64(test, tally.pub_due, 0u);
    CHECK_EQ_U64(test, tally.outcall_req, 0u);
    CHECK(test, tally.event_set >= 1u);
    CHECK_EQ_U64(test, tally.event_named, 3u);
    CHECK_EQ_U64(test, tally.event_slugged, 3u);
}

static bool club_posting_test_snaps_equal(void) {
    if (club_posting_test_snap_six.count == 0u ||
        club_posting_test_snap_six.count != club_posting_test_snap_seven.count) return false;
    for (uint32_t idx = 0; idx < club_posting_test_snap_six.count; idx++) {
        const club_posting_test_rec *left = &club_posting_test_snap_six.recs[idx];
        const club_posting_test_rec *right = &club_posting_test_snap_seven.recs[idx];
        if (left->system != right->system || left->kind != right->kind || left->len != right->len) return false;
        if (left->len > 0u &&
            memcmp(club_posting_test_snap_six.bytes + left->offset,
                   club_posting_test_snap_seven.bytes + right->offset, left->len) != 0) return false;
    }
    return true;
}

static void club_posting_test_t_venue_events_match_without_posting(ctest_t *test) {
    memset(&club_posting_test_snap_six, 0, sizeof club_posting_test_snap_six);
    memset(&club_posting_test_snap_seven, 0, sizeof club_posting_test_snap_seven);
    club_posting_test_build_six();
    CHECK(test, club_posting_test_start_with(&club_posting_test_six_env.root));
    CHECK(test, club_posting_test_run_day());
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_posting_test_keep_record,
                                       &club_posting_test_snap_six), RAWFILE_OK);
    CHECK(test, club_posting_test_start());
    CHECK(test, club_posting_test_run_day());
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_posting_test_keep_record,
                                       &club_posting_test_snap_seven), RAWFILE_OK);
    CHECK(test, club_posting_test_snaps_equal());
}

static bool club_posting_test_approve_and_schedule(ctest_t *test, uint8_t post_id[EDITORIAL_ID_BYTES],
                                                   char hex_post[33]) {
    static char hex_hash[65];
    static char args[256];
    uint32_t bytes = 0;
    const posts_state *posts = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.posts", &bytes);
    const posts_entry *entry = posts == NULL ? NULL : posts_find(posts, post_id);
    int64_t due_utc;
    CHECK(test, entry != NULL && entry->state == EDITORIAL_POST_DRAFT);
    if (entry == NULL) return false;
    due_utc = (int64_t)hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_POSTING_TEST_ONE_HOUR_S;
    club_posting_test_hex(entry->content_hash, EDITORIAL_HASH_BYTES, hex_hash);
    (void)snprintf(args, sizeof args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"",
                   hex_post, hex_hash);
    if (!club_posting_test_call_ok("caller01", "posting", args)) return false;
    (void)snprintf(args, sizeof args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   hex_post, (long long)due_utc);
    return club_posting_test_call_ok("caller01", "posting", args);
}

static void club_posting_test_check_list_and_refusal(ctest_t *test, const char *hex_post) {
    static char args[128];
    CHECK(test, club_posting_test_call_ok("caller01", "posting", "\"action\":\"waiting\""));
    CHECK(test, club_posting_test_net.d1_event_calls >= 1u);
    CHECK(test, strstr(club_posting_test_reply, hex_post) != NULL);
    (void)snprintf(args, sizeof args, "\"action\":\"show\",\"post_id\":\"%s\"", hex_post);
    CHECK(test, club_posting_test_call_ok("caller01", "posting", args));
    CHECK(test, strstr(club_posting_test_reply, hex_post) != NULL);
    CHECK(test, club_posting_test_call_refused("caller02", "posting", "\"action\":\"waiting\""));
    CHECK(test, club_posting_test_call_refused("caller02", "posting", args));
}

static void club_posting_test_check_tool_flow(ctest_t *test, uint8_t switch_on) {
    static uint8_t event_id[CALENDAR_ID_BYTES];
    static uint8_t post_id[EDITORIAL_ID_BYTES];
    static char hex_post[33];
    CHECK(test, club_posting_test_start());
    CHECK(test, club_posting_test_call_ok("caller01", "people", "\"action\":\"add\",\"name\":\"guest\",\"email\":\"caller02@example.org\""));
    CHECK(test, club_posting_test_setup_posting(switch_on));
    CHECK(test, club_posting_test_sync_event(2u, "published", "Approved band copy"));
    club_posting_test_event_id(2u, event_id);
    CHECK(test, drafting_post_id(event_id, 1u, "en", post_id));
    club_posting_test_hex(post_id, EDITORIAL_ID_BYTES, hex_post);
    club_posting_test_check_list_and_refusal(test, hex_post);
    CHECK(test, club_posting_test_approve_and_schedule(test, post_id, hex_post));
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_POSTING_TEST_ONE_HOUR_S * 1000u + CLUB_POSTING_TEST_TEN_MIN_MS), HOSTSIM_RUNNING);
}

static void club_posting_test_t_switch_off_waits_without_outside_calls(ctest_t *test) {
    club_posting_test_tally tally = {0};
    club_posting_test_check_tool_flow(test, 0u);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_posting_test_count_posting, &tally), RAWFILE_OK);
    CHECK(test, tally.pub_due >= 1u);
    CHECK_EQ_U64(test, club_posting_test_net.posting_calls, 0u);
    CHECK_EQ_U64(test, tally.outcall_req, 0u);
}

static void club_posting_test_t_switch_on_sends_one_request_with_text(ctest_t *test) {
    uint32_t bytes = 0;
    const publications_book *pubs;
    club_posting_test_check_tool_flow(test, 1u);
    CHECK_EQ_U64(test, club_posting_test_net.posting_calls, 1u);
    CHECK(test, strstr(club_posting_test_net.body, "Approved band copy") != NULL);
    pubs = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.publications", &bytes);
    CHECK(test, pubs != NULL && pubs->count == 1u);
    CHECK_EQ_U64(test, pubs != NULL && pubs->count > 0u ? pubs->records[0].state : 99u, 3u);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting",
            {"silent_day_and_empty_lists_refuse_owner", club_posting_test_t_silent_day_and_empty_lists_refuse_owner},
            {"venue_events_match_without_posting", club_posting_test_t_venue_events_match_without_posting},
            {"switch_off_waits_without_outside_calls", club_posting_test_t_switch_off_waits_without_outside_calls},
            {"switch_on_sends_one_request_with_text", club_posting_test_t_switch_on_sends_one_request_with_text})
