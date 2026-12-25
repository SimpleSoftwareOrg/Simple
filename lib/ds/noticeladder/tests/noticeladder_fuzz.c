#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/noticeladder/noticeladder.h"

enum { STAGES = 3, HEIRS = 4, KINDS = 6, FEW = 4, NEAR_S = 512, AGENT = 1, LEAD = 2, OWNERS = 3, PERSON = 4, GOES = 3 };

typedef struct fuzz_input {
    uint64_t since_s;
    uint64_t now_s;
    uint32_t steps[STAGES];
    uint32_t minutes[STAGES];
    uint32_t step;
    uint32_t reachable;
    uint32_t bits;
} fuzz_input;

typedef struct fuzz_heirs {
    uint32_t steps[HEIRS];
    uint32_t count;
} fuzz_heirs;

static fuzz_input g_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void bring_values_near(void) {
    if (g_input.bits % 2 == 0) return;
    for (uint32_t place = 0; place < STAGES; place++) {
        g_input.steps[place] %= KINDS;
        g_input.minutes[place] %= FEW;
    }
    g_input.step %= KINDS;
    g_input.now_s = g_input.since_s + g_input.now_s % NEAR_S;
}

static bool row_right(void) {
    bool seen[PERSON + 1] = {false};
    bool ended = false;
    uint32_t last = 0;
    uint32_t wait = 1;
    for (uint32_t place = 0; place < STAGES; place++) {
        uint32_t step = g_input.steps[place];
        ended = ended || step == 0;
        if (step == 0) continue;
        if (ended || step > PERSON || seen[step] || wait == 0) return false;
        seen[step] = true;
        last = step;
        wait = g_input.minutes[place];
    }
    return last >= OWNERS;
}

static uint32_t index_of(uint32_t step) {
    for (uint32_t place = 0; place < STAGES && step != 0; place++) {
        if (g_input.steps[place] == step) return place;
    }
    return STAGES;
}

static uint32_t final_step(void) {
    uint32_t final = 0;
    for (uint32_t place = 0; place < STAGES; place++) final = g_input.steps[place] != 0 ? g_input.steps[place] : final;
    return final;
}

static bool can_hear(uint32_t step) {
    static const uint32_t divisors[PERSON + 1] = {1, 1, 2, 4, 8};
    return step >= AGENT && step <= PERSON && g_input.reachable / divisors[step] % 2 == 1;
}

static bool held(void) {
    return g_input.bits / 2 % 2 == 1;
}

static bool hurt(void) {
    return g_input.bits / 4 % 2 == 1;
}

static bool kept(void) {
    return held() && can_hear(LEAD);
}

static uint32_t begin_of(uint32_t old) {
    uint32_t agent = index_of(AGENT);
    if (index_of(old) < STAGES) return index_of(old) + 1;
    return old == LEAD && agent < STAGES ? agent + 1 : 0;
}

static fuzz_heirs heirs_of(uint32_t old) {
    fuzz_heirs heirs = {.count = 0};
    uint32_t end = kept() ? index_of(LEAD) : STAGES;
    for (uint32_t place = begin_of(old); place < end; place++) {
        uint32_t step = g_input.steps[place];
        bool hears = kept() ? step == AGENT && can_hear(AGENT) : can_hear(step) || step == final_step();
        if (step == 0 || !hears) continue;
        heirs.steps[heirs.count] = step;
        heirs.count++;
    }
    if (!kept()) return heirs;
    heirs.steps[heirs.count] = LEAD;
    heirs.count++;
    return heirs;
}

static bool ends(uint32_t old) {
    uint32_t place = index_of(old);
    bool behind_the_lead = place < STAGES && index_of(LEAD) < place;
    if (place < STAGES && old == final_step()) return true;
    return kept() && (old == LEAD || behind_the_lead);
}

static uint64_t end_of(uint64_t from_s, uint32_t step) {
    uint64_t wait_s = g_input.minutes[index_of(step)] * UINT64_C(60);
    uint64_t sum_s = from_s + wait_s;
    return sum_s < from_s ? UINT64_MAX : sum_s;
}

static bool stays(uint32_t old, uint64_t since_s, uint64_t now_s) {
    if (index_of(old) == STAGES || hurt() || !can_hear(old)) return false;
    return now_s <= since_s || now_s - since_s < g_input.minutes[index_of(old)] * UINT64_C(60);
}

static void check_go(uint32_t old, const noticeladder_answer *answer, uint64_t now_s) {
    static const uint32_t bits[PERSON + 1] = {0, 1, 2, 4, 8};
    fuzz_heirs heirs = heirs_of(old);
    uint32_t told = hurt() ? heirs.count : 1;
    uint32_t tell = 0;
    require(heirs.count != 0);
    for (uint32_t index = 0; index < told; index++) tell += bits[heirs.steps[index]];
    require(answer->step == heirs.steps[told - 1]);
    require(answer->tell == tell);
    require(answer->until_s == (told == heirs.count ? 0 : end_of(now_s, answer->step)));
    require(!kept() || answer->tell < bits[OWNERS]);
}

static void check_answer(const noticeladder_entry *entry, const noticeladder_answer *answer, uint64_t now_s) {
    bool over = ends(entry->step);
    bool waits = !over && stays(entry->step, entry->since_s, now_s);
    require((answer->move == NOTICELADDER_END) == over);
    require((answer->move == NOTICELADDER_STAY) == waits);
    if (!over && !waits) {
        require(answer->move == NOTICELADDER_GO);
        check_go(entry->step, answer, now_s);
        return;
    }
    require(answer->step == entry->step && answer->tell == 0);
    require(answer->until_s == (waits ? end_of(entry->since_s, entry->step) : 0));
}

static void walk(const noticeladder_row *row, noticeladder_entry entry, uint64_t now_s) {
    uint32_t goes = 0;
    uint32_t waits = 0;
    noticeladder_answer answer = noticeladder_next(row, &entry, now_s);
    check_answer(&entry, &answer, now_s);
    while (answer.move != NOTICELADDER_END && answer.until_s != UINT64_MAX) {
        bool goes_on = answer.move == NOTICELADDER_GO;
        goes += goes_on ? 1u : 0u;
        waits += goes_on ? 0u : 1u;
        require(goes <= GOES && waits <= 1);
        entry.step = answer.step;
        entry.since_s = goes_on ? now_s : entry.since_s;
        now_s = answer.until_s != 0 ? answer.until_s : now_s;
        answer = noticeladder_next(row, &entry, now_s);
        check_answer(&entry, &answer, now_s);
    }
}

static void check_refused(const noticeladder_row *row, const noticeladder_entry *entry) {
    noticeladder_answer answer = noticeladder_next(row, entry, g_input.now_s);
    require(answer.move == NOTICELADDER_REFUSED && answer.step == NOTICELADDER_NOBODY);
    require(answer.tell == 0 && answer.until_s == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    bring_values_near();
    noticeladder_row row = {{NOTICELADDER_NOBODY}, {0}};
    for (uint32_t place = 0; place < STAGES; place++) {
        row.steps[place] = (noticeladder_step)g_input.steps[place];
        row.minutes[place] = g_input.minutes[place];
    }
    noticeladder_entry entry = {g_input.since_s, (noticeladder_step)g_input.step, g_input.reachable, held(), hurt()};
    require(noticeladder_row_ok(&row) == row_right());
    if (row_right()) walk(&row, entry, g_input.now_s);
    else check_refused(&row, &entry);
    return 0;
}
