#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lib/sim/fleetsim/tests/fleetsweep.h"
#include "lib/sim/testfit/testfit.h"

enum { DECIMAL = 10, FIGURES_MOST = 9, MINUTE_MS = 60000, RUNS_OF_A_SEED = 2, EXIT_WRONG_CALL = 2 };
enum { ARGUMENT_FIRST_SEED = 1, ARGUMENT_SEEDS, ARGUMENT_PLANT, ARGUMENTS };

typedef struct tally {
    uint64_t simulated_ms;
    uint64_t longest_wait_ms;
    uint32_t red;
    uint32_t begun;
    uint32_t dropped;
    uint32_t runs[FLEETSIM_FAULT_KINDS];
} tally;

static const char *const kinds[FLEETSIM_FAULT_KINDS] = {"",      "cut",  "loss",  "doubling", "delay", "link stall",
                                                        "kill", "crash", "stall", "wall jump"};

static const fleetsweep_plant plants[FLEETSWEEP_PLANTS] = {
    FLEETSWEEP_NO_PLANT, FLEETSWEEP_EARLY_START,   FLEETSWEEP_CLOSED_LOST, FLEETSWEEP_FORGED_FORGET, FLEETSWEEP_LOG_CUT,
    FLEETSWEEP_NO_LARGE, FLEETSWEEP_DOUBLE_MEMORY, FLEETSWEEP_EXTRA_DRAW,  FLEETSWEEP_EARLY_GONE,
    FLEETSWEEP_END_LOST};

static bool read_number(const char *text, uint32_t *number) {
    const size_t figures = strspn(text, "0123456789");
    if (figures == 0 || figures > FIGURES_MOST || text[figures] != '\0') return false;
    *number = testfit_u32(strtoul(text, NULL, DECIMAL));
    return true;
}

static double seconds_used(void) {
    return (double)clock() / (double)CLOCKS_PER_SEC;
}

static void run_seed(uint64_t seed, fleetsweep_plant plant, tally *sums) {
    static fleetsweep_plan plan;
    static fleetsweep_result result;
    static char text[FLEETSWEEP_TEXT_BYTES];
    fleetsweep_plan_make(&plan, seed);
    fleetsweep_run(&plan, plant, &result);
    sums->simulated_ms += RUNS_OF_A_SEED * result.world_ms;
    sums->begun += result.begun;
    if (result.longest_wait_ms > sums->longest_wait_ms) sums->longest_wait_ms = result.longest_wait_ms;
    sums->dropped += result.dropped;
    for (uint32_t kind = 1; kind < FLEETSIM_FAULT_KINDS; kind++) sums->runs[kind] += result.faulted[kind] != 0 ? 1u : 0u;
    if (result.dropped != 0) printf("seed %llu: %u job_dropped\n", (unsigned long long)seed, result.dropped);
    if (result.broken == 0) return;
    sums->red++;
    if (fleetsweep_say(text, &plan, &result) != 0) printf("%s", text);
}

static void print_sums(const tally *sums, uint32_t count, double seconds) {
    const double minutes = (double)(sums->simulated_ms / MINUTE_MS);
    for (uint32_t kind = 1; kind < FLEETSIM_FAULT_KINDS; kind++) printf("%s in %u runs\n", kinds[kind], sums->runs[kind]);
    printf("longest wait of a job that fits: %llu ms\n", (unsigned long long)sums->longest_wait_ms);
    printf("%u seeds, each twice: %u red, %u starts, %u job_dropped, %.0f simulated minutes in %.1f s of one core\n", count, sums->red,
           sums->begun, sums->dropped, minutes, seconds);
}

int main(int count, char **arguments) {
    static tally sums;
    uint32_t numbers[ARGUMENTS] = {0};
    bool good = count == ARGUMENTS - 1 || count == ARGUMENTS;
    double begin;
    for (int index = 1; good && index < count; index++) good = read_number(arguments[index], &numbers[index]);
    if (!good || numbers[ARGUMENT_SEEDS] == 0 || numbers[ARGUMENT_PLANT] >= FLEETSWEEP_PLANTS) {
        fprintf(stderr, "fleetsweep FIRST_SEED SEEDS [PLANTED_FAULT]\n");
        return EXIT_WRONG_CALL;
    }
    begin = seconds_used();
    for (uint32_t index = 0; index < numbers[ARGUMENT_SEEDS]; index++) {
        run_seed((uint64_t)numbers[ARGUMENT_FIRST_SEED] + index, plants[numbers[ARGUMENT_PLANT]], &sums);
    }
    print_sums(&sums, numbers[ARGUMENT_SEEDS], seconds_used() - begin);
    return sums.red == 0 ? 0 : 1;
}
