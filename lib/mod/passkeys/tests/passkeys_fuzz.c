#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/passkeys/tests/passkeys_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JOURNAL_REOPEN = 1048576, PEOPLE = 40, STEPS_MOST = 24, REFOLD_EVERY = 64, KINDS = 9 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

static passkeys_state copy;
static bool opened;
static int64_t now_us;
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

static uint32_t number_near(reader *input, uint32_t last) {
    uint32_t back = take(input, 1);
    if (back == 255u) return take(input, 4) | 1u;
    if (back < 128u) return last < UINT32_MAX ? last + 1u : last;
    return back - 127u <= last ? last - (back - 128u) : 1u;
}

static int64_t time_near(reader *input) {
    static const int64_t second = PASSKEYS_BENCH_SECOND;
    uint32_t pick = take(input, 1);
    if (pick == 0u) return INT64_MIN;
    if (pick < 4u) return INT64_MAX - pick;
    if (pick < 64u) now_us += (int64_t)take(input, 2) * 60 * second;
    return now_us + (int64_t)(pick % 3u) * second;
}

static void step_added(reader *input) {
    passkeys_added event = passkeys_bench_adding(number_near(input, passkeys_bench_keys()->last), take(input, 1) % PEOPLE + 1u);
    event.how = (uint8_t)(take(input, 1) % 4u + 1u);
    event.act = take(input, 1) % 3u;
    require(passkeys_bench_add_with(&event, passkeys_bench_id(take(input, 1) % 8u == 0u ? 1u : event.key), "name") == EVTEST_OK);
}

static void step_opened(reader *input, int64_t time_us) {
    const passkeys_keys *keys = passkeys_bench_keys();
    uint32_t place = take(input, 2) % (keys->count + 1u);
    const passkeys_key *row = place < keys->count ? &keys->rows[place] : &keys->rows[0];
    passkeys_session_opened event = {.kind = PASSKEYS_BROWSER, .session = number_near(input, passkeys_bench_sessions()->last)};
    event.person = place < keys->count && row->person > 0u ? row->person : take(input, 1) + 1u;
    event.key = row->key > 0u ? row->key : 1u;
    event.until_us = take(input, 1) % 4u == 0u ? INT64_MAX : now_us + (int64_t)take(input, 3) * PASSKEYS_BENCH_SECOND;
    require(passkeys_bench_step(PASSKEYS_BENCH_OPENED, &event, sizeof event, time_us) == EVTEST_OK);
}

static void step_key(reader *input, uint32_t pick, int64_t time_us) {
    uint32_t key = number_near(input, passkeys_bench_keys()->last);
    const passkeys_key *row = passkeys_key_of(passkeys_bench_keys(), key);
    uint32_t person = row == NULL || take(input, 1) % 8u == 0u ? take(input, 1) + 1u : row->person;
    passkeys_used used = {.key = key, .person = person, .counter = take(input, 4), .purpose = PASSKEYS_FOR_ACT};
    if (pick == 0u) require(passkeys_bench_step(PASSKEYS_BENCH_USED, &used, sizeof used, time_us) == EVTEST_OK);
    if (pick == 1u) require(passkeys_bench_refuse(key, take(input, 4) | 1u, time_us));
    if (pick == 2u) require(passkeys_bench_remove(key, person, (uint8_t)(take(input, 1) % 3u + 1u)));
}

static void one_step(reader *input) {
    uint32_t pick = take(input, 1) % KINDS;
    int64_t time_us = time_near(input);
    uint32_t session = number_near(input, passkeys_bench_sessions()->last);
    if (pick < 3u) step_key(input, pick, time_us);
    if (pick == 3u) step_added(input);
    if (pick == 4u || pick == 5u) step_opened(input, time_us);
    if (pick == 6u) require(passkeys_bench_keep(session, now_us + (int64_t)take(input, 4) * 1000 + 1, time_us));
    if (pick == 7u) require(take(input, 1) % 2u == 0u ? passkeys_bench_end(session, PASSKEYS_SIGNED_OUT)
                                                      : passkeys_bench_remove_person(take(input, 1) % PEOPLE + 1u));
    if (pick == 8u) require(passkeys_bench_tick(time_us));
}

static bool same_id(const passkeys_key *one, const passkeys_key *other) {
    return one->id_bytes == other->id_bytes && memcmp(one->key_id, other->key_id, one->id_bytes) == 0;
}

static void check_keys(void) {
    const passkeys_keys *keys = passkeys_bench_keys();
    require(keys->count <= PASSKEYS_KEYS_MOST);
    for (uint32_t index = 0; index < keys->count; index++) {
        const passkeys_key *row = &keys->rows[index];
        passkeys_id key_id = {.bytes = row->key_id, .length = row->id_bytes};
        require(row->key != 0u && row->key <= keys->last && (index == 0u || keys->rows[index - 1u].key < row->key));
        require(passkeys_count_of(keys, row->person) <= PASSKEYS_KEYS_PER_PERSON);
        require(passkeys_may_add(keys, row->person, key_id) == PASSKEYS_ID_KNOWN);
        for (uint32_t other = 0; other < index; other++) require(!same_id(&keys->rows[other], row));
    }
}

static void check_sessions(void) {
    const passkeys_sessions *sessions = passkeys_bench_sessions();
    require(sessions->count <= PASSKEYS_SESSIONS_MOST);
    for (uint32_t index = 0; index < sessions->count; index++) {
        const passkeys_session *row = &sessions->rows[index];
        const passkeys_key *key = passkeys_key_of(passkeys_bench_keys(), row->key);
        require(row->session <= sessions->last && (index == 0u || sessions->rows[index - 1u].session < row->session));
        require(key != NULL && key->person == row->person);
        require(passkeys_sessions_of(sessions, row->person) <= PASSKEYS_SESSIONS_PER_PERSON);
    }
    require(sessions->count == 0u || passkeys_bench_wake_s() > 0u);
}

static void check_refold(void) {
    copy.keys = *passkeys_bench_keys();
    copy.sessions = *passkeys_bench_sessions();
    require(evtest_kit_refold(passkeys_bench_kit()) == EVTEST_OK);
    require(memcmp(&copy.keys, passkeys_bench_keys(), sizeof copy.keys) == 0);
    require(memcmp(&copy.sessions, passkeys_bench_sessions(), sizeof copy.sessions) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size};
    if (!opened || passkeys_bench_kit()->journal_used > JOURNAL_REOPEN || passkeys_bench_keys()->last > INT32_MAX ||
        passkeys_bench_sessions()->last > INT32_MAX) {
        require(passkeys_bench_open(false));
        now_us = passkeys_bench_t0;
        opened = true;
    }
    for (unsigned index = 0; index < STEPS_MOST && input.position < input.size; index++) {
        one_step(&input);
        require(!evtest_kit_spoiled(passkeys_bench_kit()));
    }
    check_keys();
    check_sessions();
    if (++runs % REFOLD_EVERY == 0u) check_refold();
    return 0;
}
