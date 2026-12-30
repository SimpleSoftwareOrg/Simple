#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/acts/tests/acts_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JOURNAL_REOPEN = 1048576, STEPS_MOST = 24, REFOLD_EVERY = 64, PICKS = 19, FILL_MOST = 24, PEOPLE_HERE = 6, HOWS = 5 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

static acts_waiting copy;
static bool opened;
static int64_t now_us;
static uint32_t last_key;
static uint32_t runs;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(reader *input, unsigned bytes) {
    uint32_t value = 0;
    for (unsigned index = 0; index < bytes && input->position < input->size; index++) {
        value = value << 8 | input->data[input->position++];
    }
    return value;
}

static uint32_t person_near(reader *input) {
    return take(input, 1) % PEOPLE_HERE + 1u;
}

static int64_t time_near(reader *input) {
    uint32_t pick = take(input, 1);
    if (pick == 0u) return INT64_MIN;
    if (pick < 3u) return INT64_MAX - pick;
    if (pick < 32u) now_us += (int64_t)take(input, 2) * acts_bench_minute_us;
    return now_us + (int64_t)(pick % 3u) * ACTS_BENCH_SECOND;
}

static uint64_t act_near(reader *input) {
    const acts_waiting *waiting = acts_bench_waiting();
    uint32_t place = take(input, 1);
    return place < 250u && waiting->count > 0u ? waiting->rows[place % waiting->count].act : place + 1u;
}

static void step_ask(reader *input, int64_t time_us) {
    uint32_t pick = take(input, 1);
    acts_asked event = acts_bench_question((uint16_t)(take(input, 1) % ACTS_FAULT_WITHOUT_GUARD + 1u),
                                           (uint8_t)(pick % ACTS_PART_APPLICATION + 1u), take(input, 1) % 32u);
    event.asker = pick % 7u;
    event.asker_class = (uint8_t)(pick % ACTS_ASKER_MACHINE + 1u);
    event.whose = take(input, 1) % 4u == 0u ? ACTS_BENCH_TEAM : person_near(input);
    event.until_us = pick > 200u ? INT64_MAX : now_us + (int64_t)take(input, 2) * acts_bench_minute_us;
    require(acts_bench_ask_with(&event, "Text of the act.", pick % 2u == 0u ? "" : "scope", time_us) != 0u);
}

static void step_fill(reader *input) {
    uint32_t asker = take(input, 1) % 7u;
    uint32_t count = take(input, 1) % FILL_MOST;
    uint32_t reference = take(input, 1) + 100u;
    if (now_us > INT64_MAX - acts_bench_week_us) return;
    for (uint32_t index = 0; index < count; index++) {
        acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, reference + index);
        event.asker = asker;
        event.until_us = INT64_MAX;
        require(acts_bench_ask_with(&event, "Text of the act.", "", now_us) != 0u);
    }
}

static bool belongs_to(const acts_open *row, uint32_t person) {
    return row->whose == person && (row->kind == ACTS_NEW_PASSKEY || row->kind == ACTS_MONEY_LIMIT);
}

static bool may_be_theirs(const acts_open *row, uint32_t person) {
    acts_rights rights = acts_bench_rights();
    for (uint32_t index = 0; index < rights.members->count; index++) {
        const people_person *member = &rights.members->rows[index];
        if (member->person != person) continue;
        return member->owner != 0u || belongs_to(row, person) || row->kind == ACTS_NEW_VERSION;
    }
    return false;
}

static void check_accepted(const acts_agreed *event, const acts_accepted *accepted, int64_t time_us) {
    const acts_open *row = acts_bench_row(event->act);
    const acts_open *earlier = acts_of(&copy, event->act);
    require(earlier != NULL && earlier->person == 0u && time_us >= 0 && time_us < earlier->until_us);
    require(row != NULL && may_be_theirs(row, event->person) && row->person == event->person);
    require(row->agreed_us == time_us && row->until_us == accepted->until_us && accepted->until_us > time_us);
    require(row->reference == event->reference && row->asking_part == event->asking_part);
}

static void check_yes(const acts_agreed *event, int64_t time_us) {
    acts_accepted accepted;
    require(acts_bench_count(ACTS_BENCH_ACCEPTED) + acts_bench_count(ACTS_BENCH_NOT_COUNTED) == 1u);
    require(acts_bench_count(ACTS_BENCH_ENDED) == 0u);
    if (acts_bench_yes_heard(event->act, &accepted)) {
        check_accepted(event, &accepted, time_us);
        return;
    }
    require(acts_bench_why(event->act) != 0u && memcmp(&copy, acts_bench_waiting(), sizeof copy) == 0);
}

static uint32_t first_key_of(uint32_t person) {
    const passkeys_keys *keys = acts_bench_rights().keys;
    for (uint32_t index = 0; index < keys->count; index++) {
        if (keys->rows[index].person == person) return keys->rows[index].key;
    }
    return acts_bench_key_of(person);
}

static void step_yes(reader *input, int64_t time_us) {
    uint64_t act = act_near(input);
    acts_agreed event = acts_bench_yes(act, person_near(input));
    uint32_t pick = take(input, 1);
    copy = *acts_bench_waiting();
    event.key = first_key_of(event.person);
    if (pick < 8u) event.reference++;
    if (pick >= 8u && pick < 16u) event.asking_part = (uint8_t)(event.asking_part % ACTS_PART_APPLICATION + 1u);
    if (pick >= 16u && pick < 24u) event.key = pick;
    require(acts_bench_agree_with(&event, time_us));
    check_yes(&event, time_us);
}

static bool is_here(uint32_t person) {
    const people_members *members = acts_bench_rights().members;
    for (uint32_t index = 0; index < members->count; index++) {
        if (members->rows[index].person == person) return true;
    }
    return false;
}

static void step_people(reader *input, uint32_t pick) {
    uint32_t person = person_near(input);
    if (pick == 9u) require(acts_bench_remove_person(person));
    if (pick == 10u) require(acts_bench_join(person, ACTS_BENCH_TEAM));
    if (pick == 11u) require(acts_bench_leave(person, ACTS_BENCH_TEAM));
    if (pick == 12u && last_key < UINT16_MAX) (void)acts_bench_add_key(++last_key, person);
    if (pick == 13u && !is_here(person)) require(acts_bench_add_member(person, take(input, 1) % 2u == 0u));
}

static void check_tick(int64_t time_us) {
    const acts_waiting *waiting = acts_bench_waiting();
    if (time_us == INT64_MIN) return;
    for (uint32_t index = 0; index < waiting->count; index++) require(time_us < waiting->rows[index].until_us);
}

static void one_step(reader *input) {
    uint32_t pick = take(input, 1) % PICKS;
    int64_t time_us = time_near(input);
    if (pick < 5u) step_ask(input, time_us);
    if (pick >= 5u && pick < 9u) step_yes(input, time_us);
    if (pick >= 9u && pick < 14u) step_people(input, pick);
    if (pick == 14u) require(acts_bench_end(act_near(input), (uint8_t)(take(input, 1) % HOWS + 1u), time_us));
    if (pick == 15u || pick == 16u) step_fill(input);
    if (pick < 17u) return;
    require(acts_bench_tick(time_us));
    check_tick(time_us);
}

static bool same_question(const acts_open *one, const acts_open *other) {
    return one->kind == other->kind && one->asking_part == other->asking_part && one->reference == other->reference &&
           memcmp(one->subject_digest, other->subject_digest, sizeof one->subject_digest) == 0;
}

static void check_rows(void) {
    const acts_waiting *waiting = acts_bench_waiting();
    require(waiting->count <= ACTS_OPEN_MOST);
    for (uint32_t index = 0; index < waiting->count; index++) {
        const acts_open *row = &waiting->rows[index];
        uint32_t from_asker = 1;
        for (uint32_t other = 0; other < index; other++) {
            const acts_open *earlier = &waiting->rows[other];
            require(earlier->act < row->act && !same_question(earlier, row));
            if (earlier->asker == row->asker && earlier->asker_class == row->asker_class) from_asker++;
        }
        require(from_asker <= ACTS_FROM_ONE_ASKER_MOST && (row->person == 0u) == (row->agreed_us == 0));
    }
    require(waiting->count == 0u || acts_bench_wake_s() > 0u);
}

static void check_refold(void) {
    copy = *acts_bench_waiting();
    require(evtest_kit_refold(acts_bench_kit()) == EVTEST_OK);
    require(memcmp(&copy, acts_bench_waiting(), sizeof copy) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size};
    if (!opened || acts_bench_kit()->journal_used > JOURNAL_REOPEN) {
        require(acts_bench_open_with_people());
        now_us = acts_bench_t0;
        last_key = ACTS_BENCH_NOBODY * 10;
        opened = true;
    }
    for (unsigned index = 0; index < STEPS_MOST && input.position < input.size; index++) {
        one_step(&input);
        require(!evtest_kit_spoiled(acts_bench_kit()));
        check_rows();
    }
    if (++runs % REFOLD_EVERY == 0u) check_refold();
    return 0;
}
