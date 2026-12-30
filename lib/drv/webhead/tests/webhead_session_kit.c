#include "lib/drv/webhead/tests/webhead_session_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <string.h>

const char webhead_kit_ana_signs[] = "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
const char webhead_kit_boris_signs[] = "4OHi4-Tl5ufo6err7O3u7_Dx8vP09fb3-Pn6-_z9_v8";
const char webhead_kit_ana_cookie[] = "Cookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n";
const char webhead_kit_boris_cookie[] = "Cookie: __Host-door=4OHi4-Tl5ufo6err7O3u7_Dx8vP09fb3-Pn6-_z9_v8\r\n";
const char webhead_kit_boris_email[] = "boris@example.test";
const char webhead_kit_own_origin[] = "Origin: https://media.example.com\r\n";
const char webhead_kit_same_site[] = "Sec-Fetch-Site: same-origin\r\n";
const int64_t webhead_kit_end_us = INT64_C(1767592200999999);
const int64_t webhead_kit_kept_end_us = INT64_C(1767505800999999);

static const char SEALED_ANA[] = "sealed-11";
static const char SEALED_BORIS[] = "sealed-12";

static const uint8_t DIGEST_ANA[PASSKEYS_DIGEST_BYTES] = {
    0x63, 0x0d, 0xcd, 0x29, 0x66, 0xc4, 0x33, 0x66, 0x91, 0x12, 0x54, 0x48, 0xbb, 0xb2, 0x5b, 0x4f,
    0xf4, 0x12, 0xa4, 0x9c, 0x73, 0x2d, 0xb2, 0xc8, 0xab, 0xc1, 0xb8, 0x58, 0x1b, 0xd7, 0x10, 0xdd};
static const uint8_t DIGEST_BORIS[PASSKEYS_DIGEST_BYTES] = {
    0x94, 0x32, 0xc1, 0xa7, 0xd3, 0x43, 0xfc, 0xfa, 0xcb, 0x16, 0x4b, 0xdc, 0x44, 0xff, 0x71, 0xc1,
    0x28, 0x1c, 0x00, 0x48, 0x86, 0xb1, 0xc4, 0x28, 0x41, 0x90, 0x88, 0xd0, 0x6c, 0xd3, 0x56, 0x1a};

static webhead_session_world world_state;

static void kit_used(void *context, uint32_t session) {
    webhead_session_world *world = context;
    world->used_calls++;
    world->used_session = session;
}

static bool kit_address(void *context, const people_person *member, webhead_room *room) {
    webhead_session_world *world = context;
    const char *text = member->person == WEBHEAD_KIT_ANA_PERSON ? world->ana_address : webhead_kit_boris_email;
    size_t len = strlen(text);
    world->address_calls++;
    if (!world->address_ok) return false;
    room->len = world->use_len_override ? world->len_override : len;
    if (room->len <= room->cap && len <= room->cap) memcpy(room->bytes, text, len);
    return true;
}

static void kit_add_session(passkeys_sessions *sessions, uint32_t session, uint32_t person, const uint8_t digest[PASSKEYS_DIGEST_BYTES]) {
    passkeys_session *row = &sessions->rows[sessions->count];
    row->until_us = webhead_kit_end_us;
    row->session = session;
    row->person = person;
    row->kind = PASSKEYS_BROWSER;
    memcpy(row->token_digest, digest, PASSKEYS_DIGEST_BYTES);
    sessions->count++;
    sessions->last = session;
}

static void kit_add_member(people_members *members, uint32_t person, const char *sealed) {
    people_person *row = &members->rows[members->count];
    size_t len = strlen(sealed);
    row->person = person;
    row->held = PEOPLE_SEALED;
    row->seal_version = WEBHEAD_KIT_SEAL_VERSION;
    row->address_bytes = testfit_u16(len);
    memcpy(row->address, sealed, len);
    members->count++;
    members->last = person;
}

webhead_session_world *webhead_session_kit_fresh(void) {
    webhead_session_world *world = &world_state;
    memset(world, 0, sizeof *world);
    kit_add_session(&world->sessions, WEBHEAD_KIT_ANA_SESSION, WEBHEAD_KIT_ANA_PERSON, DIGEST_ANA);
    kit_add_session(&world->sessions, WEBHEAD_KIT_BORIS_SESSION, WEBHEAD_KIT_BORIS_PERSON, DIGEST_BORIS);
    kit_add_member(&world->members, WEBHEAD_KIT_ANA_PERSON, SEALED_ANA);
    kit_add_member(&world->members, WEBHEAD_KIT_BORIS_PERSON, SEALED_BORIS);
    world->site = (webhead_site){.origin = core_str_from_cstr(mediakit_origin), .token = mediakit_site()->token};
    world->setup = (sessioncheck_setup){.sessions = &world->sessions, .members = &world->members, .used = kit_used, .used_context = world};
    world->wire = (webhead_sessions){.setup = &world->setup, .address = kit_address, .address_context = world};
    world->address_ok = true;
    world->ana_address = mediakit_email;
    return world;
}

webhead_signer webhead_session_kit_signer(webhead_session_world *world, int64_t now_utc, bool with_sessions) {
    return (webhead_signer){.site = &world->site, .keys = mediakit_keys(), .now_utc = now_utc, .scratch = world->scratch,
                            .scratch_cap = sizeof world->scratch, .result = &world->result,
                            .sessions = with_sessions ? &world->wire : NULL};
}

void webhead_session_kit_prepare(webhead_session_world *world, size_t email_cap) {
    world->person = (webhead_person){.email = world->email, .email_cap = email_cap, .email_len = 99, .viewer = true};
    memset(world->email, 'x', sizeof world->email);
    memset(&world->result, 7, sizeof world->result);
    memset(world->scratch, 7, sizeof world->scratch);
}

uint16_t webhead_session_kit_ask(webhead_session_world *world, const webhead_fields *fields, const webhead_asked *asked, size_t email_cap) {
    webhead_signer signer = webhead_session_kit_signer(world, MEDIAKIT_NOW, true);
    webhead_session_kit_prepare(world, email_cap);
    return webhead_person_check(fields, &signer, asked, &world->person);
}

bool webhead_session_kit_viewer(webhead_session_world *world) {
    edgetoken_input_t input = {.token = core_str_from_cstr(mediakit_service_token), .keys = mediakit_keys(),
                               .config = &mediakit_site()->token, .now_utc = MEDIAKIT_NOW};
    if (edgetoken_run(&input, world->scratch, sizeof world->scratch, &world->result) != EDGETOKEN_OK) return false;
    if (world->result.identity != EDGETOKEN_IDENTITY_SERVICE || world->result.client_id_len == 0) return false;
    memcpy(world->viewer_buf, world->result.client_id, world->result.client_id_len);
    world->viewer = (core_str_t){.ptr = world->viewer_buf, .len = world->result.client_id_len};
    world->site.viewer = &world->viewer;
    return true;
}

bool webhead_session_kit_all_zero(const void *data, size_t len) {
    const unsigned char *bytes = data;
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}
