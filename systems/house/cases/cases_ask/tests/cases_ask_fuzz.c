#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEPS_MAX = 6, ARGS_ROOM = 256, PEOPLE = 5, PERSON_LIMIT = 10, SEEDS = 9 };

static char arguments[ARGS_ROOM + 1];
static const char *const seeds[SEEDS] = {
    "{\"title\":\"T\",\"place\":\"inside\"}",
    "{\"case\":",
    "{\"case\":1,\"person\":2,\"level\":\"view\"}",
    "{\"offset\":0}",
    "{\"alias\":\"guest-a\",\"contacts\":\"guest-a@example.com\"}",
    "{\"case\":1,\"profile\":1,\"role\":\"subject\"}",
    "{\"case\":1,\"text\":\"Seen.\",\"source\":\"camera\"}",
    "{\"case\":1,\"what\":\"Ring\",\"due\":\"2026-12-11\"}",
    "{\"case\":1,\"profile\":1,\"outcome\":\"banned\",\"from\":\"2026-12-11\",\"until\":\"2026-12-12\"}",
};

static void require(bool holds) {
    if (!holds) abort();
}

static size_t take(const uint8_t *data, size_t size, size_t place) {
    size_t length = data[place];
    place++;
    if (length > size - place) length = size - place;
    memcpy(arguments, data + place, length);
    arguments[length] = 0;
    return place + length;
}

static void check_step(void) {
    uint32_t count = ask_bench_outputs();
    uint32_t replies = 0;
    cases_viewed seen;
    require(count >= 1u && count <= 3u);
    require(ask_bench_viewed(&seen));
    require(seen.outcome >= CASES_SEEN_ALLOWED && seen.outcome <= CASES_SEEN_INVALID);
    for (uint32_t index = 0; index < count; index++) replies += ask_bench_output_kind(index) == CASES_CALL_REPLY ? 1u : 0u;
    require(replies == 1u && ask_bench_count_of(CASES_VIEWED) == 1u);
    require(ask_bench_fold_outputs() == EVTEST_OK);
}

static size_t one_step(const uint8_t *data, size_t size, size_t place) {
    uint8_t choice = data[place];
    uint16_t tool = choice % CASES_TOOLS;
    uint32_t person = 1u + (uint32_t)(choice / CASES_TOOLS) % PEOPLE;
    place++;
    if ((choice & 0x80u) != 0u || place >= size) {
        strcpy(arguments, seeds[choice % SEEDS]);
    } else {
        place = take(data, size, place);
    }
    if ((choice & 0x40u) != 0u) person = PERSON_LIMIT;
    require(ask_bench_ask_as(tool, person, arguments) == EVTEST_OK);
    if (tool == CASES_TOOL_EXPORT) {
        require(ask_bench_outputs() == 0u);
    } else {
        check_step();
    }
    return place;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t place = 0;
    require(ask_bench_reset());
    for (uint32_t step = 0; step < STEPS_MAX && place < size; step++) place = one_step(data, size, place);
    require(cases_keep_count(ask_bench_book()) <= CASES_KEEP_CASES);
    require(ask_bench_people()->count <= CASES_FILE_PROFILES && ask_bench_people()->used <= CASES_FILE_PEOPLE_POOL);
    require(ask_bench_entries()->count <= CASES_FILE_ENTRIES && ask_bench_actions()->action_count <= CASES_FILE_ACTIONS);
    return 0;
}
