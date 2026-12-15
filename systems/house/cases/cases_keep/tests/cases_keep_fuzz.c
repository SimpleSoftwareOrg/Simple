#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEPS_MAX = 48, ID_POOL = 6, BIG_PART = 9000 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static cases_keep_state state;
static _Alignas(8) unsigned char payload[sizeof(cases_case_set) + 2u * 65536u];

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static uint32_t next_word(fuzz_reader *reader) {
    uint32_t word = 0;
    for (uint32_t index = 0; index < 4u; index++) word = (word << 8) | next_byte(reader);
    return word;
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
    static const int32_t days[] = {0, CASES_DAY_MIN - 1, CASES_DAY_MIN, 20800, CASES_DAY_MAX, CASES_DAY_MAX + 1, INT32_MIN};
    uint8_t byte = next_byte(reader);
    if (byte >= 7u) return (int32_t)next_word(reader);
    return days[byte];
}

static uint32_t pick_number(fuzz_reader *reader) {
    static const uint32_t numbers[] = {2026001, 2026999, 2026000, 2000001, 2099999, 2100000, 0, UINT32_MAX};
    return numbers[next_byte(reader) % 8u];
}

static void do_set(fuzz_reader *reader) {
    cases_case_set event = {.case_id = pick_id(reader), .number = pick_number(reader), .editor = next_byte(reader),
                            .assignee = next_word(reader), .night = pick_day(reader), .status = next_byte(reader) % 6u,
                            .place = next_byte(reader) % 4u, .reason = next_byte(reader) % 4u, .title_bytes = pick_size(reader),
                            .description_bytes = pick_size(reader)};
    uint32_t tail = (uint32_t)event.title_bytes + event.description_bytes;
    uint8_t skew = next_byte(reader);
    if (skew < 8u && tail > skew) tail -= skew;
    memcpy(payload, &event, sizeof event);
    memset(payload + sizeof event, 'a' + (skew % 26u), tail);
    cases_kit_fold(&state, CASES_CASE_SET, payload, (uint32_t)sizeof event + tail);
}

static void do_grant(fuzz_reader *reader) {
    cases_access_set event = {.case_id = pick_id(reader), .person = pick_id(reader), .editor = next_byte(reader),
                              .end_day = pick_day(reader), .level = next_byte(reader) % 4u};
    cases_kit_fold(&state, CASES_ACCESS_SET, &event, sizeof event);
}

static void do_erase(fuzz_reader *reader) {
    cases_erased event = {.target = pick_id(reader), .editor = next_byte(reader), .target_kind = next_byte(reader) % 4u,
                          .reason_bytes = pick_size(reader)};
    uint32_t tail = event.reason_bytes;
    uint8_t skew = next_byte(reader);
    if (skew < 4u && tail > skew) tail -= skew;
    memcpy(payload, &event, sizeof event);
    memset(payload + sizeof event, 'r', tail);
    cases_kit_fold(&state, CASES_ERASED, payload, (uint32_t)sizeof event + tail);
}

static void check_texts(void) {
    cases_keep_texts texts;
    for (uint32_t index = 0; index < cases_keep_count(&state.book); index++) {
        if (!cases_keep_text_of(&state.text, &state.book.cases[index], &texts)) continue;
        require(state.book.cases[index].erased == 0u);
        require(texts.title.ptr >= state.text.pool && texts.title.len >= 1u);
        require(texts.description.ptr + texts.description.len <= state.text.pool + state.text.used);
    }
}

static void step(fuzz_reader *reader, uint8_t choice) {
    if (choice < 4u) do_set(reader);
    if (choice >= 4u && choice < 8u) do_grant(reader);
    if (choice == 8u) do_erase(reader);
    if (choice == 9u) cases_kit_started(&state, next_word(reader));
    if (choice == 10u) cases_kit_person_gone(&state, pick_id(reader), next_byte(reader) % 2u == 0u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    memset(&state, 0, sizeof state);
    for (uint32_t count = 0; count < STEPS_MAX && reader.place < reader.size; count++) {
        step(&reader, next_byte(&reader) % 11u);
        require(cases_kit_sound(&state));
        require(cases_keep_room(&state.text, pick_id(&reader)) <= CASES_KEEP_POOL_BYTES);
    }
    check_texts();
    require(cases_keep_new_id(&state.book, size) != 0u || state.book.count > 0u);
    return 0;
}
