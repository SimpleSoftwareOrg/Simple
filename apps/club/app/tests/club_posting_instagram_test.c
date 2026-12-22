#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    CLUB_IG_TEXT_BYTES = 2048,
    CLUB_IG_BODY_BYTES = 8192,
    CLUB_IG_BLOBS_STORE = 234881024,
    CLUB_IG_HOUR_S = 3600,
    CLUB_IG_TEN_MIN_MS = 600000,
    CLUB_IG_SYNC_MS = 30000,
    CLUB_IG_EVENT_NUM = 7,
    CLUB_IG_IMAGES = 3
};

typedef struct club_ig_capture {
    uint32_t posting_calls, other_calls, d1_event_calls;
    uint32_t quota_calls, item_calls, carousel_calls, publish_calls;
    const char *d1_status, *d1_name;
    char d1_id[40];
    char body[CLUB_IG_BODY_BYTES];
    char item_body[1024];
    char carousel_body[1024];
} club_ig_capture;

static const char club_ig_owner[] = "caller01@example.org";
static const char club_ig_d1_empty[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
    "\"errors\":[],\"messages\":[],\"success\":true}";
static const char club_ig_quota_body[] =
    "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char club_ig_creds_extra[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n"
    "IG_ACCESS_TOKEN=fake-ig-token-not-real-0001\nIG_ACCESS_TOKEN_HOSTS=graph.instagram.com\n"
    "IG_USER_ID=17841400000000001\nIG_USER_ID_HOSTS=graph.instagram.com\n";

static club_ig_capture club_ig_net;
static ev_system club_ig_venue;
static ev_kind_ref club_ig_venue_inputs[8];
static const ev_system *club_ig_systems[CLUB_SYSTEMS];
static ev_application club_ig_application;
static evhost_config club_ig_host;
static root_config club_ig_root;
static _Alignas(8) unsigned char club_ig_memory[9200000];
static char club_ig_text[CLUB_IG_TEXT_BYTES];
static char club_ig_reply[CLUB_IG_BODY_BYTES];
static char club_ig_d1_buf[CLUB_IG_TEXT_BYTES];
static _Alignas(8) unsigned char club_ig_buf[2048];
static _Alignas(16) unsigned char club_ig_blobs[CLUB_IG_BLOBS_STORE];

static https_outcome club_ig_https_reply(const https_exchange *call, https_reply *reply, const char *body) {
    size_t len = strlen(body);
    if (len > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, body, len);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = len;
    return HTTPS_ANSWERED;
}

static void club_ig_copy_body(const https_exchange *call, char *dest, size_t cap) {
    size_t len = call->wire->body.len < cap - 1u ? call->wire->body.len : cap - 1u;
    if (len > 0u) memcpy(dest, call->wire->body.ptr, len);
    dest[len] = '\0';
}

static https_outcome club_ig_answer_d1(const https_exchange *call, https_reply *reply,
                                       club_ig_capture *capture) {
    int written;
    if (capture->d1_status == NULL ||
        core_str_find(call->wire->body, core_str_from_cstr("FROM event)")) == CORE_NPOS) {
        return club_ig_https_reply(call, reply, club_ig_d1_empty);
    }
    capture->d1_event_calls++;
    written = snprintf(club_ig_d1_buf, sizeof club_ig_d1_buf,
                       "{\"result\":[{\"results\":[{\"id\":\"%s\","
                       "\"starts\":\"2027-01-16T19:30:00+00:00\","
                       "\"ends\":\"2027-01-17T01:30:00+00:00\","
                       "\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                       "\"status\":\"%s\",\"name\":\"%s\",\"series\":null,\"extra\":null,"
                       "\"sold_out\":0,\"kind\":\"concert\"}],\"success\":true,\"meta\":{\"changes\":0}}],"
                       "\"errors\":[],\"messages\":[],\"success\":true}",
                       capture->d1_id, capture->d1_status, capture->d1_name);
    if (written <= 0 || (size_t)written > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_ig_d1_buf, (size_t)written);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = (size_t)written;
    return HTTPS_ANSWERED;
}

static https_outcome club_ig_answer_graph(const https_exchange *call, https_reply *reply,
                                          club_ig_capture *capture) {
    char id_body[96];
    capture->posting_calls++;
    club_ig_copy_body(call, capture->body, sizeof capture->body);
    if (core_str_find(call->wire->path, core_str_from_cstr("content_publishing_limit")) != CORE_NPOS) {
        capture->quota_calls++;
        return club_ig_https_reply(call, reply, club_ig_quota_body);
    }
    if (core_str_find(call->wire->path, core_str_from_cstr("media_publish")) != CORE_NPOS) {
        capture->publish_calls++;
        return club_ig_https_reply(call, reply, "{\"id\":\"med_car\"}");
    }
    if (core_str_find(call->wire->body, core_str_from_cstr("media_type=CAROUSEL")) != CORE_NPOS) {
        capture->carousel_calls++;
        club_ig_copy_body(call, capture->carousel_body, sizeof capture->carousel_body);
        return club_ig_https_reply(call, reply, "{\"id\":\"ctr_car\"}");
    }
    if (core_str_find(call->wire->body, core_str_from_cstr("is_carousel_item=true")) != CORE_NPOS) {
        capture->item_calls++;
        if (capture->item_calls == 1u) club_ig_copy_body(call, capture->item_body, sizeof capture->item_body);
        (void)snprintf(id_body, sizeof id_body, "{\"id\":\"ctr_item_%u\"}", (unsigned)capture->item_calls);
        return club_ig_https_reply(call, reply, id_body);
    }
    return HTTPS_UNREACHABLE;
}

static https_outcome club_ig_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_ig_capture *capture = context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return club_ig_answer_d1(call, reply, capture);
    }
    if (core_str_eq(call->wire->host, core_str_from_cstr("graph.instagram.com"))) {
        return club_ig_answer_graph(call, reply, capture);
    }
    capture->other_calls++;
    return HTTPS_UNREACHABLE;
}

static bool club_ig_write_creds(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_ig_text, sizeof club_ig_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_ig_owner, club_ig_creds_extra);
    if (written <= 0 || (size_t)written >= sizeof club_ig_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"),
                              club_ig_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static void club_ig_prepare_application(void) {
    const ev_system *venue = club_application.systems[CLUB_VENUE];
    uint16_t count = venue->input_count;
    memcpy(club_ig_venue_inputs, venue->inputs, (size_t)count * sizeof club_ig_venue_inputs[0]);
    club_ig_venue_inputs[count].kind = CALENDAR_PUT_IMAGES;
    club_ig_venue_inputs[count].entry = &calendar_put_images_entry;
    count++;
    club_ig_venue = *venue;
    club_ig_venue.inputs = club_ig_venue_inputs;
    club_ig_venue.input_count = count;
    club_ig_venue.inbox_bytes = 8192u;
    club_ig_venue.inbox_inputs = 8u;
    for (uint16_t index = 0; index < CLUB_SYSTEMS; index++) club_ig_systems[index] = club_application.systems[index];
    club_ig_systems[CLUB_VENUE] = &club_ig_venue;
    club_ig_application = club_application;
    club_ig_application.systems = club_ig_systems;
    club_ig_host = club_host;
    club_ig_host.application = &club_ig_application;
    club_ig_host.memory.bytes = club_ig_memory;
    club_ig_host.memory.size = sizeof club_ig_memory;
    club_ig_root = *club_sim_root(0);
    club_ig_root.host = &club_ig_host;
}

static bool club_ig_start(void) {
    const root_config *root = &club_ig_root;
    uint64_t mark;
    club_ig_prepare_application();
    mark = hostsim_push_mark(root);
    uint32_t blob_bytes = (uint32_t)mark + 16777216u;
    size_t blob_need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    hostsim_config given = {.root = root, .serve = club_ig_serve, .serve_context = &club_ig_net,
                            .blobs = {club_ig_blobs, sizeof club_ig_blobs, blob_bytes}};
    if (mark == 0u || blob_need == 0u || blob_need > sizeof club_ig_blobs) return false;
    memset(&club_ig_net, 0, sizeof club_ig_net);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_ig_write_creds()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool club_ig_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = system, .kind = kind, .len = len, .payload = payload};
    return evhost_push(&club_sim_host.memory.host, &input) == EVHOST_OK &&
           hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static bool club_ig_seed_images(uint8_t num) {
    static const char *const variants[CLUB_IG_IMAGES] = {"poster", "wide", "square"};
    static const char *const urls[CLUB_IG_IMAGES] = {
        "https://media.example.test/poster.jpg",
        "https://media.example.test/wide.jpg",
        "https://media.example.test/square.jpg"
    };
    calendar_put_images head;
    uint32_t total = (uint32_t)(sizeof head + CLUB_IG_IMAGES * sizeof(calendar_image_row));
    memset(&head, 0, sizeof head);
    head.event_id[0] = 0xE1u;
    head.event_id[15] = num;
    head.count = CLUB_IG_IMAGES;
    memcpy(club_ig_buf, &head, sizeof head);
    for (uint8_t index = 0; index < CLUB_IG_IMAGES; index++) {
        calendar_image_row row;
        memset(&row, 0, sizeof row);
        row.order = index;
        row.var_len = (uint8_t)strlen(variants[index]);
        row.url_len = (uint16_t)strlen(urls[index]);
        memcpy(row.variant, variants[index], row.var_len);
        memcpy(row.url, urls[index], row.url_len);
        memcpy(club_ig_buf + sizeof head + (size_t)index * sizeof row, &row, sizeof row);
    }
    return club_ig_push(CLUB_VENUE, CALENDAR_PUT_IMAGES, club_ig_buf, total);
}

static void club_ig_call_as(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    uint32_t client;
    int written = snprintf(club_ig_text, sizeof club_ig_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    club_ig_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_ig_text) return;
    request.body = (core_str_t){club_ig_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_ig_reply - 1u ? answer.len : sizeof club_ig_reply - 1u;
    if (copy > 0u) memcpy(club_ig_reply, answer.ptr + answer.len - copy, copy);
    club_ig_reply[copy] = '\0';
}

static bool club_ig_ok(const char *tool, const char *arguments) {
    club_ig_call_as("caller01", tool, arguments);
    return club_ig_reply[0] != '\0' && strstr(club_ig_reply, "\"isError\":true") == NULL &&
           strstr(club_ig_reply, "\"isError\": true") == NULL;
}

static bool club_ig_extract_hex(const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(club_ig_reply, marker);
    if (found == NULL) return false;
    found += strlen(marker);
    for (uint32_t index = 0; index < digits; index++) {
        unsigned char byte = (unsigned char)found[index];
        if (!((byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f'))) return false;
        dest[index] = found[index];
    }
    dest[digits] = '\0';
    return true;
}

static void club_ig_setup_channel(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting",
        "\"action\":\"channel_set\",\"channel\":5,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"ig_main\""), 1u);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting",
        "\"action\":\"channel_desc_set\",\"channel\":5,\"mode\":1,\"outcome_class\":1,\"service\":5,"
        "\"enabled\":true,\"flags\":40,\"media_formats\":1,\"image_rule\":1,\"image_max\":4,"
        "\"text_max_chars\":2200,\"caption_max_chars\":1024,\"image_max_bytes\":5242880,"
        "\"langs\":[\"en\"],\"name\":\"ig_main\""), 1u);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting",
        "\"action\":\"route_set\",\"route_id\":1,\"channel\":5,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\""), 1u);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting",
        "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":5,"
        "\"destinations\":[{\"kind\":7,\"value\":\"17841400000000001\"}]"), 1u);
}

static void club_ig_setup_roles_and_images(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting",
        "\"action\":\"image_base_set\",\"base_url\":\"https://media.example.test/\""), 1u);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting", "\"action\":\"editors_set\",\"person\":1,\"role\":2"), 1u);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting", "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true"), 1u);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting",
        "\"action\":\"switch_set\",\"channel\":5,\"enabled\":true,\"old_publisher_stopped\":true"), 1u);
    CHECK(test, club_ig_seed_images(CLUB_IG_EVENT_NUM));
}

static bool club_ig_sync_event(void) {
    (void)snprintf(club_ig_net.d1_id, sizeof club_ig_net.d1_id,
                   "e1000000-0000-0000-0000-0000000000%02x", (unsigned)CLUB_IG_EVENT_NUM);
    club_ig_net.d1_status = "published";
    club_ig_net.d1_name = "Carousel launch";
    if (!club_ig_ok("sync", "\"action\":\"run\"")) return false;
    return hostsim_run_for(&club_sim_host, CLUB_IG_SYNC_MS) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_ig_approve_schedule(ctest_t *test, const char *post_hex, const char *hash_hex) {
    static char args[256];
    int64_t due_utc = (int64_t)hostsim_wall_ms(&club_sim_host) / 1000 + CLUB_IG_HOUR_S;
    (void)snprintf(args, sizeof args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"",
                   post_hex, hash_hex);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting", args), 1u);
    (void)snprintf(args, sizeof args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   post_hex, (long long)due_utc);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting", args), 1u);
}

static void club_ig_run_publish(ctest_t *test) {
    static char post_hex[33];
    static char hash_hex[65];
    static char args[160];
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting", "\"action\":\"waiting\""), 1u);
    CHECK(test, club_ig_extract_hex("post ", post_hex, 32u));
    (void)snprintf(args, sizeof args, "\"action\":\"show\",\"post_id\":\"%s\"", post_hex);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting", args), 1u);
    CHECK(test, club_ig_extract_hex("content_hash: ", hash_hex, 64u));
    club_ig_approve_schedule(test, post_hex, hash_hex);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host,
                                       CLUB_IG_HOUR_S * 1000u + CLUB_IG_TEN_MIN_MS), HOSTSIM_RUNNING);
}

static void club_ig_check_publication(ctest_t *test) {
    uint32_t bytes = 0;
    const publications_book *pubs = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.publications", &bytes);
    CHECK(test, pubs != NULL);
    if (pubs == NULL) return;
    CHECK_EQ_U64(test, pubs->count, 1u);
    if (pubs->count == 0u) return;
    CHECK_EQ_U64(test, pubs->records[0].state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(pubs, &pubs->records[0]), core_str_from_cstr("med_car")));
}

static void club_ig_check_requests(ctest_t *test) {
    CHECK_EQ_U64(test, club_ig_net.posting_calls, 6u);
    CHECK_EQ_U64(test, club_ig_net.quota_calls, 1u);
    CHECK_EQ_U64(test, club_ig_net.item_calls, 3u);
    CHECK_EQ_U64(test, club_ig_net.carousel_calls, 1u);
    CHECK_EQ_U64(test, club_ig_net.publish_calls, 1u);
    CHECK_EQ_U64(test, club_ig_net.other_calls, 0u);
    CHECK(test, strstr(club_ig_net.item_body, "is_carousel_item=true") != NULL);
    CHECK(test, strstr(club_ig_net.item_body, "poster.jpg") != NULL);
    CHECK(test, strstr(club_ig_net.carousel_body, "media_type=CAROUSEL") != NULL);
    CHECK(test, strstr(club_ig_net.carousel_body, "children=ctr_item_1%2Cctr_item_2%2Cctr_item_3") != NULL);
    CHECK(test, strstr(club_ig_net.carousel_body, "alt_text") == NULL);
    CHECK(test, strstr(club_ig_net.body, "creation_id=ctr_car") != NULL);
}

static void club_ig_t_carousel_through_endpoint(ctest_t *test) {
    CHECK(test, club_ig_start());
    club_ig_setup_channel(test);
    club_ig_setup_roles_and_images(test);
    CHECK(test, club_ig_sync_event());
    club_ig_run_publish(test);
    club_ig_check_requests(test);
    club_ig_check_publication(test);
    CHECK_EQ_U64(test, (uint64_t)club_ig_ok("posting",
        "\"action\":\"where\",\"event_id\":\"e1000000000000000000000000000007\""), 1u);
    CHECK(test, strstr(club_ig_reply, "state=live") != NULL);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_instagram",
            {"carousel_through_endpoint", club_ig_t_carousel_through_endpoint})
