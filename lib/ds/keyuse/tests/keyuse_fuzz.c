#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/keyuse/keyuse.h"

enum { RECORD = 4, KINDS = 4, TRIPLES = KINDS * KINDS * KINDS, FEW = 8, STEPS = 8, MOST_RECORDS = 4096, GUARD_BYTE = 0xA5 };

static const int64_t START = 1000000000000000;

static keyuse_row rows[TRIPLES + 1];
static uint32_t capacity;
static uint64_t used[TRIPLES];
static uint64_t told[TRIPLES];
static int64_t told_at[TRIPLES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t triple_of(uint32_t key, uint32_t version, uint32_t place) {
    require(key >= 1 && key <= KINDS && version < KINDS && place < KINDS);
    return ((key - 1) * KINDS + version) * KINDS + place;
}

static uint32_t enter(const keyuse_report *report) {
    uint32_t triple = triple_of(report->key, report->version, report->place);
    require(report->times > 0 && report->last_us > 0);
    told[triple] += report->times;
    require(told[triple] <= used[triple]);
    return triple;
}

static void use_once(const uint8_t *record, int64_t now) {
    uint16_t key = (record[1] % KINDS + 1) & UINT16_MAX;
    uint16_t place = record[3] % KINDS & UINT16_MAX;
    keyuse_use use = {now, record[2] % KINDS, key, place};
    keyuse_report pushed;
    keyuse_answer answer;
    used[triple_of(use.key, use.version, use.place)]++;
    answer = keyuse_add(rows, capacity, &use, &pushed);
    require(answer == KEYUSE_ADDED || (answer == KEYUSE_PUSHED && capacity < TRIPLES));
    if (answer == KEYUSE_PUSHED) enter(&pushed);
}

static bool take_once(int64_t now) {
    keyuse_report next;
    uint32_t triple;
    int64_t before;
    if (!keyuse_take(rows, capacity, now, &next)) return false;
    triple = enter(&next);
    before = told_at[triple];
    require(capacity < TRIPLES || before == 0 || now < before || now - before >= KEYUSE_HOUR_US);
    told_at[triple] = now;
    return true;
}

static void finish(void) {
    static keyuse_row guard;
    for (uint32_t index = 0; index < TRIPLES; index++) told_at[index] = 0;
    for (uint32_t index = 0; index <= TRIPLES && take_once(INT64_MAX); index++) require(index < TRIPLES);
    for (uint32_t index = 0; index < TRIPLES; index++) require(used[index] == told[index]);
    memset(&guard, GUARD_BYTE, sizeof guard);
    require(memcmp(&rows[capacity], &guard, sizeof guard) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const int64_t steps[STEPS] = {0, 1, KEYUSE_HOUR_US / 2, KEYUSE_HOUR_US - 1, KEYUSE_HOUR_US, -KEYUSE_HOUR_US, -1, 0};
    int64_t now = START;
    capacity = size == 0 || data[0] >= FEW ? TRIPLES : data[0];
    memset(rows, GUARD_BYTE, sizeof rows);
    memset(rows, 0, capacity * sizeof rows[0]);
    memset(used, 0, sizeof used);
    memset(told, 0, sizeof told);
    memset(told_at, 0, sizeof told_at);
    for (size_t place = 1; place + RECORD <= size && place < MOST_RECORDS * RECORD; place += RECORD) {
        now += steps[data[place] % STEPS];
        if (data[place] / STEPS % 3 == 0) take_once(now);
        else use_once(data + place, now);
    }
    finish();
    return 0;
}
