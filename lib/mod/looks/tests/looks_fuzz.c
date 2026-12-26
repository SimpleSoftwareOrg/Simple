#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/looks/tests/looks_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JOURNAL_REOPEN = 2097152, STEPS_MOST = 24, REFOLD_EVERY = 64, PEOPLE_HERE = 6, FILL_MOST = 96, WAITS = 2, SECOND = 1000000 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

typedef struct tally {
    int64_t day;
    uint32_t opened;
} tally;

static looks_day copy;
static tally tallies[PEOPLE_HERE + 1];
static looks_wait waits[WAITS];
static int64_t now_us;
static uint32_t runs;
static bool opened;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(reader *input) {
    return input->position < input->size ? input->data[input->position++] : 0u;
}

static uint32_t person_near(reader *input) {
    return take(input) % (PEOPLE_HERE + 1u);
}

static int64_t time_near(reader *input) {
    uint32_t pick = take(input);
    if (pick == 0u) return INT64_MIN;
    if (pick == 1u) return -1;
    if (pick == 2u) return INT64_MAX;
    if (pick < 48u) now_us += (int64_t)take(input) * 600 * SECOND;
    if (pick >= 48u && pick < 64u) return now_us - (int64_t)take(input) * 1200 * SECOND;
    return now_us;
}

static bool is_owner(uint32_t person) {
    const people_members *members = looks_bench_members();
    for (uint32_t index = 0; person != 0u && index < members->count; index++) {
        if (members->rows[index].person == person) return members->rows[index].owner != 0u;
    }
    return false;
}

static void model_opened(uint32_t person, int64_t day) {
    tally *row = &tallies[person];
    if (day > row->day) row->opened = 0;
    if (day > row->day || row->day - day > 1) row->day = day;
    row->opened++;
    require(row->opened <= LOOKS_DAY_MOST);
}

static void model_refused(uint32_t person, int64_t day) {
    tally *row = &tallies[person];
    if (row->opened == LOOKS_DAY_MOST && row->day - day > 1) row->day = day;
}

static void model_note(const looks_noted *noted, int64_t time_us) {
    require(noted->person <= PEOPLE_HERE && (noted->answer != LOOKS_OPENED || time_us >= 0));
    if (noted->person == 0u || time_us < 0) return;
    if (noted->answer == LOOKS_OPENED) model_opened(noted->person, time_us / looks_bench_day_us);
    if (noted->answer == LOOKS_REFUSED) model_refused(noted->person, time_us / looks_bench_day_us);
}

static bool has_room(uint32_t person, int64_t time_us) {
    return time_us / looks_bench_day_us > tallies[person].day || tallies[person].opened < LOOKS_DAY_MOST;
}

static uint32_t wanted_answer(const looks_asked *asked, int64_t time_us) {
    if (asked->asker_class == LOOKS_ASKER_AGENT) return LOOKS_SHAPE_ONLY;
    if (asked->asker_class != LOOKS_ASKER_PERSON || !is_owner(asked->person)) return LOOKS_REFUSED;
    return time_us >= 0 && has_room(asked->person, time_us) ? LOOKS_OPENED : LOOKS_REFUSED;
}

static void check_waits(const looks_asked *asked, uint32_t answer) {
    looks_noted noted;
    uint32_t place = 0;
    looks_begin(&waits[runs % WAITS], asked);
    require(looks_bench_noted(0, &noted) && noted.answer == answer && noted.event == asked->event);
    require(looks_may_open(waits, WAITS, &noted, &place) == (answer == LOOKS_OPENED) && place < WAITS);
    memset(waits, 0, sizeof waits);
    require(!looks_may_open(waits, WAITS, &noted, &place) && place == WAITS);
}

static void ask(const looks_asked *asked, int64_t time_us) {
    uint32_t wanted = wanted_answer(asked, time_us);
    uint32_t answer = looks_bench_answer(asked, time_us);
    looks_noted noted;
    require(answer == wanted && looks_bench_noted(0, &noted));
    model_note(&noted, time_us);
    require(looks_bench_opened(asked->person) == tallies[asked->person].opened);
    check_waits(asked, answer);
}

static void step_ask(reader *input, int64_t time_us) {
    looks_asked asked = looks_bench_question(person_near(input), take(input) + 1u);
    asked.asker_class = (take(input) % LOOKS_ASKER_MACHINE + LOOKS_ASKER_PERSON) & UINT8_MAX;
    asked.why = (take(input) % LOOKS_CHECK + LOOKS_FIND) & UINT8_MAX;
    ask(&asked, time_us);
}

static void step_fill(reader *input, int64_t time_us) {
    looks_asked asked = looks_bench_question(person_near(input), 1);
    uint32_t count = take(input) % FILL_MOST;
    for (uint32_t index = 0; index < count; index++) ask(&asked, time_us);
}

static void step_crowd(reader *input, int64_t time_us) {
    uint32_t person = person_near(input);
    uint32_t count = take(input) % LOOKS_BENCH_CROWD_MOST + 1u;
    uint32_t heard = 0;
    looks_noted noted;
    if (person == 0u) return;
    require(looks_bench_crowd_asks(person, count, time_us));
    for (; looks_bench_noted(heard, &noted); heard++) {
        require(noted.answer != LOOKS_OPENED || (is_owner(person) && has_room(person, time_us)));
        model_note(&noted, time_us);
    }
    require(heard == count && looks_bench_opened(person) == tallies[person].opened);
}

static void step_people(reader *input) {
    uint32_t person = person_near(input);
    if (person == 0u) return;
    if (take(input) % 2u == 0u) require(looks_bench_remove(person));
    else require(looks_bench_add(person, take(input) % 4u != 0u));
}

static void one_step(reader *input) {
    uint32_t pick = take(input) % 8u;
    int64_t time_us = time_near(input);
    if (pick < 4u) step_ask(input, time_us);
    if (pick == 4u || pick == 5u) step_fill(input, time_us);
    if (pick == 6u) step_crowd(input, time_us);
    if (pick == 7u) step_people(input);
    require(looks_bench_day()->waiting == 0u && !evtest_kit_spoiled(looks_bench_kit()));
}

static void check_refold(void) {
    copy = *looks_bench_day();
    looks_bench_forget();
    require(evtest_kit_refold(looks_bench_kit()) == EVTEST_OK);
    require(memcmp(&copy, looks_bench_day(), sizeof copy) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size};
    if (!opened || looks_bench_kit()->journal_used > JOURNAL_REOPEN) {
        require(looks_bench_open_with_people());
        memset(tallies, 0, sizeof tallies);
        now_us = looks_bench_t0;
        opened = true;
    }
    for (unsigned index = 0; index < STEPS_MOST && input.position < input.size; index++) one_step(&input);
    if (++runs % REFOLD_EVERY == 0u) check_refold();
    return 0;
}
