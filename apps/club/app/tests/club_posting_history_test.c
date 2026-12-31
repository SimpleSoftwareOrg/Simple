#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "apps/club/app/tests/club_six.h"
#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    CLUB_HISTORY_EVENTS = 100, CLUB_HISTORY_FIRST_UPCOMING = 71, CLUB_HISTORY_CANCELLED = 101,
    CLUB_HISTORY_REMOVED = 102, CLUB_HISTORY_LATER = 103, CLUB_HISTORY_FACTS = 7,
    CLUB_HISTORY_LIST_PAGE = 50, CLUB_HISTORY_CONTENT_PAGE = 5, CLUB_HISTORY_ROOM = 4096,
    CLUB_HISTORY_MINUTE_MS = 60000, CLUB_HISTORY_PULL_MS = 3600000, CLUB_HISTORY_BLOBS_STORE = 201326592
};

typedef struct club_history_version {
    evhost_config host;
    root_config root;
    ev_application application;
    ev_route routes[CLUB_ROUTES];
} club_history_version;

typedef struct club_history_tally {
    uint32_t posting[CLUB_HISTORY_FACTS];
    uint32_t venue_sets, venue_images, drafted, edited, withdrawn, outcalls;
} club_history_tally;

static club_history_version club_history_plain;
static club_history_tally club_history_seen;
static uint32_t club_history_calls;
static uint32_t club_history_part;
static char club_history_text[CLUB_HISTORY_ROOM];
static _Alignas(8) unsigned char club_history_room[CLUB_HISTORY_ROOM];
static _Alignas(16) unsigned char club_history_blobs[CLUB_HISTORY_BLOBS_STORE];

static const char club_history_creds[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_BRAND_2=6c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://second.example/events Second Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_IMAGE_BASE=https://media.club.example/events/\n";
static const char club_history_head[] = "{\"success\":true,\"errors\":[],\"messages\":[],\"result\":[{\"results\":[";
static const char club_history_tail[] = "],\"success\":true,\"meta\":{\"changes\":0}}]}";

static bool club_history_is_calendar(const ev_route *route) {
    return route->from == CLUB_VENUE && route->into == CLUB_POSTING &&
           route->into_kind <= POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET;
}

static void club_history_make(club_history_version *made) {
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) {
        made->routes[index] = club_application.routes[index];
        if (club_history_is_calendar(&made->routes[index])) made->routes[index].backfill = false;
    }
    made->root = *club_sim_root(0);
    made->host = club_host;
    made->application = club_application;
    made->application.routes = made->routes;
    made->host.application = &made->application;
    made->root.host = &made->host;
    made->root.check = NULL;
}

static bool club_history_exists(uint32_t number, uint32_t part) {
    if (number == CLUB_HISTORY_REMOVED) return part == 1;
    return number <= (part < 3 ? CLUB_HISTORY_CANCELLED : CLUB_HISTORY_LATER);
}

static int club_history_event_row(char *out, size_t room, uint32_t number) {
    bool upcoming = number >= CLUB_HISTORY_FIRST_UPCOMING;
    uint32_t day = upcoming ? 17u + (number - CLUB_HISTORY_FIRST_UPCOMING) / 4u : 1u + number % 10u;
    bool cancelled = number == CLUB_HISTORY_CANCELLED && club_history_part > 1;
    return snprintf(out, room,
                    "{\"id\":\"e1000000-0000-0000-0000-0000000000%02x\",\"starts\":\"2027-01-%02uT%02u:00:00+00:00\","
                    "\"ends\":\"2027-01-%02uT%02u:30:00+00:00\",\"brand\":\"%s1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                    "\"status\":\"%s\",\"name\":\"Night %u\",\"series\":null,\"extra\":null,\"sold_out\":0,"
                    "\"kind\":\"concert\"}",
                    (unsigned)number, (unsigned)day, (unsigned)(number % 4u * 5u), (unsigned)day,
                    (unsigned)(number % 4u * 5u), number % 2u == 0 ? "6c" : "5c", cancelled ? "cancelled" : "published",
                    (unsigned)number);
}

static int club_history_content_row(char *out, size_t room, uint32_t number) {
    return snprintf(out, room,
                    "{\"id\":\"e1000000-0000-0000-0000-0000000000%02x\",\"djs\":\"Band %u\",\"description_en\":\"Loud\","
                    "\"description_bg\":null,\"short_description_en\":null,\"short_description_bg\":null,"
                    "\"dress_code\":null,\"dress_code_bg\":null,\"tickets\":\"[{\\\"name\\\":\\\"Door\\\","
                    "\\\"name_en\\\":\\\"Door\\\",\\\"name_bg\\\":null,\\\"price\\\":1500,\\\"sort_order\\\":1,"
                    "\\\"per_person\\\":1}]\",\"images\":\"[{\\\"variant\\\":\\\"cover\\\","
                    "\\\"storage_path\\\":\\\"one.webp\\\",\\\"sort_order\\\":0}]\"}",
                    (unsigned)number, (unsigned)number);
}

static uint32_t club_history_after(core_str_t body) {
    static const char lead[] = "e1000000-0000-0000-0000-0000000000";
    size_t place = core_str_find(body, core_str_from_cstr(lead));
    char digits[3] = {0};
    unsigned found = 0;
    if (place == CORE_NPOS || body.len - place < sizeof lead + 1u) return 0;
    memcpy(digits, body.ptr + place + sizeof lead - 1u, 2);
    return sscanf(digits, "%2x", &found) == 1 ? found : 0;
}

static bool club_history_listed(uint32_t number, bool content) {
    return club_history_exists(number, club_history_part) && (!content || number >= CLUB_HISTORY_FIRST_UPCOMING);
}

static size_t club_history_page(char *out, size_t room, uint32_t after, bool content) {
    uint32_t left = content ? CLUB_HISTORY_CONTENT_PAGE : CLUB_HISTORY_LIST_PAGE;
    size_t used = 0;
    for (uint32_t number = after + 1u; number <= CLUB_HISTORY_LATER && left > 0; number++) {
        int written;
        if (!club_history_listed(number, content)) continue;
        if (used > 0) out[used++] = ',';
        written = content ? club_history_content_row(out + used, room - used, number)
                          : club_history_event_row(out + used, room - used, number);
        if (written <= 0 || (size_t)written >= room - used) return 0;
        used += (size_t)written;
        left--;
    }
    return used;
}

static https_outcome club_history_answer(const https_exchange *call, https_reply *reply) {
    static char rows[CLUB_HISTORY_LIST_PAGE * 512];
    core_str_t body = call->wire->body;
    bool content = core_str_find(body, core_str_from_cstr("LIMIT 5),")) != CORE_NPOS;
    bool list = core_str_find(body, core_str_from_cstr("AS sold_out")) != CORE_NPOS;
    size_t used = content || list ? club_history_page(rows, sizeof rows, club_history_after(body), content) : 0;
    size_t total = sizeof club_history_head - 1u + used + sizeof club_history_tail - 1u;
    if (total > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_history_head, sizeof club_history_head - 1u);
    memcpy(call->answer + sizeof club_history_head - 1u, rows, used);
    memcpy(call->answer + sizeof club_history_head - 1u + used, club_history_tail, sizeof club_history_tail - 1u);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = (uint32_t)total;
    return HTTPS_ANSWERED;
}

static https_outcome club_history_serve(void *context, const https_exchange *call, https_reply *reply) {
    uint32_t *calls = context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) return club_history_answer(call, reply);
    *calls += 1u;
    return HTTPS_UNREACHABLE;
}

static bool club_history_credentials(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_history_text, sizeof club_history_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=caller01@example.org\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr,
                           club_history_creds);
    if (written <= 0 || (size_t)written >= sizeof club_history_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){club_history_text, (size_t)written}, 0600) ==
           PORTS_KFS_OK;
}

static void club_history_use(const root_config *root) {
    club_sim_host.config.root = root;
    club_sim_host.job.config = root;
}

static const hostsim_serve_ops club_history_serve_ops = {.serve = club_history_serve};

static bool club_history_start(const root_config *first) {
    const root_config *root = club_sim_root(0);
    uint32_t blob_bytes = (uint32_t)hostsim_push_mark(root) + 16777216u;
    hostsim_config given = {.root = root, .serve = &club_history_serve_ops, .serve_context = &club_history_calls,
                            .blobs = {club_history_blobs, sizeof club_history_blobs, blob_bytes}};
    size_t need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    club_history_calls = 0;
    if (need == 0u || need > sizeof club_history_blobs) return false;
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    club_history_use(first);
    return club_history_credentials() && hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static void club_history_count_venue(club_history_tally *tally, const rawfile_record *rec) {
    if (rec->system != CLUB_VENUE + 1u) return;
    if (rec->head.kind == CALENDAR_EVENT_SET) tally->venue_sets++;
    if (rec->head.kind == CALENDAR_EVENT_IMAGES_SET) tally->venue_images++;
}

static bool club_history_count(void *context, const rawfile_record *rec) {
    club_history_tally *tally = context;
    club_history_count_venue(tally, rec);
    if (rec->system != CLUB_POSTING + 1u) return true;
    if (rec->head.kind >= POSTING_FOREIGN_CALENDAR_EVENT_SET &&
        rec->head.kind <= POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET) {
        tally->posting[rec->head.kind - POSTING_FOREIGN_CALENDAR_EVENT_SET]++;
    }
    if (rec->head.kind == EDITORIAL_POST_DRAFTED) tally->drafted++;
    if (rec->head.kind == EDITORIAL_EDIT_WANTED) tally->edited++;
    if (rec->head.kind == EDITORIAL_WITHDRAW_WANTED) tally->withdrawn++;
    if (rec->head.kind == CHANNELS_OUTCALL_REQUEST) tally->outcalls++;
    return true;
}

static bool club_history_tally_now(void) {
    memset(&club_history_seen, 0, sizeof club_history_seen);
    return hostsim_records(&club_sim_host, club_history_count, &club_history_seen) == RAWFILE_OK;
}

static bool club_history_go_to(const root_config *root) {
    if (!club_sim_stopped() || !club_history_tally_now()) return false;
    club_history_use(root);
    return club_sim_again();
}

static bool club_history_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = system, .kind = kind, .len = len, .payload = payload};
    return evhost_push(&club_sim_host.memory.host, &input) == EVHOST_OK &&
           hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING && hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static void club_history_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[15] = (uint8_t)(number & 0xFFu);
}

static bool club_history_wait(uint64_t millis) {
    return hostsim_run_for(&club_sim_host, millis) == HOSTSIM_RUNNING && hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static bool club_history_pull(uint32_t part) {
    club_history_part = part;
    return club_history_wait(CLUB_HISTORY_PULL_MS);
}

static bool club_history_channel(void) {
    editorial_channel_set channel = {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 4};
    memcpy(club_history_room, &channel, sizeof channel);
    memcpy(club_history_room + sizeof channel, "chan", 4);
    return club_history_push(CLUB_POSTING, EDITORIAL_CHANNEL_SET, club_history_room, sizeof channel + 4);
}

static bool club_history_route(void) {
    editorial_route_set route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}};
    return club_history_push(CLUB_POSTING, EDITORIAL_ROUTE_SET, &route, sizeof route);
}

static void club_history_check_facts(ctest_t *test) {
    static const uint32_t wanted[CLUB_HISTORY_FACTS] = {104, 103, 103, 1, 33, 33, 33};
    for (uint32_t index = 0; index < CLUB_HISTORY_FACTS; index++) {
        CHECK_EQ_U64(test, club_history_seen.posting[index], wanted[index]);
    }
    CHECK_EQ_U64(test, club_history_seen.venue_images, wanted[CLUB_HISTORY_FACTS - 1]);
}

static void club_history_check_silent(ctest_t *test, uint32_t drafted) {
    CHECK_EQ_U64(test, club_history_seen.drafted, drafted);
    CHECK_EQ_U64(test, club_history_seen.edited, 0);
    CHECK_EQ_U64(test, club_history_seen.withdrawn, 0);
    CHECK_EQ_U64(test, club_history_seen.outcalls, 0);
    CHECK_EQ_U64(test, club_history_calls, 0);
}

static bool club_history_whole(const drafting_state *state, uint32_t number) {
    uint8_t event_id[16];
    const drafting_event *event;
    club_history_id(event_id, number);
    event = drafting_event_find(state, event_id);
    if (event == NULL || event->has_core == 0 || event->name_len == 0 || event->slug_len == 0) return false;
    return event->has_content != 0 && event->has_tickets != 0 && event->has_images != 0;
}

static void club_history_check_upcoming(ctest_t *test) {
    uint32_t bytes = 0;
    const drafting_state *state = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.drafting", &bytes);
    uint8_t event_id[16];
    CHECK(test, state != NULL);
    if (state == NULL) return;
    for (uint32_t number = CLUB_HISTORY_FIRST_UPCOMING; number <= CLUB_HISTORY_EVENTS; number++) {
        CHECK(test, club_history_whole(state, number));
    }
    club_history_id(event_id, CLUB_HISTORY_REMOVED);
    CHECK(test, drafting_event_find(state, event_id) == NULL);
}

static void club_history_check_posts(ctest_t *test) {
    uint32_t bytes = 0;
    const posts_state *posts = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.posts", &bytes);
    uint8_t event_id[16];
    uint8_t post_id[16];
    CHECK(test, posts != NULL);
    for (uint32_t number = 1; posts != NULL && number <= CLUB_HISTORY_LATER; number++) {
        bool wanted = number >= CLUB_HISTORY_FIRST_UPCOMING && number % 2u != 0 && number != CLUB_HISTORY_CANCELLED;
        club_history_id(event_id, number);
        CHECK(test, drafting_post_id(event_id, 1, "en", post_id));
        CHECK_EQ_U64(test, posts_find(posts, post_id) != NULL, wanted);
    }
}

static bool club_history_write(void) {
    if (!club_history_start(club_six_root())) return false;
    if (!club_history_pull(1) || !club_history_pull(2)) return false;
    return club_history_go_to(&club_history_plain.root) && club_history_pull(3);
}

static bool club_history_ask(void) {
    return club_history_channel() && club_history_route() && club_history_wait(CLUB_HISTORY_MINUTE_MS);
}

static void club_history_open_this_build(ctest_t *test) {
    CHECK(test, club_history_go_to(club_sim_root(0)));
    CHECK_EQ_U64(test, club_history_seen.venue_sets, 104);
    CHECK_EQ_U64(test, club_history_seen.posting[0], 1);
    CHECK(test, club_history_wait(CLUB_HISTORY_MINUTE_MS));
    club_history_check_upcoming(test);
    CHECK(test, club_history_go_to(club_sim_root(0)));
    club_history_check_facts(test);
    club_history_check_silent(test, 0);
}

static void club_history_t_old_events_reach_posting_once_and_draft_only_when_asked(ctest_t *test) {
    club_history_make(&club_history_plain);
    CHECK(test, club_history_write());
    club_history_open_this_build(test);
    CHECK(test, club_history_ask());
    club_history_check_posts(test);
    CHECK(test, club_history_go_to(club_sim_root(0)));
    CHECK(test, club_history_wait(CLUB_HISTORY_PULL_MS));
    club_history_check_posts(test);
    CHECK(test, club_sim_stopped() && club_history_tally_now());
    club_history_check_facts(test);
    club_history_check_silent(test, 16);
}

CTEST_SUITE("club_posting_history",
            {"old_events_reach_posting_once_and_draft_only_when_asked",
             club_history_t_old_events_reach_posting_once_and_draft_only_when_asked})
