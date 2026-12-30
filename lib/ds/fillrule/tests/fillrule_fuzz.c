#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/fillrule/fillrule.h"
#include "lib/sim/simrng/simrng.h"

enum {
    LOOKS = 200,
    HOLE_ONE_IN = 24,
    LARGE_ONE_IN = 4,
    WILD_ONE_IN = 16,
    BACK_ONE_IN = 97,
    CALM_ONE_IN = 3,
    PACES = 4,
    LATE_SECONDS = 1000000,
    START_S = 100000
};

static const uint64_t SMALL_SIZE = 1000000000000;

typedef struct fuzz_look {
    uint8_t kind;
    uint8_t pace;
    uint16_t apart_s;
    uint64_t free;
    uint64_t floor;
} fuzz_look;

typedef struct past_look {
    uint64_t at_s;
    uint64_t loss_per_s;
    bool entered;
    bool near;
    bool rush;
} past_look;

static fuzz_look g_look;
static uint8_t g_bytes[LOOKS * sizeof(fuzz_look)];
static uint64_t g_shape;
static fillrule g_disk;
static fillrule_reading g_reading;
static past_look g_past[LOOKS];
static uint32_t g_count;
static uint64_t g_entered_s;
static uint64_t g_entered_free;
static fillrule_verdict g_verdict;
static uint64_t g_losses[LOOKS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void fill(const uint8_t *data, size_t size) {
    simrng_t random;
    uint64_t seed = size;
    for (size_t index = 0; index < size; index++) seed = seed * 31 + data[index];
    simrng_seed(&random, seed);
    g_shape = simrng_below(&random, UINT16_MAX);
    for (size_t index = 0; index < sizeof g_bytes; index++) g_bytes[index] = (uint8_t)simrng_below(&random, UINT8_MAX + 1u);
    if (size != 0) memcpy(g_bytes, data, size < sizeof g_bytes ? size : sizeof g_bytes);
}

static void begin(void) {
    bool large = g_shape % LARGE_ONE_IN == 0;
    memset(&g_disk, 0, sizeof g_disk);
    g_count = 0;
    g_reading = (fillrule_reading){.at_s = START_S, .size = large ? UINT64_MAX : SMALL_SIZE};
    if (large) g_reading.at_s = UINT64_MAX - LATE_SECONDS + g_shape;
    g_reading.free = g_reading.size;
    g_reading.floor = g_reading.size / 20;
}

static void move_time(void) {
    uint64_t most_s = g_shape % 2 == 0 ? 240 : 900;
    uint64_t apart_s = g_look.apart_s % most_s;
    if (g_look.kind % HOLE_ONE_IN == 1) apart_s = g_look.apart_s;
    if (g_look.apart_s % BACK_ONE_IN == 0) {
        g_reading.at_s -= g_look.kind;
        return;
    }
    g_reading.at_s = apart_s > UINT64_MAX - g_reading.at_s ? UINT64_MAX : g_reading.at_s + apart_s;
}

static void move_free(void) {
    uint64_t part = g_reading.size / 200000 * (1 + g_look.pace % PACES);
    uint64_t loss = part * (g_look.apart_s % 900) / 100;
    if (g_look.kind % WILD_ONE_IN == 0) {
        g_reading.free = g_look.free % g_reading.size;
        if (g_look.pace % PACES == 0 && g_reading.size <= SMALL_SIZE) g_reading.free = g_reading.size + 1;
        return;
    }
    if (g_look.kind % CALM_ONE_IN == g_shape % CALM_ONE_IN) return;
    g_reading.free = g_reading.free > loss ? g_reading.free - loss : g_reading.size / 2;
}

static void next_reading(void) {
    if (g_look.floor % HOLE_ONE_IN == 0) g_reading.floor = g_look.floor % g_reading.size;
    if (g_look.floor % BACK_ONE_IN == 1) g_reading.size = g_reading.size == SMALL_SIZE ? SMALL_SIZE - 1 : g_reading.size;
    if (g_look.floor % BACK_ONE_IN == 2) g_reading.floor = 0;
    move_time();
    move_free();
}

static void remember(void) {
    past_look *own = &g_past[g_count];
    *own = (past_look){.at_s = g_reading.at_s, .entered = true};
    if (g_count != 0) own->entered = g_reading.at_s - g_entered_s >= 180;
    if (g_count != 0 && own->entered && g_entered_free > g_reading.free) {
        own->loss_per_s = (g_entered_free - g_reading.free) / (g_reading.at_s - g_entered_s);
    }
    if (own->entered) {
        g_entered_s = g_reading.at_s;
        g_entered_free = g_reading.free;
    }
    g_count++;
}

static uint32_t collect(uint64_t window_s) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < g_count; index++) {
        if (g_past[index].entered && g_reading.at_s - g_past[index].at_s <= window_s) g_losses[count++] = g_past[index].loss_per_s;
    }
    return count;
}

static uint64_t covered_s(void) {
    uint32_t index = 0;
    while (!g_past[index].entered || g_reading.at_s - g_past[index].at_s > 21600) index++;
    return g_entered_s - g_past[index].at_s;
}

static void sort_losses(uint32_t count) {
    for (uint32_t index = 2; index < count; index++) {
        uint64_t loss = g_losses[index];
        uint32_t place = index;
        while (place > 1 && g_losses[place - 1] > loss) {
            g_losses[place] = g_losses[place - 1];
            place--;
        }
        g_losses[place] = loss;
    }
}

static bool plain_pace(uint64_t window_s, uint64_t *loss_per_s) {
    uint32_t count = collect(window_s);
    *loss_per_s = 0;
    if (count < 4 || covered_s() < 1800) return false;
    sort_losses(count);
    *loss_per_s = g_losses[count / 2];
    return true;
}

static bool was_rush(void) {
    for (uint32_t index = 0; index < g_count; index++) {
        if (g_past[index].rush && g_reading.at_s - g_past[index].at_s < 1800) return true;
    }
    return false;
}

static bool was_near_long(void) {
    uint32_t index = g_count;
    while (index > 0 && g_past[index - 1].near) index--;
    return index < g_count && g_reading.at_s - g_past[index].at_s >= 600;
}

static fillrule_verdict plain_verdict(bool is_calm) {
    unsigned __int128 ten_times_free = (unsigned __int128)g_reading.free * 10;
    bool clear = ten_times_free >= (unsigned __int128)g_reading.floor * 11 - g_reading.floor % 10;
    if (g_reading.free == 0 || g_reading.free < g_reading.floor) return FILLRULE_LOW;
    if (!clear && g_verdict == FILLRULE_LOW) return FILLRULE_LOW;
    if (g_past[g_count - 1].rush || was_near_long()) return FILLRULE_FILLS;
    return is_calm && clear && !was_rush() ? FILLRULE_FINE : g_verdict;
}

static uint64_t plain_full(uint64_t loss_per_s) {
    unsigned __int128 full_s = g_reading.at_s;
    if (loss_per_s == 0) return 0;
    full_s += g_reading.free / loss_per_s;
    return full_s > UINT64_MAX ? UINT64_MAX : (uint64_t)full_s;
}

static bool is_within(uint64_t bytes, uint64_t loss_per_s, uint64_t seconds) {
    return loss_per_s != 0 && bytes < (unsigned __int128)loss_per_s * (seconds + 1);
}

static void check_look(fillrule_answer answer) {
    uint64_t room = g_reading.free > g_reading.floor ? g_reading.free - g_reading.floor : 0;
    uint64_t long_loss = 0;
    uint64_t short_loss = 0;
    past_look *own = &g_past[g_count - 1];
    bool known = plain_pace(21600, &long_loss);
    plain_pace(1800, &short_loss);
    own->near = is_within(room, long_loss, 43200);
    own->rush = is_within(g_reading.free, short_loss, 21600);
    g_verdict = plain_verdict(known && !is_within(room, long_loss, 64800));
    require(answer.verdict == g_verdict);
    require(answer.full_s == plain_full(own->rush ? short_loss : long_loss));
    require(g_reading.free >= g_reading.floor || answer.verdict == FILLRULE_LOW);
}

static void step(void) {
    uint64_t size = g_disk.size;
    uint64_t looked_s = g_disk.looked_s;
    fillrule_answer answer = fillrule_look(&g_disk, &g_reading);
    if (g_reading.free > g_reading.size) {
        require(answer.verdict == FILLRULE_UNKNOWN && answer.full_s == 0 && g_disk.looked_s == looked_s);
        return;
    }
    if (g_reading.size != size || g_reading.at_s < looked_s) {
        g_count = 0;
        g_verdict = FILLRULE_FINE;
    }
    remember();
    check_look(answer);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fill(data, size);
    begin();
    for (size_t place = 0; place < sizeof g_bytes; place += sizeof g_look) {
        memcpy(&g_look, g_bytes + place, sizeof g_look);
        next_reading();
        step();
    }
    return 0;
}
