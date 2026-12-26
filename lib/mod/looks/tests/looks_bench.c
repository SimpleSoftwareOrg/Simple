#include <stddef.h>
#include <string.h>

#include "lib/mod/looks/tests/looks_bench.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 4194304 };

const int64_t looks_bench_t0 = 1798106400000000;
const int64_t looks_bench_day_us = 86400000000;

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static looks_state bench_state;
static people_members bench_people;
static evtest_kit kit;

static const ev_entry *const bench_entries[] = {&looks_asked_entry,           &looks_noted_entry,           &people_person_added_entry,
                                                &people_owner_accepted_entry, &people_person_removed_entry, &people_team_joined_entry};
static const ev_catalog *const bench_libraries[] = {&looks_library, &people_library};
static const ev_catalog bench_catalog = {.name = "bench.work", .scope = 1, .entries = bench_entries,
                                         .entry_count = sizeof bench_entries / sizeof bench_entries[0],
                                         .libraries = bench_libraries, .library_count = 2};
static const ev_instance bench_instances[] = {
    {.module = &looks_module, .state = &bench_state, .state_bytes = sizeof bench_state},
    {.module = &looks_bench_people, .state = &bench_people, .state_bytes = sizeof bench_people},
    {.module = &looks_bench_crowd},
};
const ev_subsystem looks_bench_subsystem = {.name = "work", .catalog = &bench_catalog, .instances = bench_instances,
                                            .instance_count = sizeof bench_instances / sizeof bench_instances[0]};
const ev_kind_ref looks_bench_inputs[LOOKS_BENCH_INPUTS] = {
    {.kind = LOOKS_BENCH_ASKED, .entry = &looks_asked_entry},
    {.kind = LOOKS_BENCH_ADDED, .entry = &people_person_added_entry},
    {.kind = LOOKS_BENCH_ACCEPTED, .entry = &people_owner_accepted_entry},
    {.kind = LOOKS_BENCH_REMOVED, .entry = &people_person_removed_entry},
    {.kind = LOOKS_BENCH_JOINED, .entry = &people_team_joined_entry},
};

bool looks_bench_open(void) {
    evtest_config config = {.system_name = "bench", .subsystem = &looks_bench_subsystem, .module = "looks.book",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = LOOKS_BENCH_STEP_BYTES,
                               .inputs = looks_bench_inputs, .input_count = LOOKS_BENCH_INPUTS};
    memset(&bench_state, 0, sizeof bench_state);
    memset(&bench_people, 0, sizeof bench_people);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool looks_bench_open_with_people(void) {
    return looks_bench_open() && looks_bench_add(LOOKS_BENCH_ANNA, true) && looks_bench_add(LOOKS_BENCH_BEN, false) &&
           looks_bench_add(LOOKS_BENCH_CARA, true);
}

evtest_kit *looks_bench_kit(void) {
    return &kit;
}

const looks_day *looks_bench_day(void) {
    return &bench_state.day;
}

const people_members *looks_bench_members(void) {
    return &bench_people;
}

void looks_bench_forget(void) {
    memset(&bench_state, UINT8_MAX, sizeof bench_state);
    memset(&bench_people, UINT8_MAX, sizeof bench_people);
}

evtest_rc looks_bench_step(const evtest_event *event) {
    return evtest_kit_step(&kit, event);
}

static bool step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us};
    return looks_bench_step(&event) == EVTEST_OK;
}

void looks_bench_pack_person(unsigned char *payload, uint32_t person) {
    people_person_added event = {.person = person, .address_bytes = 1, .digest_key = 1, .held = PEOPLE_PLAIN,
                                 .key_sort = PEOPLE_KEY_OF_PERSON};
    memcpy(payload, &event, sizeof event);
    payload[sizeof event] = 'x';
}

bool looks_bench_add(uint32_t person, bool owner) {
    _Alignas(8) unsigned char payload[LOOKS_BENCH_ADDED_BYTES];
    people_owner_accepted accepted = {.person = person, .how = PEOPLE_BY_CODE};
    looks_bench_pack_person(payload, person);
    if (!step(LOOKS_BENCH_ADDED, payload, sizeof payload, looks_bench_t0)) return false;
    return !owner || step(LOOKS_BENCH_ACCEPTED, &accepted, sizeof accepted, looks_bench_t0);
}

bool looks_bench_remove(uint32_t person) {
    people_person_removed event = {.person = person, .by_person = LOOKS_BENCH_CARA, .why = PEOPLE_TAKEN_OUT};
    return step(LOOKS_BENCH_REMOVED, &event, sizeof event, looks_bench_t0);
}

bool looks_bench_crowd_asks(uint32_t person, uint32_t count, int64_t time_us) {
    people_team_joined event = {.act = 1, .person = person, .project = count};
    return step(LOOKS_BENCH_JOINED, &event, sizeof event, time_us);
}

looks_asked looks_bench_question(uint32_t person, uint64_t event) {
    return (looks_asked){.tap = event + 70u, .event = event, .person = person, .system = 2, .kind = 4100, .why = LOOKS_COMPLAINT,
                         .asker_class = LOOKS_ASKER_PERSON};
}

bool looks_bench_noted(uint32_t index, looks_noted *noted) {
    uint32_t found = 0;
    for (uint32_t place = 0; place < evtest_output_count(&kit.bench); place++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(&kit.bench, place, &head, &payload) || head.kind != LOOKS_BENCH_NOTED) continue;
        if (found == index) memcpy(noted, payload, sizeof *noted);
        found++;
    }
    return found > index;
}

uint32_t looks_bench_answer(const looks_asked *asked, int64_t time_us) {
    looks_noted noted;
    if (!step(LOOKS_BENCH_ASKED, asked, sizeof *asked, time_us)) return 0;
    return evtest_output_count(&kit.bench) == 1u && looks_bench_noted(0, &noted) ? noted.answer : 0u;
}

uint32_t looks_bench_open_many(uint32_t person, uint32_t count, int64_t time_us) {
    uint32_t opened = 0;
    for (uint32_t index = 0; index < count; index++) {
        looks_asked asked = looks_bench_question(person, index + 1u);
        if (looks_bench_answer(&asked, time_us) == LOOKS_OPENED) opened++;
    }
    return opened;
}

uint32_t looks_bench_opened(uint32_t person) {
    const looks_person *row = looks_person_of(&bench_state.day, person);
    return row == NULL ? 0u : row->opened;
}
