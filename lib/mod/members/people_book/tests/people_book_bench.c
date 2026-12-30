#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/members/people_book/tests/people_book_bench.h"
#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 131072, JOURNAL_BYTES = 8388608, STEP_BYTES = 65536, RECORD_BYTES = 640, ACTS_FROM = 5000 };

const int64_t people_bench_t0 = 1798106400000000;
const int64_t people_bench_week_us = (int64_t)PEOPLE_BENCH_DAY_S * PEOPLE_BENCH_SECOND * 7;

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(16) people_book_scratch bench_scratch;
static people_book_state bench_state;
static evtest_kit kit;
static int64_t now_us;
static uint64_t last_act;

static const ev_entry *const bench_entries[] = {
    &people_owners_set_entry, &people_owner_accepted_entry, &people_person_added_entry, &people_person_removed_entry,
    &people_team_joined_entry, &people_team_left_entry, &people_invite_made_entry, &people_invite_ended_entry,
    &people_person_sealed_entry, &people_invite_sealed_entry, &acts_accepted_entry, &acts_ended_entry,
    &caller_ask_sealed_entry, &caller_known_sealed_entry, &caller_refused_sealed_entry, &caller_gone_entry,
    &clock_tick_entry, &clock_wake_entry};
static const ev_catalog *const bench_libraries[] = {&people_library, &acts_library, &caller_library, &clock_library};
static const ev_catalog bench_catalog = {.name = "bench.work", .scope = 1, .entries = bench_entries,
                                         .entry_count = sizeof bench_entries / sizeof bench_entries[0],
                                         .libraries = bench_libraries, .library_count = 4};
static const ev_instance bench_instance = {.module = &people_book_module, .state = &bench_state, .state_bytes = sizeof bench_state};
static const ev_subsystem bench_subsystem = {
    .name = "work", .catalog = &bench_catalog, .instances = &bench_instance, .instance_count = 1};
static const ev_kind_ref bench_inputs[] = {
    {.kind = PEOPLE_BENCH_OWNERS_SET, .entry = &people_owners_set_entry},
    {.kind = PEOPLE_BENCH_OWNER_ACCEPTED, .entry = &people_owner_accepted_entry},
    {.kind = PEOPLE_BENCH_PERSON_ADDED, .entry = &people_person_added_entry},
    {.kind = PEOPLE_BENCH_PERSON_REMOVED, .entry = &people_person_removed_entry},
    {.kind = PEOPLE_BENCH_TEAM_JOINED, .entry = &people_team_joined_entry},
    {.kind = PEOPLE_BENCH_TEAM_LEFT, .entry = &people_team_left_entry},
    {.kind = PEOPLE_BENCH_INVITE_MADE, .entry = &people_invite_made_entry},
    {.kind = PEOPLE_BENCH_INVITE_ENDED, .entry = &people_invite_ended_entry},
    {.kind = PEOPLE_BENCH_PERSON_SEALED, .entry = &people_person_sealed_entry},
    {.kind = PEOPLE_BENCH_INVITE_SEALED, .entry = &people_invite_sealed_entry},
    {.kind = PEOPLE_BENCH_ACT_ACCEPTED, .entry = &acts_accepted_entry},
    {.kind = PEOPLE_BENCH_ACT_ENDED, .entry = &acts_ended_entry},
    {.kind = PEOPLE_BENCH_ASK, .entry = &caller_ask_sealed_entry},
    {.kind = PEOPLE_BENCH_TICK, .entry = &clock_tick_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *time_us = context;
    people_open open = {.members = evtest_state(bench, "members.members", NULL), .invites = evtest_state(bench, "members.invites", NULL),
                        .agreed = evtest_state(bench, "members.agreed", NULL), .run = evtest_state(bench, "members.run", NULL)};
    clockwake_need need = people_book_need(&open, time_known ? *time_us : INT64_MIN);
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config bench_need_config = {
    .need = bench_need, .context = &now_us, .wake_selector = "members.run",
    .wake_offset = offsetof(people_run, wake_s), .tick_kind = PEOPLE_BENCH_TICK, .wake_kind = PEOPLE_BENCH_WAKE};

bool people_book_bench_open(bool judge_wakes) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "members.book",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = &bench_scratch,
                            .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = judge_wakes ? &bench_need_config : NULL};
    memset(&bench_state, 0, sizeof bench_state);
    now_us = people_bench_t0;
    last_act = ACTS_FROM;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && people_book_bench_start(1);
}

bool people_book_bench_open_with_anna(void) {
    return people_book_bench_open(false) && people_book_bench_one_owner(PEOPLE_BENCH_ANNA) &&
           people_book_bench_add(PEOPLE_BENCH_ANNA, PEOPLE_BENCH_ANNA, 0) && people_book_bench_code(PEOPLE_BENCH_ANNA) &&
           people_book_bench_is_owner(PEOPLE_BENCH_ANNA);
}

evtest_kit *people_book_bench_kit(void) {
    return &kit;
}

people_lists people_book_bench_lists(void) {
    return (people_lists){&bench_state.members, &bench_state.teams, &bench_state.invites, &bench_state.owners};
}

const people_agreed *people_book_bench_agreed(void) {
    return &bench_state.agreed;
}

const people_run *people_book_bench_run(void) {
    return &bench_state.run;
}

void people_book_bench_copy(people_book_state *copy) {
    memcpy(copy, &bench_state, sizeof *copy);
}

int64_t people_book_bench_now(void) {
    return now_us;
}

void people_book_bench_at(int64_t time_us) {
    now_us = time_us;
}

bool people_book_bench_step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = now_us};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

bool people_book_bench_start(uint64_t starts) {
    return evtest_kit_start(&kit, starts, now_us) == EVTEST_OK;
}

void people_book_bench_digest(uint32_t address, uint16_t digest_key, uint8_t digest[PEOPLE_DIGEST_BYTES]) {
    memset(digest, digest_key & UINT8_MAX, PEOPLE_DIGEST_BYTES);
    memcpy(digest, &address, sizeof address);
}

people_bench_text people_book_bench_text(uint32_t address) {
    people_bench_text text;
    memset(&text, 0x5A, sizeof text);
    memcpy(text.address, &address, sizeof address);
    memcpy(text.name + 4, &address, sizeof address);
    return text;
}

bool people_book_bench_owners(const uint32_t *addresses, uint32_t count, uint16_t digest_key) {
    static _Alignas(8) unsigned char record[sizeof(people_owners_set) + PEOPLE_OWNERS_BYTES_MOST];
    people_owners_set set = {.count = testfit_u8(count), .digest_key = digest_key, .bytes = count * PEOPLE_DIGEST_BYTES};
    uint32_t length = sizeof set;
    memcpy(record, &set, sizeof set);
    for (uint32_t index = 0; index < count; index++) {
        people_book_bench_digest(addresses[index], digest_key, record + length);
        length += PEOPLE_DIGEST_BYTES;
    }
    return people_book_bench_step(PEOPLE_BENCH_OWNERS_SET, record, length);
}

bool people_book_bench_one_owner(uint32_t address) {
    return people_book_bench_owners(&address, 1, PEOPLE_BENCH_KEY);
}

static bool step_with_text(uint16_t kind, const void *event, uint32_t bytes, const people_bench_text *text) {
    static _Alignas(8) unsigned char record[RECORD_BYTES];
    memcpy(record, event, bytes);
    memcpy(record + bytes, text, sizeof *text);
    return people_book_bench_step(kind, record, bytes + PEOPLE_BENCH_TEXT * 2u);
}

people_person_added people_book_bench_adding(uint32_t person, uint32_t address, uint32_t invite) {
    people_person_added event = {.person = person, .by_person = invite == 0u ? 0u : PEOPLE_BENCH_ANNA, .invite = invite,
                                 .address_bytes = PEOPLE_BENCH_TEXT, .name_bytes = PEOPLE_BENCH_TEXT, .digest_key = PEOPLE_BENCH_KEY,
                                 .held = PEOPLE_SEALED, .seal_version = 1, .key_sort = PEOPLE_KEY_OF_PERSON};
    people_book_bench_digest(address, PEOPLE_BENCH_KEY, event.address_digest);
    return event;
}

bool people_book_bench_add_with(const people_person_added *event, const people_bench_text *text) {
    return step_with_text(PEOPLE_BENCH_PERSON_ADDED, event, sizeof *event, text);
}

bool people_book_bench_add(uint32_t person, uint32_t address, uint32_t invite) {
    people_person_added event = people_book_bench_adding(person, address, invite);
    people_bench_text text = people_book_bench_text(address);
    return people_book_bench_add_with(&event, &text);
}

bool people_book_bench_code(uint32_t person) {
    people_owner_accepted event = {.person = person, .how = PEOPLE_BY_CODE};
    return people_book_bench_step(PEOPLE_BENCH_OWNER_ACCEPTED, &event, sizeof event);
}

bool people_book_bench_bring(uint32_t person, uint32_t address) {
    uint32_t invite = bench_state.invites.last + 1u;
    return people_book_bench_invite(invite, address) && people_book_bench_add(person, address, invite) &&
           people_book_bench_is_here(person);
}

people_invite_made people_book_bench_inviting(uint32_t invite, uint32_t address) {
    people_invite_made event = {.until_us = INT64_MAX, .invite = invite, .by_person = PEOPLE_BENCH_ANNA,
                                .address_bytes = PEOPLE_BENCH_TEXT, .name_bytes = PEOPLE_BENCH_TEXT, .digest_key = PEOPLE_BENCH_KEY,
                                .held = PEOPLE_SEALED, .seal_version = 1, .key_sort = PEOPLE_KEY_OF_INVITATION};
    memset(event.code_digest, 0x77, sizeof event.code_digest);
    people_book_bench_digest(address, PEOPLE_BENCH_KEY, event.address_digest);
    return event;
}

bool people_book_bench_invite_with(const people_invite_made *event, const people_bench_text *text) {
    return step_with_text(PEOPLE_BENCH_INVITE_MADE, event, sizeof *event, text);
}

bool people_book_bench_invite(uint32_t invite, uint32_t address) {
    people_invite_made event = people_book_bench_inviting(invite, address);
    people_bench_text text = people_book_bench_text(address);
    return people_book_bench_invite_with(&event, &text);
}

people_person_sealed people_book_bench_sealing(uint32_t person, uint32_t address, uint16_t digest_key) {
    people_person_sealed event = {.person = person, .address_bytes = PEOPLE_BENCH_TEXT, .name_bytes = PEOPLE_BENCH_TEXT,
                                  .digest_key = digest_key, .held = PEOPLE_SEALED, .seal_version = 2,
                                  .key_sort = PEOPLE_KEY_OF_PERSON, .why = PEOPLE_NEW_DIGEST_KEY};
    people_book_bench_digest(address, digest_key, event.address_digest);
    return event;
}

bool people_book_bench_seal_with(const people_person_sealed *event, const people_bench_text *text) {
    return step_with_text(PEOPLE_BENCH_PERSON_SEALED, event, sizeof *event, text);
}

people_invite_sealed people_book_bench_sealing_invite(uint32_t invite, uint32_t address, uint16_t digest_key) {
    people_invite_sealed event = {.invite = invite, .address_bytes = PEOPLE_BENCH_TEXT, .name_bytes = PEOPLE_BENCH_TEXT,
                                  .digest_key = digest_key, .held = PEOPLE_SEALED, .seal_version = 2,
                                  .key_sort = PEOPLE_KEY_OF_INVITATION, .why = PEOPLE_NEW_DIGEST_KEY};
    people_book_bench_digest(address, digest_key, event.address_digest);
    return event;
}

bool people_book_bench_seal_invite_with(const people_invite_sealed *event, const people_bench_text *text) {
    return step_with_text(PEOPLE_BENCH_INVITE_SEALED, event, sizeof *event, text);
}

bool people_book_bench_remove(uint32_t person, uint32_t by_person, uint8_t why) {
    people_person_removed event = {.person = person, .by_person = by_person, .why = why};
    return people_book_bench_step(PEOPLE_BENCH_PERSON_REMOVED, &event, sizeof event);
}

acts_accepted people_book_bench_yes(const people_bench_wish *wish) {
    const people_person *row = people_person_of(&bench_state.members, wish->whose);
    uint32_t pair[2] = {wish->whose, wish->project};
    acts_accepted event = {.until_us = now_us + (int64_t)600 * PEOPLE_BENCH_SECOND, .act = last_act + 1u, .reference = last_act + 1u,
                           .asker = PEOPLE_BENCH_ANNA, .whose = wish->whose, .person = wish->agreer, .kind = wish->kind,
                           .asker_class = ACTS_ASKER_PERSON, .asking_part = ACTS_PART_PEOPLE, .agreed = 1, .key = 1};
    last_act++;
    if (wish->kind == ACTS_INTO_TEAM) {
        event.reference = (uint64_t)wish->project << 32 | wish->whose;
        if (!sha256_of(pair, sizeof pair, event.subject_digest)) abort();
    } else if (row != NULL) {
        memcpy(event.subject_digest, row->address_digest, sizeof event.subject_digest);
    }
    return event;
}

bool people_book_bench_accept(const acts_accepted *event) {
    return people_book_bench_step(PEOPLE_BENCH_ACT_ACCEPTED, event, sizeof *event);
}

bool people_book_bench_tick(void) {
    clock_tick event = {.at_s = now_us < 0 ? 0u : testfit_signed_u32(now_us / PEOPLE_BENCH_SECOND)};
    return people_book_bench_step(PEOPLE_BENCH_TICK, &event, sizeof event);
}

uint32_t people_book_bench_agree(const people_bench_wish *wish) {
    acts_accepted event = people_book_bench_yes(wish);
    acts_ended ended = {.how = 0};
    if (!people_book_bench_accept(&event)) return 0;
    if (people_book_bench_said(PEOPLE_BENCH_ACT_ENDED, 0, &ended, sizeof ended)) return ended.how;
    if (!people_book_bench_tick() || !people_book_bench_said(PEOPLE_BENCH_ACT_ENDED, 0, &ended, sizeof ended)) return 0;
    return ended.act == event.act && ended.reference == event.reference ? ended.how : 0u;
}

bool people_book_bench_ask(uint32_t address, uint16_t digest_key) {
    caller_ask_sealed event = {.conn = (bench_state.run.starts << CALLER_START_PLACE) + 1u, .digest_key = digest_key,
                               .key_sort = CALLER_KEY_OF_WAITING, .caller = CALLER_IS_PERSON};
    people_book_bench_digest(address, digest_key, event.address_digest);
    return people_book_bench_step(PEOPLE_BENCH_ASK, &event, sizeof event);
}

uint32_t people_book_bench_answer(uint32_t address, uint16_t digest_key) {
    caller_refused_sealed refused;
    if (!people_book_bench_ask(address, digest_key)) return 0;
    return people_book_bench_said(PEOPLE_BENCH_REFUSED, 0, &refused, sizeof refused) ? refused.reason : 0u;
}

uint32_t people_book_bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}

bool people_book_bench_said(uint16_t kind, uint32_t which, void *event, uint32_t bytes) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind || head.len < bytes) continue;
        seen++;
        if (seen <= which) continue;
        memcpy(event, payload, bytes);
        return true;
    }
    return false;
}

bool people_book_bench_is_owner(uint32_t person) {
    const people_person *row = people_person_of(&bench_state.members, person);
    return row != NULL && row->owner != 0u;
}

bool people_book_bench_is_here(uint32_t person) {
    return people_person_of(&bench_state.members, person) != NULL;
}
