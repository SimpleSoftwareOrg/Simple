#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/relguard/relguard.h"

enum { FACTS = 48, KINDS = 9, NAMES = 3, SMALL = 8, HUNDRED = 100, NOBODY = 0 };

typedef struct fuzz_fact {
    uint8_t kind;
    uint8_t name;
    uint8_t side;
    uint8_t later;
    uint32_t cases;
    uint32_t total;
} fuzz_fact;

typedef struct fuzz_input {
    uint32_t numbers[8];
    relguard_limit limit;
    uint8_t usual;
    uint8_t large;
    fuzz_fact facts[FACTS];
} fuzz_input;

typedef struct plain_list {
    uint64_t values[FACTS];
    uint32_t count;
} plain_list;

typedef struct plain {
    relguard_sum sums[NAMES][RELGUARD_SIDES];
    bool seen[NAMES];
    plain_list steps[RELGUARD_SIDES];
    uint32_t last_good[RELGUARD_SIDES];
    plain_list waits;
    uint64_t heard_ns;
    uint32_t different;
    uint32_t unchanged;
    bool changed;
    relguard_reason reason;
} plain;

static fuzz_input g_input;
static relguard_rule g_rule;
static relguard g_guard;
static plain g_plain;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static relguard_rule small_rule(void) {
    const uint32_t *numbers = g_input.numbers;
    relguard_rule rule = relguard_usual();
    rule.late_least_ns = numbers[0] % HUNDRED;
    rule.late_factor = numbers[1] % 1000;
    rule.late_last = 1 + numbers[2] % SMALL;
    rule.slow_last = 1 + numbers[3] % SMALL;
    rule.slow_least = 1 + numbers[4] % rule.slow_last;
    rule.slow_factor = numbers[5] % 1000;
    rule.worse_factor = numbers[6];
    rule.worse_total = 1 + numbers[7] % HUNDRED;
    rule.worse_cases = 1 + numbers[5] / 1000 % SMALL;
    rule.worse_apart = g_input.large % 3 == 0 ? numbers[1] : numbers[1] / 1000 % HUNDRED;
    rule.judged_apart = g_input.large % 3 == 0 ? numbers[2] : numbers[2] / 1000 % HUNDRED;
    rule.judged_total = 1 + numbers[7] / HUNDRED % HUNDRED;
    rule.missing_from = 1 + numbers[2] / SMALL % SMALL;
    rule.different_from = 1 + numbers[3] / SMALL % SMALL;
    return rule;
}

static void add(plain_list *list, uint64_t value) {
    list->values[list->count++] = value;
}

static uint64_t largest_of_last(const plain_list *list, uint32_t last) {
    uint64_t largest = 0;
    for (uint32_t index = list->count > last ? list->count - last : 0; index < list->count; index++) {
        if (list->values[index] > largest) largest = list->values[index];
    }
    return largest;
}

static uint64_t middle_of_last(const plain_list *list, uint32_t last) {
    uint32_t first = list->count > last ? list->count - last : 0;
    uint32_t half = (list->count - first) / 2;
    for (uint32_t one = first; one < list->count; one++) {
        uint32_t below = 0;
        uint32_t equal = 0;
        for (uint32_t other = first; other < list->count; other++) {
            below += list->values[other] < list->values[one];
            equal += list->values[other] == list->values[one];
        }
        if (below <= half && half < below + equal) return list->values[one];
    }
    return 0;
}

static bool over(uint64_t value, uint64_t base, uint32_t factor) {
    return (unsigned __int128)value * HUNDRED > (unsigned __int128)base * factor;
}

static bool plain_late(uint64_t wait_ns) {
    return wait_ns > g_rule.late_least_ns && over(wait_ns, largest_of_last(&g_plain.waits, g_rule.late_last), g_rule.late_factor);
}

static bool window_began_after_the_last_good(relguard_side side) {
    uint32_t count = g_plain.steps[side].count;
    uint32_t first = count > g_rule.slow_last ? count - g_rule.slow_last : 0;
    return count >= g_rule.slow_least && first >= g_plain.last_good[side];
}

static bool plain_slow(void) {
    const plain_list *before = &g_plain.steps[RELGUARD_OLD];
    const plain_list *now = &g_plain.steps[RELGUARD_NEW];
    if (before->count == 0 || now->count == 0) return false;
    if (!over(middle_of_last(now, g_rule.slow_last), middle_of_last(before, g_rule.slow_last), g_rule.slow_factor)) {
        g_plain.last_good[RELGUARD_OLD] = before->count;
        g_plain.last_good[RELGUARD_NEW] = now->count;
        return false;
    }
    return window_began_after_the_last_good(RELGUARD_OLD) && window_began_after_the_last_good(RELGUARD_NEW);
}

static int rate_against(uint32_t name, uint32_t factor) {
    const relguard_sum *sums = g_plain.sums[name];
    unsigned __int128 now = (unsigned __int128)sums[RELGUARD_NEW].cases * sums[RELGUARD_OLD].total * HUNDRED;
    unsigned __int128 before = (unsigned __int128)sums[RELGUARD_OLD].cases * sums[RELGUARD_NEW].total * factor;
    return now > before ? 1 : (now == before ? 0 : -1);
}

static bool both_have(uint32_t name, uint32_t least) {
    return g_plain.sums[name][RELGUARD_OLD].total >= least && g_plain.sums[name][RELGUARD_NEW].total >= least;
}

static bool plain_beyond_chance(uint32_t name, uint32_t apart) {
    const relguard_sum *before = &g_plain.sums[name][RELGUARD_OLD];
    const relguard_sum *now = &g_plain.sums[name][RELGUARD_NEW];
    uint32_t parts = before->total > UINT32_C(2147483648) || now->total > UINT32_C(2147483648) ? 2 : 1;
    unsigned __int128 found = (unsigned __int128)(now->cases / parts) * (before->total / parts);
    unsigned __int128 expected = (unsigned __int128)(before->cases / parts) * (now->total / parts);
    unsigned __int128 chance = (unsigned __int128)apart * (now->cases / parts + before->cases / parts);
    if (found <= expected) return false;
    return (found - expected) * (found - expected) > chance * (now->total / parts) * (before->total / parts);
}

static uint32_t own_total(void) {
    return g_input.limit.least_total == 0 ? 1 : g_input.limit.least_total;
}

static bool plain_worse(uint32_t name) {
    if (g_plain.sums[name][RELGUARD_NEW].cases < g_rule.worse_cases) return false;
    if (!plain_beyond_chance(name, g_rule.worse_apart)) return false;
    if (name == 0) return both_have(name, own_total()) && rate_against(name, g_input.limit.factor) > 0;
    return both_have(name, g_rule.worse_total) && rate_against(name, g_rule.worse_factor) >= 0;
}

static bool plain_judged_worse(uint32_t name, uint32_t needed) {
    const relguard_sum *sums = g_plain.sums[name];
    unsigned __int128 total = sums[RELGUARD_OLD].total;
    unsigned __int128 share = (unsigned __int128)sums[RELGUARD_OLD].cases * sums[RELGUARD_NEW].total;
    bool more = sums[RELGUARD_NEW].cases * total >= share + g_rule.judged_cases * total;
    return plain_worse(name) || (both_have(name, needed) && more && rate_against(name, g_rule.judged_factor) >= 0 &&
                                 plain_beyond_chance(name, g_rule.judged_apart));
}

static relguard_fact plain_judged(void) {
    relguard_fact fact = RELGUARD_NOT_WORSE;
    for (uint32_t name = 0; name < NAMES; name++) {
        uint32_t needed = name == 0 && own_total() > g_rule.judged_total ? own_total() : g_rule.judged_total;
        if (!g_plain.seen[name]) continue;
        if (plain_judged_worse(name, needed)) return RELGUARD_GOT_WORSE;
        if (!both_have(name, needed)) fact = RELGUARD_TOO_FEW;
    }
    return fact;
}

static relguard_row row_of(const fuzz_fact *fact) {
    relguard_row row = {.name = "a", .side = fact->side % RELGUARD_SIDES};
    row.name[0] += (char)(fact->name % NAMES);
    row.total = fact->total % (g_input.large % 2 == 0 ? 2 * HUNDRED : UINT32_MAX / FACTS);
    row.cases = row.total == 0 ? 0 : fact->cases % row.total;
    return row;
}

static void plain_verdict(const fuzz_fact *fact) {
    relguard_verdict verdict = fact->name % (RELGUARD_OUTSIDE + 1);
    if (verdict == RELGUARD_CHANGED) g_plain.changed = true;
    if (verdict == RELGUARD_UNCHANGED) g_plain.unchanged++;
    if (verdict == RELGUARD_OUTSIDE) g_plain.different++;
    if (verdict == RELGUARD_UNCHANGED && !g_plain.changed && g_plain.unchanged >= g_rule.missing_from) {
        g_plain.reason = RELGUARD_MISSING;
    }
    if (g_plain.different >= g_rule.different_from) g_plain.reason = RELGUARD_DIFFERENT;
}

static void plain_count(const fuzz_fact *fact) {
    relguard_row row = row_of(fact);
    uint32_t name = fact->name % NAMES;
    g_plain.sums[name][row.side].cases += row.cases;
    g_plain.sums[name][row.side].total += row.total;
    g_plain.seen[name] = true;
    if (plain_worse(name)) g_plain.reason = RELGUARD_WORSE;
}

static void add_step(relguard_side side, uint64_t step_ns) {
    relguard_side other = side == RELGUARD_OLD ? RELGUARD_NEW : RELGUARD_OLD;
    if (g_plain.steps[other].count == 0) g_plain.steps[side].count = 0;
    add(&g_plain.steps[side], step_ns);
}

static void plain_measure(const fuzz_fact *fact) {
    relguard_side side = fact->side % RELGUARD_SIDES;
    if (fact->kind % KINDS == 1 && side == RELGUARD_OLD) add(&g_plain.waits, fact->cases);
    if (fact->kind % KINDS == 1 && side == RELGUARD_NEW && plain_late(fact->cases)) g_plain.reason = RELGUARD_LATE;
    if (fact->kind % KINDS == 2) add_step(side, fact->cases);
    if (fact->kind % KINDS == 2 && plain_slow()) g_plain.reason = RELGUARD_SLOW;
}

static bool is_from_the_new_one(const fuzz_fact *fact) {
    uint32_t kind = fact->kind % KINDS;
    return kind == 0 || kind == 4 || (kind <= 3 && fact->side % RELGUARD_SIDES == RELGUARD_NEW);
}

static void plain_clock(const fuzz_fact *fact, uint64_t now_ns) {
    uint32_t kind = fact->kind % KINDS;
    if (now_ns - g_plain.heard_ns >= g_rule.stop_after_ns) g_plain.reason = RELGUARD_SILENT;
    if (kind == 6) g_plain.reason = RELGUARD_DIED;
    if (kind == 7) g_plain.reason = RELGUARD_ASKED;
}

static void plain_take(const fuzz_fact *fact, uint64_t now_ns) {
    uint32_t kind = fact->kind % KINDS;
    if (g_plain.reason != RELGUARD_NO_REASON) return;
    plain_clock(fact, now_ns);
    if (g_plain.reason != RELGUARD_NO_REASON) return;
    if (is_from_the_new_one(fact)) g_plain.heard_ns = now_ns;
    if (kind == 0) plain_verdict(fact);
    if (kind == 1 || kind == 2) plain_measure(fact);
    if (kind == 3) plain_count(fact);
}

static relguard_answer take(const fuzz_fact *fact, uint64_t now_ns) {
    relguard_row row = row_of(fact);
    relguard_side side = fact->side % RELGUARD_SIDES;
    switch (fact->kind % KINDS) {
        case 0: return relguard_compared(&g_guard, fact->name % (RELGUARD_OUTSIDE + 1), now_ns);
        case 1: return relguard_waited(&g_guard, side, fact->cases, now_ns);
        case 2: return relguard_took(&g_guard, side, fact->cases, now_ns);
        case 3: return relguard_count(&g_guard, &row, now_ns);
        case 4: return relguard_alive(&g_guard, now_ns);
        case 6: return relguard_died(&g_guard);
        case 7: return relguard_asked(&g_guard);
        default: return relguard_look(&g_guard, now_ns);
    }
}

static void check_limit(uint32_t name, uint64_t limit) {
    uint32_t *cases = &g_plain.sums[name][RELGUARD_NEW].cases;
    uint32_t found = *cases;
    *cases = (uint32_t)limit;
    require(plain_worse(name));
    *cases = (uint32_t)limit - 1;
    require(!plain_worse(name));
    *cases = found;
}

static void check(relguard_answer answer, const fuzz_fact *fact, uint64_t now_ns) {
    bool stopped = g_plain.reason != RELGUARD_NO_REASON;
    bool silent = now_ns - g_plain.heard_ns >= g_rule.hold_after_ns;
    bool timeless = fact->kind % KINDS == 6 || fact->kind % KINDS == 7;
    require(answer.word < RELGUARD_WORDS);
    require((answer.word == RELGUARD_STOP) == stopped);
    if (stopped) require(answer.reason == g_plain.reason && answer.value >= answer.limit);
    else require(timeless || answer.word == (silent ? RELGUARD_HOLD : RELGUARD_GO_ON));
    if (answer.reason == RELGUARD_WORSE) check_limit((uint32_t)(answer.name[0] - 'a'), answer.limit);
    require(relguard_judged(&g_guard).fact == plain_judged());
    require(relguard_counted(&g_guard, "a") == both_have(0, own_total()));
}

static void round_factors(void) {
    g_rule.worse_factor = g_rule.worse_factor % SMALL * HUNDRED / 2;
    g_input.limit.factor = g_input.limit.factor % SMALL * HUNDRED / 2;
}

static void begin(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memset(&g_plain, 0, sizeof g_plain);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    memset(g_input.limit.name, 0, sizeof g_input.limit.name);
    g_input.limit.name[0] = 'a';
    g_input.limit.least_total %= 3 * HUNDRED;
    g_rule = g_input.usual % 2 == 0 ? small_rule() : relguard_usual();
    if (g_input.large % 2 == 0) round_factors();
    g_plain.seen[0] = true;
    relguard_begin(&g_guard, &g_rule, NOBODY);
    require(relguard_step(&g_guard, &g_input.limit, 1));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint64_t now_ns = 0;
    begin(data, size);
    for (uint32_t index = 0; index < FACTS; index++) {
        const fuzz_fact *fact = &g_input.facts[index];
        now_ns += (uint64_t)fact->later * fact->later * 200000;
        plain_take(fact, now_ns);
        check(take(fact, now_ns), fact, now_ns);
    }
    return 0;
}
