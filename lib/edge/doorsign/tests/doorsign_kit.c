#include "lib/base/core/narrow.h"
#include "lib/edge/doorsign/tests/doorsign_kit.h"

#include <stdlib.h>
#include <string.h>

const char doorsign_kit_sign_in[] = "{\"for\":\"signin\"}";
const char doorsign_kit_act[] = "{\"for\":\"act\",\"act\":900}";
const char doorsign_kit_text[DOORSIGN_KIT_TEXT_ROOM] = "Give key 5 to program 2.\nUntil 31 January.";
const int64_t doorsign_kit_now = INT64_C(1767225600000000);

static const char door_address[] = "door.example";
static const char door_origin[] = "https://door.example";
static const int64_t hour_us = INT64_C(3600000000);
static const core_str_t beside[] = {{"Key 5: printer", 14}, {"Program 2: mailer", 17}};
static doorsign_kit_world world_now;

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool words_of(void *context, const acts_open *act, doorsign_words *words) {
    const doorsign_kit_world *world = context;
    require(act != NULL);
    words->asker = core_str_from_cstr("an agent");
    words->beside = beside;
    words->beside_count = sizeof beside / sizeof beside[0];
    return !world->words_fail;
}

static passkeycheck_passkey passkey_made(doorsign_kit_world *world, passkeysim_kind kind) {
    static passkeycheck_work work;
    static passkeysim_answer made;
    uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES] = {9};
    passkeysim_request request = {.address = world->setup.address, .origin = world->setup.origin, .challenge = challenge,
                                  .challenge_size = sizeof challenge};
    passkeycheck_question question = {world->setup.address, world->setup.origin, challenge, NULL};
    passkeycheck_answer answer;
    passkeycheck_passkey passkey;
    size_t phone = 0;
    require(passkeysim_add(&world->phones, kind, &phone) == PASSKEYSIM_OK);
    require(passkeysim_make(&world->phones, phone, &request, &made) == PASSKEYSIM_OK);
    answer = (passkeycheck_answer){.client = {made.client, made.client_size}, .device = {made.device, made.device_size}};
    require(passkeycheck_new(&question, &answer, &work, &passkey) == PASSKEYCHECK_OK);
    return passkey;
}

static void key_added(doorsign_kit_world *world, passkeysim_kind kind, uint32_t person) {
    passkeycheck_passkey passkey = passkey_made(world, kind);
    passkeys_key *row = &world->keys.rows[world->keys.count];
    row->key = DOORSIGN_KIT_KEY_SYNCED + world->keys.count;
    row->person = person;
    row->counter = passkey.counter;
    row->flags = passkey.flags;
    row->id_bytes = passkey.id_size;
    memcpy(row->point_x, passkey.key.x, sizeof row->point_x);
    memcpy(row->point_y, passkey.key.y, sizeof row->point_y);
    memcpy(row->key_id, passkey.key_id, passkey.id_size);
    world->keys.count++;
    world->keys.last = row->key;
}

static void act_added(doorsign_kit_world *world) {
    acts_open *act = &world->acts.rows[0];
    act->act = DOORSIGN_KIT_ACT;
    act->until_us = doorsign_kit_now + hour_us;
    act->reference = DOORSIGN_KIT_REFERENCE;
    memset(act->subject_digest, 0xAB, sizeof act->subject_digest);
    act->kind = ACTS_KEY;
    act->asker_class = ACTS_ASKER_AGENT;
    act->asking_part = ACTS_PART_KEYS;
    while (doorsign_kit_text[act->text_bytes] != '\0') {
        act->text[act->text_bytes] = doorsign_kit_text[act->text_bytes];
        act->text_bytes++;
    }
    world->acts.count = 1;
}

static void people_added(doorsign_kit_world *world) {
    world->members.rows[0] = (people_person){.person = DOORSIGN_KIT_ADA, .owner = 1u};
    world->members.rows[1] = (people_person){.person = DOORSIGN_KIT_BEN};
    world->members.count = 2;
    world->members.last = DOORSIGN_KIT_BEN;
    world->sessions.last = DOORSIGN_KIT_LAST_SESSION;
    key_added(world, PASSKEYSIM_SYNCED, DOORSIGN_KIT_ADA);
    key_added(world, PASSKEYSIM_SINGLE, DOORSIGN_KIT_ADA);
    key_added(world, PASSKEYSIM_SYNCED, DOORSIGN_KIT_BEN);
}

static void random_filled(doorsign_kit_world *world) {
    for (size_t index = 0; index < sizeof world->random; index++) {
        world->random[index] = core_at_most_u8(index, DOORTALK_RANDOM_BYTES);
    }
}

doorsign_kit_world *doorsign_kit_fresh(void) {
    doorsign_kit_world *world = &world_now;
    memset(world, 0, sizeof *world);
    world->setup = (doorsign_setup){.address = core_str_from_cstr(door_address), .origin = core_str_from_cstr(door_origin),
                                    .rights = {&world->members, &world->teams, &world->keys}, .sessions = &world->sessions,
                                    .acts = &world->acts, .words = words_of, .context = world,
                                    .numbers = &world->numbers};
    memset(world->browser, 0x77, sizeof world->browser);
    random_filled(world);
    world->request = (doortalk_request){.browser = world->browser, .random = world->random, .now_us = doorsign_kit_now};
    world->user = "";
    passkeysim_init(&world->phones, 1344);
    people_added(world);
    act_added(world);
    return world;
}

uint16_t doorsign_kit_begin(doorsign_kit_world *world, const char *body) {
    world->request.body = core_str_from_cstr(body);
    doorsign_begin(&world->setup, &world->request, &world->memory);
    return world->memory.result.status;
}

passkeysim_code doorsign_kit_touch(doorsign_kit_world *world, size_t phone, passkeysim_fault fault) {
    const doortalk_table *table = &world->memory.table;
    passkeysim_request request = {.address = world->setup.address, .origin = world->setup.origin,
                                  .challenge_size = PASSKEYCHECK_CHALLENGE_BYTES, .fault = fault};
    require(table->count > 0);
    request.challenge = table->rows[table->count - 1u].challenge;
    return passkeysim_touch(&world->phones, phone, &request, &world->sent);
}

static void put_text(core_buf_t *out, const char *text) { core_buf_put_str(out, core_str_from_cstr(text)); }

static void put_bytes(core_buf_t *out, const char *name, const void *bytes, size_t size) {
    static char text[DOORTALK_TEXT_ROOM];
    put_text(out, name);
    core_buf_put(out, text, doortalk_text(bytes, size, text));
}

void doorsign_kit_write_body(doorsign_kit_world *world) {
    const passkeysim_answer *sent = &world->sent;
    core_buf_t out;
    require(core_buf_init(&out, world->body, sizeof world->body - 1u));
    put_bytes(&out, "{\"id\":\"", sent->id, sizeof sent->id);
    put_bytes(&out, "\",\"clientData\":\"", sent->client, sent->client_size);
    put_bytes(&out, "\",\"authData\":\"", sent->device, sent->device_size);
    put_bytes(&out, "\",\"signature\":\"", sent->signature, sent->signature_size);
    put_text(&out, "\",\"user\":\"");
    put_text(&out, world->user);
    put_text(&out, "\"}");
    world->body[core_buf_len(&out)] = '\0';
}

uint16_t doorsign_kit_send(doorsign_kit_world *world) {
    world->request.body = core_str_from_cstr(world->body);
    doorsign_finish(&world->setup, &world->request, &world->memory);
    return world->memory.result.status;
}

uint16_t doorsign_kit_finish(doorsign_kit_world *world) {
    doorsign_kit_write_body(world);
    return doorsign_kit_send(world);
}

void doorsign_kit_ask(doorsign_kit_world *world, const char *body, size_t phone) {
    memset(world->random, 0x5A, sizeof world->random);
    require(doorsign_kit_begin(world, body) == DOORTALK_GOOD);
    require(doorsign_kit_touch(world, phone, PASSKEYSIM_NO_FAULT) == PASSKEYSIM_OK);
    random_filled(world);
}

bool doorsign_kit_answered(const doorsign_kit_world *world, const char *wanted) {
    const doortalk_result *result = &world->memory.result;
    return core_str_eq((core_str_t){result->answer, result->answer_bytes}, core_str_from_cstr(wanted));
}

const doortalk_event *doorsign_kit_event(const doorsign_kit_world *world, size_t place, const ev_entry *entry) {
    const doortalk_result *result = &world->memory.result;
    require(place < result->event_count && result->events[place].entry == entry);
    return &result->events[place];
}

bool doorsign_kit_refused(const doorsign_kit_world *world, passkeys_refused wanted) {
    const doortalk_result *result = &world->memory.result;
    wanted.times = 1u;
    return result->status == DOORTALK_NOT_ACCEPTED && doorsign_kit_answered(world, "{}") && result->event_count == 1u &&
           result->token[0] == '\0' && result->events[0].entry == &passkeys_refused_entry &&
           memcmp(result->events[0].payload, &wanted, sizeof wanted) == 0;
}
