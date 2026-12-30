#include "lib/edge/access/tests/access_door_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"

const char access_door_ana[] = "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
const char access_door_boris[] = "4OHi4-Tl5ufo6err7O3u7_Dx8vP09fb3-Pn6-_z9_v8";
const char access_door_cookie_ana[] = "__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
const char access_door_cookie_boris[] = "__Host-door=4OHi4-Tl5ufo6err7O3u7_Dx8vP09fb3-Pn6-_z9_v8";
const char access_door_local[] = "test-local-credential-0000000001";
const char access_door_second_origin[] = "https://second.example.net";

static const int64_t second_us = INT64_C(1000000);
static const int64_t day_us = INT64_C(86400000000);
static const char address_boris[] = "boris@example.test";
static const char held_ana[] = "sealed-ana";
static const char held_boris[] = "sealed-boris";
static const char local_address[] = "local@localhost";
static const uint8_t digest_ana[PASSKEYS_DIGEST_BYTES] = {
    0x63, 0x0d, 0xcd, 0x29, 0x66, 0xc4, 0x33, 0x66, 0x91, 0x12, 0x54, 0x48, 0xbb, 0xb2, 0x5b, 0x4f,
    0xf4, 0x12, 0xa4, 0x9c, 0x73, 0x2d, 0xb2, 0xc8, 0xab, 0xc1, 0xb8, 0x58, 0x1b, 0xd7, 0x10, 0xdd};
static const uint8_t digest_boris[PASSKEYS_DIGEST_BYTES] = {
    0x94, 0x32, 0xc1, 0xa7, 0xd3, 0x43, 0xfc, 0xfa, 0xcb, 0x16, 0x4b, 0xdc, 0x44, 0xff, 0x71, 0xc1,
    0x28, 0x1c, 0x00, 0x48, 0x86, 0xb1, 0xc4, 0x28, 0x41, 0x90, 0x88, 0xd0, 0x6c, 0xd3, 0x56, 0x1a};

static access_door_world world_now;
static char request_text[ACCESS_DOOR_ROOM];
static unsigned char event_before[EDGEKIT_EVENT_BYTES];
static edgekit_outcome outcome_before;
static edgekit_outcome outcome_shut;

int64_t access_door_now_us(void) { return EDGEKIT_NOW * second_us; }

int64_t access_door_day_us(void) { return day_us; }

bool access_door_is(core_str_t part, const char *wanted) { return core_str_eq(part, core_str_from_cstr(wanted)); }

static const passkeys_sessions *sessions_now(void *context) {
    access_door_world *world = context;
    world->asked++;
    return &world->sessions;
}

static const people_members *members_now(void *context) {
    const access_door_world *world = context;
    return &world->members;
}

static void session_used(void *context, uint32_t session) {
    access_door_world *world = context;
    world->used_calls++;
    world->used_session = session;
}

static size_t address_of(void *context, const people_person *member, char address[EDGE_LOCAL_EMAIL_MAX]) {
    const access_door_world *world = context;
    bool ana = member->person == ACCESS_DOOR_ANA;
    const char *text = ana ? world->address_ana : address_boris;
    size_t len = strlen(text);
    memcpy(address, text, len < EDGE_LOCAL_EMAIL_MAX ? len : EDGE_LOCAL_EMAIL_MAX);
    return ana ? world->address_bytes : len;
}

static void session_added(access_door_world *world, passkeys_session row, const uint8_t digest[PASSKEYS_DIGEST_BYTES]) {
    row.until_us = access_door_now_us() + SESSIONCHECK_LIFE_DAYS * day_us;
    row.kind = PASSKEYS_BROWSER;
    memcpy(row.token_digest, digest, PASSKEYS_DIGEST_BYTES);
    world->sessions.rows[world->sessions.count] = row;
    world->sessions.count++;
}

static void member_added(people_members *members, uint32_t person, const char *held) {
    people_person *row = &members->rows[members->count];
    size_t len = strlen(held);
    row->person = person;
    row->held = PEOPLE_SEALED;
    row->seal_version = 1;
    memcpy(row->address, held, len);
    while (row->address_bytes < len) {
        row->address_bytes++;
    }
    members->count++;
}

void access_door_local_named(access_door_world *world, const char *email) {
    edge_local_entry *entry = &world->table.entries[0];
    size_t len = strlen(email);
    memset(entry->email, 0, sizeof entry->email);
    memcpy(entry->email, email, len);
    entry->email_len = 0;
    while (entry->email_len < len) {
        entry->email_len++;
    }
}

static void local_filled(access_door_world *world) {
    edge_local_entry *entry = &world->table.entries[0];
    memcpy(entry->token, access_door_local, sizeof access_door_local - 1u);
    entry->token_len = sizeof access_door_local - 1u;
    world->table.count = 1;
    access_door_local_named(world, local_address);
}

access_door_world *access_door_fresh(void) {
    access_door_world *world = &world_now;
    memset(world, 0, sizeof *world);
    session_added(world, (passkeys_session){.session = ACCESS_DOOR_SESSION_ANA, .person = ACCESS_DOOR_ANA, .key = ACCESS_DOOR_KEY_ANA}, digest_ana);
    session_added(world, (passkeys_session){.session = ACCESS_DOOR_SESSION_BORIS, .person = ACCESS_DOOR_BORIS, .key = ACCESS_DOOR_KEY_BORIS}, digest_boris);
    member_added(&world->members, ACCESS_DOOR_ANA, held_ana);
    member_added(&world->members, ACCESS_DOOR_BORIS, held_boris);
    local_filled(world);
    world->door = (edge_door){.sessions = sessions_now, .members = members_now, .address = address_of, .used = session_used,
                              .context = world, .origin = core_str_from_cstr(edgekit_origin)};
    world->address_ana = edgekit_email;
    world->address_bytes = strlen(edgekit_email);
    world->variant = EDGEKIT_NORMAL;
    world->verbs = 1;
    world->mode = EDGEKIT_MODE_ENFORCE;
    return world;
}

static void put_text(core_buf_t *out, const char *text) { core_buf_put_str(out, core_str_from_cstr(text)); }

static void put_field(core_buf_t *out, const char *name, const char *value) {
    if (value != NULL) {
        put_text(out, name);
        put_text(out, value);
        put_text(out, "\r\n");
    }
}

static void put_body(core_buf_t *out, const char *body) {
    put_text(out, "Content-Length: ");
    core_buf_put_u64(out, strlen(body));
    put_text(out, "\r\n\r\n");
    put_text(out, body);
}

static size_t request_written(const access_door_ask *ask) {
    core_buf_t out;
    if (!core_buf_init(&out, request_text, sizeof request_text)) {
        abort();
    }
    put_text(&out, ask->line == NULL ? "POST /mcp HTTP/1.1" : ask->line);
    put_text(&out, "\r\nHost: door.example\r\n");
    put_field(&out, "Cf-Access-Jwt-Assertion: ", ask->token);
    put_field(&out, "Cookie: ", ask->cookie);
    put_field(&out, "Origin: ", ask->origin);
    put_field(&out, "Sec-Fetch-Site: ", ask->site);
    put_text(&out, ask->more == NULL ? "" : ask->more);
    put_body(&out, ask->body == NULL ? "{}" : ask->body);
    if (core_buf_overflow(&out)) {
        abort();
    }
    return core_buf_len(&out);
}

static void frame_filled(const access_door_ask *ask) {
    edge_frame *frame = edgekit_frame();
    size_t len = request_written(ask) - world_now.cut;
    memset(frame->bytes, 0, EDGEKIT_READ_BYTES);
    memcpy(frame->bytes, request_text, len);
    frame->len = 0;
    while (frame->len < len) {
        frame->len++;
    }
    if (world_now.now_utc != 0) {
        frame->now_utc = world_now.now_utc;
    }
}

edge_rc access_door_send(const access_door_ask *ask, edgekit_outcome *outcome) {
    edgekit_case item = edgekit_named("post_mcp", EDGEKIT_NONE, world_now.variant, world_now.mode);
    edge_access_config *config = edgekit_config();
    if (!edgekit_build_case(&item)) {
        abort();
    }
    config->origins[1] = core_str_from_cstr(access_door_second_origin);
    config->origin_count = 2;
    config->local = ask->local ? &world_now.table : NULL;
    config->door = ask->shut ? NULL : &world_now.door;
    edgekit_rows()->endpoints[0].verbs = world_now.verbs;
    frame_filled(ask);
    return edgekit_run(outcome);
}

bool access_door_same_shut(access_door_ask ask) {
    edge_rc before;
    ask.shut = false;
    before = access_door_send(&ask, &outcome_before);
    memcpy(event_before, edgekit_event(), sizeof event_before);
    ask.shut = true;
    return before == access_door_send(&ask, &outcome_shut) && outcome_before.returned == outcome_shut.returned && outcome_before.len == outcome_shut.len &&
           memcmp(event_before, edgekit_event(), sizeof event_before) == 0;
}

bool access_door_frame_as_sent(void) {
    const edge_frame *frame = edgekit_frame();
    return frame->len > 0 && memcmp(frame->bytes, request_text, frame->len) == 0;
}
