#include "lib/base/core/narrow.h"
#include "lib/edge/dooradd/tests/dooradd_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/fmt/personseal/personseal.h"
#include "lib/mod/members/catalog/members_rules.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/sim/testfit/testfit.h"

const int64_t dooradd_kit_now = INT64_C(1767225600000000);
const char dooradd_kit_ada[] = "ada@example.org";
const char dooradd_kit_cyd[] = "cyd@example.org";
const char dooradd_kit_ben[] = "ben@example.org";

enum { PHONES = 4, LINK_START = 38, DIGEST_FILL = 0x44, BROWSER_FILL = 0x77 };

static const char door_address[] = "door.example";
static const char door_origin[] = "https://door.example";
static dooradd_kit_world world_now;

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void seal_key(const personseal_label *label, uint8_t key[PERSONSEAL_KEY_BYTES]) {
    memset(key, label->key_sort, PERSONSEAL_KEY_BYTES);
    key[0] = testfit_low_u8(label->key_number);
}

static bool sealed(void *context, personseal_label *label, core_str_t text, personseal_room *room) {
    dooradd_kit_world *world = context;
    uint8_t key[PERSONSEAL_KEY_BYTES];
    uint8_t nonce[PERSONSEAL_NONCE_BYTES] = {0};
    world->seals++;
    nonce[0] = testfit_low_u8(world->seals);
    label->key_version = world->version_moves ? testfit_low_u8(world->seals) : 1u;
    seal_key(label, key);
    return !world->seal_fails && personseal_seal((personseal_key){key, nonce}, label, text, room) == PERSONSEAL_OK;
}

static bool opened(void *context, const personseal_label *label, core_str_t text, personseal_room *room) {
    const dooradd_kit_world *world = context;
    uint8_t key[PERSONSEAL_KEY_BYTES];
    seal_key(label, key);
    return !world->seal_fails && personseal_open(key, label, text, room) == PERSONSEAL_OK;
}

static bool marked(void *context, core_str_t address, dooradd_marks *marks) {
    static const uint16_t numbers[] = {DOORADD_KIT_OLDER_KEY, DOORADD_KIT_DIGEST_KEY};
    const dooradd_kit_world *world = context;
    bool made = true;
    marks->count = 0;
    for (size_t index = world->two_digests ? 0u : 1u; index < 2; index++) {
        uint8_t key[PERSONSEAL_KEY_BYTES];
        dooradd_mark_row *row = &marks->rows[marks->count];
        memset(key, DIGEST_FILL + numbers[index] - DOORADD_KIT_DIGEST_KEY, sizeof key);
        row->number = numbers[index];
        made = personseal_digest(key, address, row->digest) && made;
        marks->count++;
    }
    return made;
}

static void owner_listed(dooradd_kit_world *world, const char *address) {
    dooradd_marks marks = {0};
    require(marked(world, core_str_from_cstr(address), &marks));
    memcpy(world->owners.rows[world->owners.count].address_digest, marks.rows[0].digest, PEOPLE_DIGEST_BYTES);
    world->owners.count++;
}

void dooradd_kit_random(dooradd_kit_world *world, uint8_t first) {
    for (size_t index = 0; index < sizeof world->random; index++) {
        world->random[index] = testfit_low_u8((int64_t)(first + index));
    }
}

static void phones_ready(dooradd_kit_world *world) {
    size_t phone = 0;
    passkeysim_init(&world->phones, 1345);
    for (size_t index = 0; index < PHONES; index++) {
        require(passkeysim_add(&world->phones, PASSKEYSIM_SYNCED, &phone) == PASSKEYSIM_OK);
    }
}

dooradd_kit_world *dooradd_kit_same(void) { return &world_now; }

dooradd_kit_world *dooradd_kit_fresh(void) {
    dooradd_kit_world *world = &world_now;
    memset(world, 0, sizeof *world);
    world->setup = (dooradd_setup){.address = core_str_from_cstr(door_address), .origin = core_str_from_cstr(door_origin),
                                   .owners = &world->owners, .members = &world->members, .invites = &world->invites,
                                   .keys = &world->keys, .sessions = &world->sessions, .acts = &world->acts,
                                   .seals = {sealed, opened, marked, world}, .numbers = &world->numbers};
    memset(world->browser, BROWSER_FILL, sizeof world->browser);
    dooradd_kit_random(world, 0);
    world->request = (doortalk_request){.browser = world->browser, .random = world->random, .now_us = dooradd_kit_now};
    world->owners.digest_key = DOORADD_KIT_DIGEST_KEY;
    world->next_act = DOORADD_KIT_FIRST_ACT;
    owner_listed(world, dooradd_kit_ada);
    owner_listed(world, dooradd_kit_cyd);
    phones_ready(world);
    return world;
}

static void logged(dooradd_kit_world *world) {
    const doortalk_result *result = &world->memory.result;
    for (size_t index = 0; index < result->event_count; index++) {
        const doortalk_event *event = &result->events[index];
        uint32_t bytes = 0;
        require(core_narrow_u32(event->bytes, &bytes));
        require(event->bytes <= sizeof world->log - world->log_bytes);
        require(evcat_layout(event->entry, event->payload, bytes) == EVCAT_VALID);
        require(evcat_values(event->entry, event->payload, bytes) == EVCAT_VALID);
        memcpy(world->log + world->log_bytes, event->payload, event->bytes);
        world->log_bytes += event->bytes;
    }
}

uint16_t dooradd_kit_begin(dooradd_kit_world *world, const char *body) {
    world->request.body = core_str_from_cstr(body);
    dooradd_begin(&world->setup, &world->request, &world->memory);
    logged(world);
    return world->memory.result.status;
}

static void put_text(core_buf_t *out, const char *text) { core_buf_put_str(out, core_str_from_cstr(text)); }

static void put_bytes(core_buf_t *out, const char *name, const void *bytes, size_t size) {
    static char text[2 * DOORTALK_TEXT_ROOM];
    put_text(out, name);
    core_buf_put(out, text, doortalk_text(bytes, size, text));
}

uint16_t dooradd_kit_begin_code(dooradd_kit_world *world, const char *address, const char *signs) {
    core_buf_t out;
    require(core_buf_init(&out, world->body, sizeof world->body));
    put_text(&out, "{\"way\":\"code\",\"address\":\"");
    put_text(&out, address);
    put_text(&out, "\",\"code\":\"");
    put_text(&out, signs);
    put_text(&out, "\"}");
    return dooradd_kit_begin(world, core_buf_cstr(&out));
}

uint16_t dooradd_kit_begin_link(dooradd_kit_world *world) {
    core_buf_t out;
    require(core_buf_init(&out, world->body, sizeof world->body));
    put_text(&out, "{\"way\":\"invite\",\"code\":\"");
    core_buf_put(&out, world->memory.result.answer + LINK_START + 1, DOORTALK_TOKEN_SIGNS);
    put_text(&out, "\"}");
    return dooradd_kit_begin(world, core_buf_cstr(&out));
}

uint16_t dooradd_kit_invite(dooradd_kit_world *world, uint32_t person, const char *body) {
    world->request.body = core_str_from_cstr(body);
    world->request.person = person;
    dooradd_invite(&world->setup, &world->request, &world->memory);
    world->request.person = 0;
    logged(world);
    return world->memory.result.status;
}

passkeysim_code dooradd_kit_make(dooradd_kit_world *world, size_t phone, passkeysim_fault fault) {
    const doortalk_table *table = &world->memory.table;
    passkeysim_request request = {.address = world->setup.address, .origin = world->setup.origin,
                                  .challenge_size = PASSKEYCHECK_CHALLENGE_BYTES, .fault = fault};
    require(table->count > 0);
    request.challenge = table->rows[table->count - 1u].challenge;
    return passkeysim_make(&world->phones, phone, &request, &world->sent);
}

uint16_t dooradd_kit_finish(dooradd_kit_world *world, const char *name) {
    const passkeysim_answer *sent = &world->sent;
    core_buf_t out;
    require(core_buf_init(&out, world->body, sizeof world->body));
    put_bytes(&out, "{\"id\":\"", sent->id, sizeof sent->id);
    put_bytes(&out, "\",\"clientData\":\"", sent->client, sent->client_size);
    put_bytes(&out, "\",\"authData\":\"", sent->device, sent->device_size);
    put_text(&out, "\",\"name\":\"");
    put_text(&out, name);
    put_text(&out, "\"}");
    world->request.body = core_buf_str(&out);
    dooradd_finish(&world->setup, &world->request, &world->memory);
    logged(world);
    return world->memory.result.status;
}

static people_lists lists_of(const dooradd_kit_world *world) {
    return (people_lists){.members = &world->members, .invites = &world->invites, .owners = &world->owners};
}

static void fold_person(dooradd_kit_world *world, const uint8_t *payload) {
    people_person *row = &world->members.rows[world->members.count];
    people_lists lists = lists_of(world);
    people_person_added event;
    memcpy(&event, payload, sizeof event);
    require(people_may_come(&lists, &event, world->request.now_us) == PEOPLE_ALLOWED);
    *row = (people_person){.person = event.person, .address_bytes = event.address_bytes, .name_bytes = event.name_bytes,
                           .digest_key = event.digest_key, .held = event.held, .seal_version = event.seal_version};
    memcpy(row->address_digest, event.address_digest, sizeof row->address_digest);
    memcpy(row->address, payload + sizeof event, event.address_bytes);
    memcpy(row->name, payload + sizeof event + event.address_bytes, event.name_bytes);
    world->members.count++;
    world->members.last = event.person;
    for (uint32_t index = 0; index < world->invites.count; index++) {
        if (event.invite != 0u && world->invites.rows[index].invite == event.invite) {
            world->invites.count--;
            world->invites.rows[index] = world->invites.rows[world->invites.count];
        }
    }
}

static void fold_owner(dooradd_kit_world *world, const uint8_t *payload) {
    people_lists lists = lists_of(world);
    people_owner_accepted event;
    memcpy(&event, payload, sizeof event);
    require(people_may_own(&lists, event.person, event.how) == PEOPLE_ALLOWED);
    for (uint32_t index = 0; index < world->members.count; index++) {
        if (world->members.rows[index].person == event.person) {
            world->members.rows[index].owner = 1u;
        }
    }
}

static people_invite *invite_place(dooradd_kit_world *world, const people_invite_made *event) {
    people_address address = {event->address_digest, event->digest_key};
    const people_invite *older = people_invite_at(&world->invites, address);
    if (older != NULL) {
        return &world->invites.rows[older - world->invites.rows];
    }
    world->invites.count++;
    return &world->invites.rows[world->invites.count - 1u];
}

static void fold_invite(dooradd_kit_world *world, const uint8_t *payload) {
    people_lists lists = lists_of(world);
    people_invite *row;
    people_invite_made event;
    memcpy(&event, payload, sizeof event);
    require(people_may_invite(&lists, &event, world->request.now_us) == PEOPLE_ALLOWED);
    row = invite_place(world, &event);
    *row = (people_invite){.until_us = event.until_us, .invite = event.invite, .by_person = event.by_person,
                           .address_bytes = event.address_bytes, .name_bytes = event.name_bytes,
                           .digest_key = event.digest_key, .held = event.held, .seal_version = event.seal_version};
    memcpy(row->code_digest, event.code_digest, sizeof row->code_digest);
    memcpy(row->address_digest, event.address_digest, sizeof row->address_digest);
    memcpy(row->address, payload + sizeof event, event.address_bytes);
    memcpy(row->name, payload + sizeof event + event.address_bytes, event.name_bytes);
    world->invites.last = event.invite;
}

static void fold_key(dooradd_kit_world *world, const uint8_t *payload) {
    passkeys_key *row = &world->keys.rows[world->keys.count];
    passkeys_id key_id = {payload + sizeof(passkeys_added), 0};
    passkeys_added event;
    memcpy(&event, payload, sizeof event);
    key_id.length = event.id_bytes;
    require(people_person_of(&world->members, event.person) != NULL && event.key > world->keys.last);
    require(passkeys_may_add(&world->keys, event.person, key_id) == PASSKEYS_ALLOWED);
    memset(row, 0, sizeof *row);
    row->key = event.key;
    row->person = event.person;
    row->counter = event.counter;
    row->flags = event.flags;
    row->id_bytes = event.id_bytes;
    memcpy(row->point_x, event.point_x, sizeof row->point_x);
    memcpy(row->point_y, event.point_y, sizeof row->point_y);
    memcpy(row->key_id, payload + sizeof event, event.id_bytes);
    world->keys.count++;
    world->keys.last = event.key;
}

static void fold_removed(dooradd_kit_world *world, const uint8_t *payload) {
    passkeys_removed event;
    memcpy(&event, payload, sizeof event);
    for (uint32_t index = 0; index < world->keys.count; index++) {
        if (world->keys.rows[index].key == event.key) {
            world->keys.count--;
            world->keys.rows[index] = world->keys.rows[world->keys.count];
        }
    }
}

static void fold_asked(dooradd_kit_world *world, const uint8_t *payload) {
    acts_open *row = &world->acts.rows[world->acts.count];
    acts_asked event;
    memcpy(&event, payload, sizeof event);
    *row = (acts_open){.act = world->next_act, .until_us = event.until_us, .reference = event.reference,
                       .asker = event.asker, .whose = event.whose, .kind = event.kind, .text_bytes = event.text_bytes,
                       .asker_class = event.asker_class, .asking_part = event.asking_part};
    memcpy(row->subject_digest, event.subject_digest, sizeof row->subject_digest);
    memcpy(row->text, payload + sizeof event, event.text_bytes);
    world->acts.count++;
    dooradd_act_told(world->next_act, &world->memory.result);
    world->next_act++;
}

static void fold_session(dooradd_kit_world *world, const uint8_t *payload) {
    passkeys_session_opened event;
    memcpy(&event, payload, sizeof event);
    require(event.session > world->sessions.last && passkeys_key_of(&world->keys, event.key) != NULL);
    world->sessions.last = event.session;
}

static void fold_ended(dooradd_kit_world *world, const uint8_t *payload) {
    acts_ended event;
    memcpy(&event, payload, sizeof event);
    for (uint32_t index = 0; index < world->acts.count; index++) {
        if (world->acts.rows[index].act == event.act) {
            world->acts.count--;
            world->acts.rows[index] = world->acts.rows[world->acts.count];
            return;
        }
    }
    abort();
}

void dooradd_kit_fold(dooradd_kit_world *world) {
    static const struct {
        const ev_entry *entry;
        void (*fold)(dooradd_kit_world *world, const uint8_t *payload);
    } folds[] = {{&people_person_added_entry, fold_person}, {&people_owner_accepted_entry, fold_owner},
                 {&people_invite_made_entry, fold_invite},  {&passkeys_added_entry, fold_key},
                 {&passkeys_removed_entry, fold_removed},   {&passkeys_session_opened_entry, fold_session},
                 {&acts_asked_entry, fold_asked},           {&acts_ended_entry, fold_ended}};
    const doortalk_result *result = &world->memory.result;
    for (size_t place = 0; place < result->event_count; place++) {
        for (size_t index = 0; index < sizeof folds / sizeof folds[0]; index++) {
            if (result->events[place].entry == folds[index].entry) {
                folds[index].fold(world, result->events[place].payload);
            }
        }
    }
}

dooradd_code_answer dooradd_kit_code(dooradd_kit_world *world, const char *rescue) {
    dooradd_wish wish = {core_str_from_cstr(rescue), world->random, world->request.now_us};
    return dooradd_code_make(&world->setup, &wish, &world->memory, world->signs);
}

void dooradd_kit_yes(dooradd_kit_world *world) {
    acts_open *row = &world->acts.rows[0];
    require(world->acts.count == 1u);
    row->person = row->whose;
    row->agreed_us = world->request.now_us;
    row->until_us = row->agreed_us + INT64_C(600000000);
}

void dooradd_kit_first_owner(dooradd_kit_world *world) {
    require(dooradd_kit_code(world, NULL) == DOORADD_CODE_MADE);
    require(dooradd_kit_begin_code(world, dooradd_kit_ada, world->signs) == DOORTALK_GOOD);
    require(dooradd_kit_make(world, 0, PASSKEYSIM_NO_FAULT) == PASSKEYSIM_OK);
    require(dooradd_kit_finish(world, "Laptop") == DOORTALK_GOOD);
    dooradd_kit_fold(world);
}

static void random_next(dooradd_kit_world *world) {
    uint32_t next = world->random[0] + 1u;
    dooradd_kit_random(world, testfit_low_u8(next));
}

void dooradd_kit_ask_second(dooradd_kit_world *world) {
    core_buf_t out;
    world->request.person = 1;
    random_next(world);
    require(dooradd_kit_begin(world, "{\"way\":\"second\"}") == DOORTALK_GOOD);
    dooradd_kit_fold(world);
    random_next(world);
    require(core_buf_init(&out, world->body, sizeof world->body));
    put_text(&out, "{\"way\":\"second\",\"act\":");
    core_buf_put_u64(&out, world->acts.rows[0].act);
    put_text(&out, "}");
}

void dooradd_kit_second(dooradd_kit_world *world, size_t phone) {
    dooradd_kit_ask_second(world);
    dooradd_kit_yes(world);
    require(dooradd_kit_begin(world, world->body) == DOORTALK_GOOD);
    require(dooradd_kit_make(world, phone, PASSKEYSIM_NO_FAULT) == PASSKEYSIM_OK);
    random_next(world);
    require(dooradd_kit_finish(world, "Phone") == DOORTALK_GOOD);
    dooradd_kit_fold(world);
    world->request.person = 0;
    random_next(world);
}

void dooradd_kit_invited(dooradd_kit_world *world, const char *body, uint8_t random) {
    dooradd_kit_random(world, random);
    require(dooradd_kit_invite(world, 1, body) == DOORTALK_GOOD);
    dooradd_kit_fold(world);
}

static uint32_t digit_of(char digit) {
    static const char digits[] = "0123456789abcdef";
    core_str_t one = {&digit, 1};
    size_t place = core_str_find(core_str_from_cstr(digits), one);
    require(place < sizeof digits - 1u);
    return place & UINT8_MAX;
}

void dooradd_kit_bytes(const char *digits, uint8_t digest[PEOPLE_DIGEST_BYTES]) {
    require(strlen(digits) == (size_t)2 * PEOPLE_DIGEST_BYTES);
    for (size_t index = 0; index < PEOPLE_DIGEST_BYTES; index++) {
        uint8_t byte = 0;
        require(core_narrow_u8(digit_of(digits[2 * index]) * 16u + digit_of(digits[2 * index + 1]), &byte));
        digest[index] = byte;
    }
}

bool dooradd_kit_digest(const uint8_t digest[PEOPLE_DIGEST_BYTES], const char *wanted) {
    uint8_t bytes[PEOPLE_DIGEST_BYTES];
    dooradd_kit_bytes(wanted, bytes);
    return memcmp(digest, bytes, sizeof bytes) == 0;
}

bool dooradd_kit_answered(const dooradd_kit_world *world, const char *wanted) {
    const doortalk_result *result = &world->memory.result;
    return core_str_eq((core_str_t){result->answer, result->answer_bytes}, core_str_from_cstr(wanted));
}

bool dooradd_kit_refused(const dooradd_kit_world *world, uint16_t status) {
    const doortalk_result *result = &world->memory.result;
    return result->status == status && result->event_count == 0u && result->token[0] == '\0' &&
           dooradd_kit_answered(world, "{}");
}

bool dooradd_kit_logged(const dooradd_kit_world *world, core_str_t needle) {
    return core_str_find((core_str_t){(const char *)world->log, world->log_bytes}, needle) != CORE_NPOS;
}

const doortalk_event *dooradd_kit_event(const dooradd_kit_world *world, size_t place, const ev_entry *entry) {
    const doortalk_result *result = &world->memory.result;
    require(place < result->event_count && result->events[place].entry == entry);
    return &result->events[place];
}
