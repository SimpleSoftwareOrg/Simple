#include <stddef.h>
#include <string.h>

#include "lib/mod/acts/tests/acts_bench.h"
#include "lib/mod/passkeys/passkeys.h"
#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 4194304, STEP_BYTES = 32768, RECORD_BYTES = 2304, ID_BYTES = 16 };

const int64_t acts_bench_t0 = 1798106400000000;
const int64_t acts_bench_minute_us = (int64_t)ACTS_BENCH_MINUTE_S * ACTS_BENCH_SECOND;
const int64_t acts_bench_week_us = (int64_t)ACTS_BENCH_DAY_S * ACTS_BENCH_SECOND * 7;

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char record[RECORD_BYTES];
static _Alignas(16) acts_waiting bench_scratch;
static acts_state bench_state;
static acts_people_state people_state;
static passkeys_state keys_state;
static evtest_kit kit;

static const ev_entry *const bench_entries[] = {
    &acts_asked_entry,              &acts_agreed_entry,           &acts_ended_entry,           &people_person_added_entry,
    &people_owner_accepted_entry,   &people_person_removed_entry, &people_team_joined_entry,   &people_team_left_entry,
    &passkeys_added_entry,          &passkeys_used_entry,         &passkeys_refused_entry,     &passkeys_removed_entry,
    &passkeys_session_opened_entry, &passkeys_session_kept_entry, &passkeys_session_ended_entry, &clock_tick_entry,
    &clock_wake_entry,              &acts_accepted_entry,         &acts_not_counted_entry};
static const ev_catalog *const bench_libraries[] = {&acts_library, &people_library, &passkeys_library, &clock_library};
static const ev_catalog bench_catalog = {.name = "bench.work", .scope = 1, .entries = bench_entries,
                                         .entry_count = sizeof bench_entries / sizeof bench_entries[0],
                                         .libraries = bench_libraries, .library_count = 4};
static const ev_instance bench_instances[] = {
    {.module = &acts_module, .state = &bench_state, .state_bytes = sizeof bench_state},
    {.module = &acts_people_module, .state = &people_state, .state_bytes = sizeof people_state},
    {.module = &passkeys_module, .state = &keys_state, .state_bytes = sizeof keys_state},
};
static const ev_subsystem bench_subsystem = {
    .name = "work", .catalog = &bench_catalog, .instances = bench_instances, .instance_count = 3};
static const ev_kind_ref bench_inputs[] = {
    {.kind = ACTS_BENCH_ASKED, .entry = &acts_asked_entry},
    {.kind = ACTS_BENCH_AGREED, .entry = &acts_agreed_entry},
    {.kind = ACTS_BENCH_ENDED, .entry = &acts_ended_entry},
    {.kind = ACTS_BENCH_PERSON_ADDED, .entry = &people_person_added_entry},
    {.kind = ACTS_BENCH_OWNER_ACCEPTED, .entry = &people_owner_accepted_entry},
    {.kind = ACTS_BENCH_PERSON_REMOVED, .entry = &people_person_removed_entry},
    {.kind = ACTS_BENCH_TEAM_JOINED, .entry = &people_team_joined_entry},
    {.kind = ACTS_BENCH_TEAM_LEFT, .entry = &people_team_left_entry},
    {.kind = ACTS_BENCH_KEY_ADDED, .entry = &passkeys_added_entry},
    {.kind = ACTS_BENCH_KEY_REMOVED, .entry = &passkeys_removed_entry},
    {.kind = ACTS_BENCH_TICK, .entry = &clock_tick_entry},
    {.kind = ACTS_BENCH_ACCEPTED, .entry = &acts_accepted_entry},
};

static int64_t need_time;

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *now_us = context;
    const acts_waiting *waiting = evtest_state(bench, "acts.waiting", NULL);
    evtest_need judged = {.seconds = 0, .data_time = false};
    clockwake_need need;
    if (waiting == NULL) return judged;
    need = acts_need(waiting, time_known ? *now_us : INT64_MIN);
    judged.seconds = need.seconds;
    judged.data_time = need.data_time;
    return judged;
}

static const evtest_need_config bench_need_config = {
    .need = bench_need, .context = &need_time, .wake_selector = "acts.clock",
    .wake_offset = offsetof(acts_clock, wake_s), .tick_kind = ACTS_BENCH_TICK, .wake_kind = ACTS_BENCH_WAKE};

bool acts_bench_open(bool judge_wakes) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "acts.book",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = &bench_scratch,
                            .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = judge_wakes ? &bench_need_config : NULL};
    memset(&bench_state, 0, sizeof bench_state);
    memset(&people_state, 0, sizeof people_state);
    memset(&keys_state, 0, sizeof keys_state);
    need_time = acts_bench_t0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool acts_bench_open_with_people(void) {
    return acts_bench_open(false) && acts_bench_add_person(ACTS_BENCH_ANNA, true, 2) &&
           acts_bench_add_person(ACTS_BENCH_BEN, false, 1) && acts_bench_add_person(ACTS_BENCH_CARA, true, 1) &&
           acts_bench_add_person(ACTS_BENCH_DORA, false, 1) && acts_bench_join(ACTS_BENCH_DORA, ACTS_BENCH_TEAM) &&
           acts_bench_add_person(ACTS_BENCH_EMIL, false, 1) && acts_bench_join(ACTS_BENCH_EMIL, ACTS_BENCH_OTHER_TEAM);
}

evtest_kit *acts_bench_kit(void) {
    return &kit;
}

const acts_waiting *acts_bench_waiting(void) {
    return &bench_state.waiting;
}

const acts_open *acts_bench_row(uint64_t act) {
    return acts_of(&bench_state.waiting, act);
}

acts_rights acts_bench_rights(void) {
    return (acts_rights){.members = &people_state.members, .teams = &people_state.teams, .keys = &keys_state.keys};
}

uint32_t acts_bench_wake_s(void) {
    return bench_state.clock.wake_s;
}

evtest_rc acts_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us};
    need_time = time_us;
    return evtest_kit_step(&kit, &event);
}

uint32_t acts_bench_key_of(uint32_t person) {
    return person * 10u;
}

bool acts_bench_add_key(uint32_t key, uint32_t person) {
    passkeys_added event = {.key = key, .person = person, .how = PASSKEYS_BY_INVITE, .name_held = PASSKEYS_PLAIN,
                            .id_bytes = ID_BYTES};
    memset(record, 0, sizeof record);
    memcpy(record, &event, sizeof event);
    memcpy(record + sizeof event, &key, sizeof key);
    return acts_bench_step(ACTS_BENCH_KEY_ADDED, record, sizeof event + ID_BYTES, acts_bench_t0) == EVTEST_OK &&
           passkeys_key_of(&keys_state.keys, key) != NULL;
}

bool acts_bench_remove_key(uint32_t key, uint32_t person) {
    passkeys_removed event = {.key = key, .person = person, .by_person = person, .why = PASSKEYS_REMOVED_BY_HAND};
    return acts_bench_step(ACTS_BENCH_KEY_REMOVED, &event, sizeof event, acts_bench_t0) == EVTEST_OK;
}

static bool accept_owner(uint32_t person) {
    people_owner_accepted event = {.person = person, .how = PEOPLE_BY_CODE};
    return acts_bench_step(ACTS_BENCH_OWNER_ACCEPTED, &event, sizeof event, acts_bench_t0) == EVTEST_OK;
}

bool acts_bench_add_member(uint32_t person, bool owner) {
    people_person_added event = {.person = person, .address_bytes = 1, .digest_key = 1, .held = PEOPLE_PLAIN,
                                 .key_sort = PEOPLE_KEY_OF_PERSON};
    memcpy(record, &event, sizeof event);
    record[sizeof event] = 'x';
    if (acts_bench_step(ACTS_BENCH_PERSON_ADDED, record, sizeof event + 1, acts_bench_t0) != EVTEST_OK) return false;
    return !owner || accept_owner(person);
}

bool acts_bench_add_person(uint32_t person, bool owner, uint32_t keys) {
    if (!acts_bench_add_member(person, owner)) return false;
    for (uint32_t index = 0; index < keys; index++) {
        if (!acts_bench_add_key(acts_bench_key_of(person) + index, person)) return false;
    }
    return true;
}

bool acts_bench_remove_person(uint32_t person) {
    people_person_removed event = {.person = person, .by_person = 1, .why = PEOPLE_TAKEN_OUT};
    return acts_bench_step(ACTS_BENCH_PERSON_REMOVED, &event, sizeof event, acts_bench_t0) == EVTEST_OK;
}

bool acts_bench_join(uint32_t person, uint32_t project) {
    people_team_joined event = {.act = 1, .person = person, .project = project};
    return acts_bench_step(ACTS_BENCH_TEAM_JOINED, &event, sizeof event, acts_bench_t0) == EVTEST_OK;
}

bool acts_bench_leave(uint32_t person, uint32_t project) {
    people_team_left event = {.person = person, .project = project, .by_person = person, .why = PEOPLE_TEAM_WENT};
    return acts_bench_step(ACTS_BENCH_TEAM_LEFT, &event, sizeof event, acts_bench_t0) == EVTEST_OK;
}

acts_asked acts_bench_question(uint16_t kind, uint8_t asking_part, uint64_t reference) {
    acts_asked event = {.kind = kind, .asking_part = asking_part, .reference = reference, .asker = ACTS_BENCH_BEN,
                        .asker_class = ACTS_ASKER_PERSON, .until_us = acts_bench_t0 + acts_bench_week_us};
    memcpy(event.subject_digest, &reference, sizeof reference);
    return event;
}

uint64_t acts_bench_ask_with(const acts_asked *event, const char *text, const char *scope, int64_t time_us) {
    uint64_t act = evtest_next_seq(&kit.bench);
    acts_asked fixed = *event;
    fixed.text_bytes = testfit_u16(strlen(text));
    fixed.scope_bytes = testfit_u16(strlen(scope));
    memcpy(record, &fixed, sizeof fixed);
    memcpy(record + sizeof fixed, text, fixed.text_bytes);
    memcpy(record + sizeof fixed + fixed.text_bytes, scope, fixed.scope_bytes);
    return acts_bench_step(ACTS_BENCH_ASKED, record, (sizeof fixed + fixed.text_bytes + fixed.scope_bytes) & UINT32_MAX,
                           time_us) == EVTEST_OK ? act : 0u;
}

uint64_t acts_bench_ask(const acts_asked *event) {
    return acts_bench_ask_with(event, "Delete copy 7 for good.", "", acts_bench_t0);
}

acts_agreed acts_bench_yes(uint64_t act, uint32_t person) {
    const acts_open *row = acts_bench_row(act);
    acts_agreed event = {.act = act, .person = person, .key = acts_bench_key_of(person), .random_bytes = ACTS_RANDOM_BYTES,
                         .device_bytes = ACTS_DEVICE_LEAST, .client_bytes = 1, .signature_bytes = ACTS_SIGNATURE_LEAST};
    event.reference = row == NULL ? 0u : row->reference;
    event.asking_part = row == NULL ? ACTS_PART_APPLICATION : row->asking_part;
    return event;
}

bool acts_bench_agree_with(const acts_agreed *event, int64_t time_us) {
    uint32_t proof = (uint32_t)event->random_bytes + event->device_bytes + event->client_bytes + event->signature_bytes;
    memset(record, 'p', sizeof record);
    memcpy(record, event, sizeof *event);
    return acts_bench_step(ACTS_BENCH_AGREED, record, sizeof *event + proof, time_us) == EVTEST_OK;
}

bool acts_bench_agree(uint64_t act, uint32_t person, int64_t time_us) {
    acts_agreed event = acts_bench_yes(act, person);
    return acts_bench_agree_with(&event, time_us);
}

bool acts_bench_agreed(uint64_t act) {
    const acts_open *row = acts_bench_row(act);
    return row != NULL && row->person != 0u;
}

bool acts_bench_end_with(const acts_ended *event, int64_t time_us) {
    return acts_bench_step(ACTS_BENCH_ENDED, event, sizeof *event, time_us) == EVTEST_OK;
}

bool acts_bench_end(uint64_t act, uint8_t how, int64_t time_us) {
    const acts_open *row = acts_bench_row(act);
    acts_ended event = {.act = act, .how = how, .asking_part = ACTS_PART_APPLICATION};
    if (row != NULL) event.reference = row->reference;
    if (row != NULL) event.asking_part = row->asking_part;
    return acts_bench_end_with(&event, time_us);
}

bool acts_bench_tick(int64_t time_us) {
    clock_tick event = {.at_s = time_us < 0 ? 0u : testfit_signed_u32(time_us / ACTS_BENCH_SECOND)};
    return acts_bench_step(ACTS_BENCH_TICK, &event, sizeof event, time_us) == EVTEST_OK;
}

static const unsigned char *output_about(uint16_t kind, size_t place, uint64_t act) {
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind) continue;
        if (memcmp(payload + place, &act, sizeof act) == 0) return payload;
    }
    return NULL;
}

bool acts_bench_heard(uint64_t act, acts_ended *ended) {
    const unsigned char *payload = output_about(ACTS_BENCH_ENDED, offsetof(acts_ended, act), act);
    memset(ended, 0, sizeof *ended);
    if (payload != NULL) memcpy(ended, payload, sizeof *ended);
    return payload != NULL;
}

bool acts_bench_yes_heard(uint64_t act, acts_accepted *accepted) {
    const unsigned char *payload = output_about(ACTS_BENCH_ACCEPTED, offsetof(acts_accepted, act), act);
    memset(accepted, 0, sizeof *accepted);
    if (payload != NULL) memcpy(accepted, payload, sizeof *accepted);
    return payload != NULL;
}

bool acts_bench_no_heard(uint64_t act, acts_not_counted *refused) {
    const unsigned char *payload = output_about(ACTS_BENCH_NOT_COUNTED, offsetof(acts_not_counted, act), act);
    memset(refused, 0, sizeof *refused);
    if (payload != NULL) memcpy(refused, payload, sizeof *refused);
    return payload != NULL;
}

uint32_t acts_bench_why(uint64_t act) {
    acts_not_counted refused;
    return acts_bench_no_heard(act, &refused) ? refused.why : 0u;
}

uint32_t acts_bench_said(uint64_t act) {
    acts_ended ended;
    return acts_bench_heard(act, &ended) ? ended.how : 0u;
}

uint32_t acts_bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}
