#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landbook/landbook.h"

enum { RECORD = 3, NUMBERS = 256, CAPACITY = 40, CHECKS = 3, TREES = 4, MACHINES = 4, SAID = 3 };

static const uint32_t machines[MACHINES] = {0, 1, 5, 31};

typedef struct list {
    landbook_run runs[NUMBERS];
    uint32_t count;
} list;

static landbook_row g_rows[CAPACITY + 1];
static landbook_run g_first[NUMBERS];
static bool g_used[NUMBERS];
static list g_list;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool same_key(const landbook_run *run, const landbook_key *key) {
    return run->key.tree == key->tree && run->key.check == key->check;
}

static bool listed(const landbook_key *key, uint32_t machine, landbook_said said) {
    for (uint32_t index = 0; index < g_list.count; index++) {
        const landbook_run *run = &g_list.runs[index];
        if (same_key(run, key) && run->machine == machine && run->said == said) return true;
    }
    return false;
}

static landbook_seen look(const landbook_key *key) {
    landbook_seen seen = {0};
    for (uint32_t index = 0; index < g_list.count; index++) {
        if (!same_key(&g_list.runs[index], key)) continue;
        if (g_list.runs[index].said == LANDBOOK_RED) seen.reds++;
        else seen.green = true;
    }
    for (uint32_t index = 0; index < MACHINES; index++) seen.red_machines += listed(key, machines[index], LANDBOOK_RED) ? 1u : 0u;
    return seen;
}

static bool is_known(const landbook_run *run) {
    bool newer = true;
    for (uint32_t index = 0; index < g_list.count; index++) {
        if (g_list.runs[index].number == run->number) return true;
        if (same_key(&g_list.runs[index], &run->key) && g_list.runs[index].number > run->number) newer = false;
    }
    return run->said == LANDBOOK_GREEN && !newer && listed(&run->key, run->machine, LANDBOOK_GREEN);
}

static landbook_rc enter(const landbook_run *run) {
    if (run->said == LANDBOOK_MACHINE_FAILED || is_known(run)) return LANDBOOK_SEEN;
    if (run->said == LANDBOOK_RED && look(&run->key).reds == LANDBOOK_REDS) return LANDBOOK_FULL;
    g_list.runs[g_list.count] = *run;
    g_list.count++;
    return LANDBOOK_ADDED;
}

static uint32_t keys_listed(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < g_list.count; index++) {
        uint32_t first = 0;
        while (!same_key(&g_list.runs[first], &g_list.runs[index].key)) first++;
        if (first == index) count++;
    }
    return count;
}

static bool may_push_out(uint32_t capacity) {
    return keys_listed() > (capacity < LANDBOOK_SLOTS ? capacity : LANDBOOK_SLOTS);
}

static bool contradicted(uint32_t check, uint32_t machine) {
    for (uint32_t tree = 0; tree < TREES; tree++) {
        landbook_key key = {tree, check};
        if (!listed(&key, machine, LANDBOOK_RED)) continue;
        for (uint32_t index = 0; index < MACHINES; index++) {
            if (machines[index] != machine && listed(&key, machines[index], LANDBOOK_GREEN)) return true;
        }
    }
    return false;
}

static uint32_t doubts(uint32_t machine) {
    uint32_t count = 0;
    for (uint32_t check = 0; check < CHECKS; check++) {
        uint32_t others = 0;
        for (uint32_t index = 0; index < MACHINES; index++) {
            if (machines[index] != machine && contradicted(check, machines[index])) others++;
        }
        if (others == 0 && contradicted(check, machine)) count++;
    }
    return count;
}

static void compare(uint32_t capacity) {
    for (uint32_t check = 0; check < CHECKS; check++) {
        bool unsteady = false;
        for (uint32_t tree = 0; tree < TREES; tree++) {
            landbook_key key = {tree, check};
            landbook_seen wanted = look(&key);
            landbook_seen seen = landbook_look(g_rows, capacity, &key);
            require(seen.reds == wanted.reds && seen.red_machines == wanted.red_machines && seen.green == wanted.green);
            unsteady = unsteady || (wanted.reds != 0 && wanted.green);
        }
        require(landbook_unsteady(g_rows, capacity, check) == unsteady);
    }
    for (uint32_t index = 0; index < MACHINES; index++) {
        require(landbook_doubts(g_rows, capacity, machines[index]) == doubts(machines[index]));
    }
}

static const landbook_run *run_of(const uint8_t *record) {
    uint32_t number = record[0];
    if (!g_used[number]) {
        g_first[number] = (landbook_run){.key = {record[1] % TREES, record[1] / TREES % CHECKS},
                                         .number = number,
                                         .machine = machines[record[2] % MACHINES],
                                         .said = (landbook_said)(record[2] / MACHINES % SAID)};
    }
    g_used[number] = true;
    return &g_first[number];
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t capacity = size == 0 ? 1 : data[0] % CAPACITY + 1u;
    landbook_row guard;
    memset(&guard, 0xA5, sizeof guard);
    memset(g_rows, 0, sizeof g_rows);
    memset(g_used, 0, sizeof g_used);
    g_list.count = 0;
    g_rows[capacity] = guard;
    for (size_t at = 1; at + RECORD <= size; at += RECORD) {
        const landbook_run *run = run_of(data + at);
        landbook_rc wanted = enter(run);
        landbook_rc answer = landbook_add(g_rows, capacity, run);
        require(memcmp(&g_rows[capacity], &guard, sizeof guard) == 0);
        require(answer == wanted || (answer == LANDBOOK_PUSHED_OUT && wanted == LANDBOOK_ADDED && may_push_out(capacity)));
        if (answer == LANDBOOK_PUSHED_OUT) return 0;
    }
    compare(capacity);
    return 0;
}
