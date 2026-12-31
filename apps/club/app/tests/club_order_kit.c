#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "lib/base/core/narrow.h"
#include "systems/posting/foreign/posting_foreign.h"

enum { CLUB_ORDER_ROOM = 4096, CLUB_ORDER_BLOBS = 201326592, CLUB_ORDER_BODY = 4096, CLUB_ORDER_KEPT = 8 };

static char club_order_text[CLUB_ORDER_ROOM];
static char club_order_bodies[CLUB_ORDER_KEPT][CLUB_ORDER_BODY];
static uint32_t club_order_calls;
static _Alignas(16) unsigned char club_order_blobs[CLUB_ORDER_BLOBS];

static const char club_order_sent_answer[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char club_order_creds[] =
    "ACCESS_MODE=enforce\nCLUB_OWNERS=caller01@example.org\n"
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "TELEGRAM_BOT_TOKEN=fake-posting-token-001\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n";

void club_order_make_unflagged(club_order_version *made) {
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) {
        ev_route *route = &made->routes[index];
        *route = club_application.routes[index];
        if (route->from == CLUB_VENUE && route->into == CLUB_POSTING &&
            route->into_kind <= POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET) route->backfill = false;
    }
    made->root = *club_sim_root(0);
    made->host = club_host;
    made->application = club_application;
    made->application.routes = made->routes;
    made->host.application = &made->application;
    made->root.host = &made->host;
    made->root.check = NULL;
}

static void club_order_keep_body(core_str_t body) {
    size_t length = body.len < CLUB_ORDER_BODY - 1u ? body.len : CLUB_ORDER_BODY - 1u;
    if (club_order_calls >= CLUB_ORDER_KEPT) return;
    if (length > 0) memcpy(club_order_bodies[club_order_calls], body.ptr, length);
    club_order_bodies[club_order_calls][length] = '\0';
}

static https_outcome club_order_serve(void *context, const https_exchange *call, https_reply *reply) {
    (void)context;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return club_order_world_answer(call, reply);
    }
    club_order_keep_body(call->wire->body);
    club_order_calls++;
    if (sizeof club_order_sent_answer - 1u > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_order_sent_answer, sizeof club_order_sent_answer - 1u);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = sizeof club_order_sent_answer - 1u;
    return HTTPS_ANSWERED;
}

static bool club_order_append(size_t *used, core_str_t text) {
    if (text.len >= sizeof club_order_text - *used) return false;
    memcpy(club_order_text + *used, text.ptr, text.len);
    *used += text.len;
    club_order_text[*used] = '\0';
    return true;
}

static bool club_order_setting(size_t *used, const char *name, const char *setting) {
    return club_order_append(used, core_str_from_cstr(name)) && club_order_append(used, hostsim_setting(setting)) &&
           club_order_append(used, core_str_from_cstr("\n"));
}

static bool club_order_credentials(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    size_t used = 0;
    if (!club_order_setting(&used, "ACCESS_ISSUER=", "issuer")) return false;
    if (!club_order_setting(&used, "ACCESS_AUDIENCE=", "audience")) return false;
    if (!club_order_setting(&used, "ACCESS_READER_CLIENT_ID=", "reader_client_id")) return false;
    if (!club_order_append(&used, core_str_from_cstr(club_order_creds))) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){club_order_text, used}, 0600) ==
           PORTS_KFS_OK;
}

static void club_order_use(const root_config *root) {
    club_sim_host.config.root = root;
    club_sim_host.job.config = root;
}

static bool club_order_blob_bytes(const root_config *root, uint32_t *bytes) {
    uint64_t mark = hostsim_push_mark(root);
    return mark <= UINT32_MAX && core_narrow_u32(mark + 16777216u, bytes);
}

static const hostsim_serve_ops club_order_serve_ops = {.serve = club_order_serve};

bool club_order_start(const root_config *first) {
    const root_config *root = club_sim_root(0);
    hostsim_config given = {.root = root, .serve = &club_order_serve_ops};
    uint32_t blob_bytes = 0;
    size_t need;
    club_order_calls = 0;
    club_order_world_clear();
    memset(club_order_bodies, 0, sizeof club_order_bodies);
    if (!club_order_blob_bytes(root, &blob_bytes)) return false;
    given.blobs = (hostsim_place){club_order_blobs, sizeof club_order_blobs, blob_bytes};
    need = simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes);
    if (need == 0u || need > sizeof club_order_blobs) return false;
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    club_order_use(first);
    return club_order_credentials() && hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

bool club_order_go_to(const root_config *root) {
    if (hostsim_running(&club_sim_host) && !club_sim_stopped()) return false;
    club_order_use(root);
    return club_sim_again();
}

bool club_order_die_opening(const root_config *root, uint64_t point) {
    if (hostsim_running(&club_sim_host) && !club_sim_stopped()) return false;
    int32_t code;
    club_order_use(root);
    if (!club_sim_die_at(point)) return false;
    code = hostsim_start(&club_sim_host);
    if (code == HOSTSIM_RUNNING) code = hostsim_settle(&club_sim_host);
    if (code == HOSTSIM_RUNNING) code = hostsim_stop(&club_sim_host);
    return club_disk_revive() && code != HOSTSIM_RUNNING;
}

int64_t club_order_wall(void) {
    return hostsim_wall_ms(&club_sim_host) / 1000;
}

bool club_order_wait(uint64_t seconds) {
    return hostsim_run_for(&club_sim_host, seconds * 1000u) == HOSTSIM_RUNNING &&
           hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

uint32_t club_order_sends(void) {
    return club_order_calls;
}

bool club_order_sent_names(uint32_t number) {
    char name[16];
    (void)snprintf(name, sizeof name, "Night %02u", (unsigned)number);
    return club_order_calls == 1u && strstr(club_order_bodies[0], name) != NULL;
}
