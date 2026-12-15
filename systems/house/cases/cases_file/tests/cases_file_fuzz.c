#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/cases/cases_file/tests/cases_file_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEPS_MAX = 64, ID_POOL = 5, BIG_PART = 3100, KINDS = 8 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static cases_file_state state;
static _Alignas(8) unsigned char payload[sizeof(cases_outcome_set) + 3u * 65536u];

static const uint16_t kinds[KINDS] = {CASES_PERSON_SET, CASES_PERSON_ROLE, CASES_RELATED, CASES_ERASED,
                                      CASES_ENTRY_ADDED, CASES_ACTION_SET, CASES_ACTION_DONE, CASES_OUTCOME_SET};

static const uint32_t fixed_bytes[KINDS] = {sizeof(cases_person_set), sizeof(cases_person_role), sizeof(cases_related),
                                            sizeof(cases_erased), sizeof(cases_entry_added), sizeof(cases_action_set),
                                            sizeof(cases_action_done), sizeof(cases_outcome_set)};

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t pick_id(fuzz_reader *reader) {
    uint8_t byte = next_byte(reader);
    if (byte == 0xFFu) return UINT32_MAX;
    if (byte == 0xFEu) return 0;
    return 1u + byte % ID_POOL;
}

static uint16_t pick_size(fuzz_reader *reader) {
    uint8_t byte = next_byte(reader);
    if (byte >= 0xF0u) return (uint16_t)(UINT16_MAX - (byte - 0xF0u));
    if (byte >= 0xE0u) return BIG_PART;
    return byte;
}

static int32_t pick_day(fuzz_reader *reader) {
    static const int32_t days[] = {0, CASES_DAY_MIN - 1, CASES_DAY_MIN, 20800, 20830, CASES_DAY_MAX, CASES_DAY_MAX + 1, -1};
    return days[next_byte(reader) % 8u];
}

static void fill_ids(fuzz_reader *reader, uint32_t *words, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) words[index] = pick_id(reader);
}

typedef struct size_spot {
    uint8_t count;
    uint8_t offsets[3];
} size_spot;

static const size_spot spots[KINDS] = {
    {3, {offsetof(cases_person_set, alias_bytes), offsetof(cases_person_set, description_bytes),
         offsetof(cases_person_set, contacts_bytes)}},
    {0, {0}},
    {0, {0}},
    {1, {offsetof(cases_erased, reason_bytes)}},
    {1, {offsetof(cases_entry_added, text_bytes)}},
    {1, {offsetof(cases_action_set, what_bytes)}},
    {1, {offsetof(cases_action_done, result_bytes)}},
    {2, {offsetof(cases_outcome_set, authority_bytes), offsetof(cases_outcome_set, reference_bytes)}},
};

static uint32_t put_sizes(fuzz_reader *reader, uint8_t kind) {
    uint32_t total = 0;
    uint8_t skew = 0;
    for (uint32_t part = 0; part < spots[kind].count; part++) {
        uint16_t value = pick_size(reader);
        memcpy(payload + spots[kind].offsets[part], &value, sizeof value);
        total += value;
    }
    skew = next_byte(reader);
    if (skew < 8u && total > skew) total -= skew;
    return total;
}

static void tweak_outcome(fuzz_reader *reader, int32_t day) {
    int32_t last = day + (int32_t)(next_byte(reader) % 4u) - 1;
    memcpy(payload + offsetof(cases_outcome_set, ban_from), &day, sizeof day);
    memcpy(payload + offsetof(cases_outcome_set, ban_to), &last, sizeof last);
    payload[offsetof(cases_outcome_set, outcome)] = next_byte(reader) % 6u;
    payload[offsetof(cases_outcome_set, ban_scope)] = next_byte(reader) % 3u;
    payload[offsetof(cases_outcome_set, series_count)] = next_byte(reader) % 6u;
}

static void tweak(fuzz_reader *reader, uint8_t kind, int32_t day) {
    switch (kind) {
    case 3: payload[offsetof(cases_erased, target_kind)] = next_byte(reader) % 3u; break;
    case 4: payload[offsetof(cases_entry_added, source)] = next_byte(reader) % 7u; break;
    case 5: memcpy(payload + offsetof(cases_action_set, due), &day, sizeof day); break;
    case 7: tweak_outcome(reader, day); break;
    default: break;
    }
}

static void do_record(fuzz_reader *reader, uint8_t kind) {
    uint32_t fixed = fixed_bytes[kind];
    uint32_t words[3] = {0};
    int32_t day = pick_day(reader);
    uint32_t tail = 0;
    memset(payload, 0, fixed);
    fill_ids(reader, words, 3);
    memcpy(payload + (kind == 4u ? 8u : 0u), words, sizeof words);
    payload[12u + (kind == 4u ? 8u : 0u) + next_byte(reader) % 4u] = next_byte(reader) % 8u;
    tweak(reader, kind, day);
    tail = put_sizes(reader, kind);
    memset(payload + fixed, 'a' + (tail % 26u), tail);
    file_kit_fold(&state, kinds[kind], payload, fixed + tail);
}

static bool numbers_left_or_spent(uint32_t case_id) {
    uint32_t count = state.actions.action_count <= CASES_FILE_ACTIONS ? state.actions.action_count : CASES_FILE_ACTIONS;
    if (cases_file_next_action(&state.actions, case_id) != 0u) return true;
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_action *row = &state.actions.actions[index];
        if (row->case_id == case_id && row->action == UINT32_MAX) return true;
    }
    return false;
}

static void check_reads(uint32_t case_id) {
    cases_file_person_texts texts;
    const cases_file_profile *found = cases_file_profile_of(&state.people, case_id);
    if (found != NULL && cases_file_person_texts_of(&state.people, found, &texts)) {
        require(texts.alias.len >= 1u && texts.alias.len <= CASES_ALIAS_MAX);
    }
    require(cases_file_people_room(&state.people, case_id) <= CASES_FILE_PEOPLE_POOL);
    require(cases_file_entry_count(&state.entries, case_id) <= CASES_FILE_ENTRIES);
    require(numbers_left_or_spent(case_id));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    memset(&state, 0, sizeof state);
    for (uint32_t count = 0; count < STEPS_MAX && reader.place < reader.size; count++) {
        do_record(&reader, next_byte(&reader) % KINDS);
        require(file_kit_sound(&state));
        check_reads(pick_id(&reader));
    }
    return 0;
}
