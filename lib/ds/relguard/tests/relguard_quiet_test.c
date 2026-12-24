#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/tests/relguard_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { STEPS = 1000000, WARM = 1000, PAIRS = 6000, SLOWER = 100, SEED = 1569, GAP = 1000000, USUAL_PARTS = 6, WIDE_PARTS = 4 };

enum { ROUNDS = 100000, SHORT_SPELL = 100, SPELL = 500, NO_SPELL = 0 };

enum { RELEASES = 300, ANSWERS = 20000 };

enum { BITS = 64, PLACES = BITS + 1, MIDDLE = BITS / 2 };

static const uint64_t WAIT_NS = 4700000;
static const uint64_t STEP_NS = 10000;

typedef struct spread {
    simrng_t random;
    uint64_t parts[PLACES];
} spread;

typedef struct alarms {
    uint32_t changes;
    uint32_t late;
    uint32_t others;
} alarms;

typedef struct judged_releases {
    uint32_t stopped;
    uint32_t held;
} judged_releases;

static spread g_spread;

static void begin_spread(uint32_t parts) {
    simrng_seed(&g_spread.random, SEED);
    g_spread.parts[MIDDLE] = GAP;
    for (uint32_t place = MIDDLE; place < BITS; place++) g_spread.parts[place + 1] = g_spread.parts[place] / parts * (parts + 1);
    for (uint32_t place = MIDDLE; place > 0; place--) g_spread.parts[place - 1] = g_spread.parts[place] / (parts + 1) * parts;
}

static uint64_t spread_around(uint64_t middle_ns) {
    uint64_t bits = simrng_u64(&g_spread.random);
    uint32_t place = 0;
    for (; bits != 0; bits &= bits - 1u) place++;
    return middle_ns * g_spread.parts[place] / GAP;
}

static uint64_t almost(uint64_t middle_ns) {
    return middle_ns * (90 + simrng_below(&g_spread.random, 21)) / 100;
}

static void begin_warm(relguard *guard, uint64_t times, uint64_t now_ns) {
    relguard_rule rule = relguard_usual();
    relguard_begin(guard, &rule, now_ns);
    for (uint32_t wait = 0; wait < WARM; wait++) {
        (void)relguard_waited(guard, RELGUARD_OLD, spread_around(WAIT_NS * times), now_ns);
    }
}

static bool pair_stops(relguard *guard, const uint64_t waits_ns[RELGUARD_SIDES], const uint64_t steps_ns[RELGUARD_SIDES],
                       uint64_t now_ns) {
    (void)relguard_waited(guard, RELGUARD_OLD, waits_ns[RELGUARD_OLD], now_ns);
    (void)relguard_waited(guard, RELGUARD_NEW, waits_ns[RELGUARD_NEW], now_ns);
    (void)relguard_took(guard, RELGUARD_OLD, steps_ns[RELGUARD_OLD], now_ns);
    return relguard_took(guard, RELGUARD_NEW, steps_ns[RELGUARD_NEW], now_ns).word != RELGUARD_GO_ON;
}

static void t_a_slow_disk_stops_nobody(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    uint32_t stops = 0;
    begin_spread(USUAL_PARTS);
    for (uint32_t pair = 1; pair <= PAIRS; pair++) {
        uint64_t times = pair > PAIRS / 3 && pair <= PAIRS / 3 * 2 ? SLOWER : 1;
        uint64_t waits_ns[RELGUARD_SIDES] = {almost(WAIT_NS * times), almost(WAIT_NS * times)};
        uint64_t steps_ns[RELGUARD_SIDES] = {almost(STEP_NS * times), almost(STEP_NS * times)};
        if (pair_stops(guard, waits_ns, steps_ns, KIT_START_NS + (uint64_t)pair * GAP)) stops++;
    }
    CHECK_EQ_U64(test, stops, 0);
}

static uint64_t next_speed(uint64_t times, uint32_t spell) {
    if (spell == NO_SPELL || simrng_below(&g_spread.random, spell) != 0) return times;
    return times == 1 ? 2 + simrng_below(&g_spread.random, SLOWER - 1) : 1;
}

static void take_round(relguard *guard, const relguard_side sides[RELGUARD_SIDES], const uint32_t steps[RELGUARD_SIDES],
                       uint64_t times) {
    for (uint32_t turn = 0; turn < RELGUARD_SIDES; turn++) {
        for (uint32_t step = 0; step < steps[sides[turn]]; step++) {
            (void)relguard_took(guard, sides[turn], almost(STEP_NS * times), KIT_START_NS);
        }
    }
}

static relguard_word word_after_spells(relguard_side first, uint32_t before, uint32_t now, uint32_t spell) {
    const relguard_side sides[RELGUARD_SIDES] = {first, first == RELGUARD_OLD ? RELGUARD_NEW : RELGUARD_OLD};
    const uint32_t steps[RELGUARD_SIDES] = {before, now};
    relguard *guard = relguard_kit_guard();
    uint64_t times = 1;
    begin_spread(USUAL_PARTS);
    for (uint32_t round = 0; round < ROUNDS / (before + now); round++) {
        times = next_speed(times, spell);
        take_round(guard, sides, steps, times);
    }
    return relguard_look(guard, KIT_START_NS).word;
}

static void t_a_slow_disk_stops_nobody_in_any_order(ctest_t *test) {
    const uint32_t steps[][RELGUARD_SIDES] = {{1, 1}, {3, 1}, {10, 1}, {1, 3}, {1, 10}, {50, 50}};
    for (uint32_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        uint32_t before = steps[index][RELGUARD_OLD];
        uint32_t now = steps[index][RELGUARD_NEW];
        CHECK_EQ_U64(test, word_after_spells(RELGUARD_OLD, before, now, SHORT_SPELL), RELGUARD_GO_ON);
        CHECK_EQ_U64(test, word_after_spells(RELGUARD_NEW, before, now, SHORT_SPELL), RELGUARD_GO_ON);
        CHECK_EQ_U64(test, word_after_spells(RELGUARD_OLD, before, now, SPELL), RELGUARD_GO_ON);
        CHECK_EQ_U64(test, word_after_spells(RELGUARD_NEW, before, now, SPELL), RELGUARD_GO_ON);
    }
}

static relguard_word word_after_a_start_alone(relguard_side alone, uint32_t steps, uint64_t times, uint64_t later_times) {
    const relguard_side sides[RELGUARD_SIDES] = {alone == RELGUARD_OLD ? RELGUARD_NEW : RELGUARD_OLD, alone};
    const uint32_t pair[RELGUARD_SIDES] = {1, 1};
    relguard *guard = relguard_kit_guard();
    begin_spread(USUAL_PARTS);
    for (uint32_t step = 0; step < steps; step++) {
        (void)relguard_took(guard, alone, almost(STEP_NS * times), KIT_START_NS);
    }
    for (uint32_t round = 0; round < PAIRS; round++) take_round(guard, sides, pair, later_times);
    return relguard_look(guard, KIT_START_NS).word;
}

static void t_a_slow_disk_stops_nobody_when_one_side_began_before(ctest_t *test) {
    const uint32_t steps[] = {1, 200, 201, 300, 1000, 3000};
    for (uint32_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        CHECK_EQ_U64(test, word_after_a_start_alone(RELGUARD_OLD, steps[index], 1, SLOWER), RELGUARD_GO_ON);
        CHECK_EQ_U64(test, word_after_a_start_alone(RELGUARD_OLD, steps[index], SLOWER, 1), RELGUARD_GO_ON);
        CHECK_EQ_U64(test, word_after_a_start_alone(RELGUARD_NEW, steps[index], 1, SLOWER), RELGUARD_GO_ON);
        CHECK_EQ_U64(test, word_after_a_start_alone(RELGUARD_NEW, steps[index], SLOWER, 1), RELGUARD_GO_ON);
    }
}

static void t_only_the_new_one_slower_is_stopped(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    uint64_t waits_ns[RELGUARD_SIDES] = {WAIT_NS, WAIT_NS * SLOWER};
    uint64_t steps_ns[RELGUARD_SIDES] = {STEP_NS, STEP_NS};
    CHECK(test, pair_stops(guard, waits_ns, steps_ns, KIT_START_NS));
    CHECK_EQ_U64(test, relguard_look(guard, KIT_START_NS).reason, RELGUARD_LATE);
}

static alarms false_alarms_of(uint32_t parts, uint32_t spell) {
    relguard *guard = relguard_kit_guard();
    alarms counted = {0};
    uint64_t times = 1;
    begin_spread(parts);
    begin_warm(guard, times, KIT_START_NS);
    for (uint32_t step = 1; step <= STEPS; step++) {
        uint64_t speed = next_speed(times, spell);
        uint64_t waits_ns[RELGUARD_SIDES] = {spread_around(WAIT_NS * speed), spread_around(WAIT_NS * speed)};
        uint64_t steps_ns[RELGUARD_SIDES] = {spread_around(STEP_NS * speed), spread_around(STEP_NS * speed)};
        uint64_t now_ns = KIT_START_NS + (uint64_t)step * GAP;
        if (speed != times) counted.changes++;
        times = speed;
        if (!pair_stops(guard, waits_ns, steps_ns, now_ns)) continue;
        if (relguard_look(guard, now_ns).reason == RELGUARD_LATE) counted.late++;
        else counted.others++;
        begin_warm(guard, times, now_ns);
    }
    return counted;
}

static void check_alarms(ctest_t *test, alarms counted, alarms expected) {
    CHECK_EQ_U64(test, counted.changes, expected.changes);
    CHECK_EQ_U64(test, counted.late, expected.late);
    CHECK_EQ_U64(test, counted.others, expected.others);
}

static void t_a_correct_version_stays_quiet(ctest_t *test) {
    check_alarms(test, false_alarms_of(USUAL_PARTS, NO_SPELL), (alarms){0});
}

static void t_a_wide_spread_costs_3_false_alarms_in_a_million(ctest_t *test) {
    check_alarms(test, false_alarms_of(WIDE_PARTS, NO_SPELL), (alarms){.late = 3});
}

static void t_changes_of_speed_cost_false_alarms_of_waits_only(ctest_t *test) {
    check_alarms(test, false_alarms_of(USUAL_PARTS, SPELL), (alarms){.changes = 2063, .late = 19});
}

static void release(judged_releases *counted, uint32_t seed, const uint32_t turns[RELGUARD_SIDES], uint32_t times) {
    relguard *guard = relguard_kit_guard();
    relguard_row row = {.name = "errors", .total = 1};
    simrng_t random;
    simrng_seed(&random, seed);
    for (uint32_t answer = 0; answer < ANSWERS; answer++) {
        row.side = answer % (turns[RELGUARD_OLD] + turns[RELGUARD_NEW]) < turns[RELGUARD_OLD] ? RELGUARD_OLD : RELGUARD_NEW;
        row.cases = simrng_below(&random, 100) < (row.side == RELGUARD_NEW ? times : 1) ? 1 : 0;
        (void)relguard_count(guard, &row, KIT_START_NS);
    }
    if (relguard_look(guard, KIT_START_NS).word == RELGUARD_STOP) counted->stopped++;
    if (relguard_judged(guard).fact == RELGUARD_GOT_WORSE) counted->held++;
}

static void check_releases(ctest_t *test, const uint32_t turns[RELGUARD_SIDES], uint32_t times, judged_releases expected) {
    judged_releases counted = {0};
    for (uint32_t seed = 1; seed <= RELEASES; seed++) release(&counted, seed, turns, times);
    CHECK_EQ_U64(test, counted.stopped, expected.stopped);
    CHECK_EQ_U64(test, counted.held, expected.held);
}

static void t_chance_stops_1_of_900_correct_releases(ctest_t *test) {
    check_releases(test, (const uint32_t[]){9, 1}, 1, (judged_releases){1, 1});
    check_releases(test, (const uint32_t[]){1, 1}, 1, (judged_releases){0, 0});
    check_releases(test, (const uint32_t[]){1, 9}, 1, (judged_releases){0, 0});
}

static void t_three_times_the_errors_stop_each_release(ctest_t *test) {
    check_releases(test, (const uint32_t[]){1, 1}, 3, (judged_releases){RELEASES, RELEASES});
}

CTEST_SUITE("relguard_quiet",
            {"a_slow_disk_stops_nobody", t_a_slow_disk_stops_nobody},
            {"a_slow_disk_stops_nobody_in_any_order", t_a_slow_disk_stops_nobody_in_any_order},
            {"a_slow_disk_stops_nobody_when_one_side_began_before", t_a_slow_disk_stops_nobody_when_one_side_began_before},
            {"only_the_new_one_slower_is_stopped", t_only_the_new_one_slower_is_stopped},
            {"a_correct_version_stays_quiet", t_a_correct_version_stays_quiet},
            {"a_wide_spread_costs_3_false_alarms_in_a_million", t_a_wide_spread_costs_3_false_alarms_in_a_million},
            {"changes_of_speed_cost_false_alarms_of_waits_only", t_changes_of_speed_cost_false_alarms_of_waits_only},
            {"chance_stops_1_of_900_correct_releases", t_chance_stops_1_of_900_correct_releases},
            {"three_times_the_errors_stop_each_release", t_three_times_the_errors_stop_each_release})
