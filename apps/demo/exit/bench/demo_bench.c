#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/exit/bench/bench.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/sim/testfit/testfit.h"
#include "rt/platform.h"

enum { BENCH_RUNS = 3, BENCH_MAX_ASKS = 10000000 };
enum { BENCH_DONE = 0, BENCH_FAILED, BENCH_WRONG_CALL };
enum { RUN_DIRECTORY = 1, RUN_ASKS, RUN_GROUP_STEPS, RUN_WORDS };
enum { OPTION = 1, OPTION_DIRECTORY, PROBE_WORDS, REFOLD_ASKS = PROBE_WORDS, REFOLD_WORDS };

typedef struct bench_args {
    const char *directory;
    uint32_t asks;
    uint16_t group_steps;
} bench_args;

typedef struct bench_result {
    demo_load_tally tally;
    int64_t spent_ns;
    uint64_t bytes;
    uint64_t fsyncs;
} bench_result;

static const char USAGE[] = "usage: demo_bench <directory> <asks> <group_steps>\n"
                            "       demo_bench --sync-probe <directory>\n"
                            "       demo_bench --refold <directory> <asks>\n";
static const double NS_PER_SECOND = 1e9;

static bench_result results[BENCH_RUNS];

static bool parse_count(const char *text, uint32_t most, uint32_t *value) {
    char *end = NULL;
    unsigned long parsed;
    if (text == NULL || !core_ascii_digit((unsigned char)text[0])) return false;
    parsed = strtoul(text, &end, CORE_DECIMAL_BASE);
    if (end == NULL || *end != '\0' || parsed == 0 || parsed > most) return false;
    *value = testfit_u32(parsed);
    return true;
}

static bool run_once(const bench_args *args, bench_result *result) {
    demo_load_plan plan = {.seed = BENCH_SEED, .asks = args->asks, .requests = 0, .avoid_counter = 0};
    evhost_config config;
    int64_t start;
    bool done;
    memset(result, 0, sizeof *result);
    if (!bench_remove(demo_load_file_name())) return false;
    config = bench_config(&demo_application, args->group_steps);
    if (evhost_open(&bench_host, &config, NULL) != EVHOST_OK) return false;
    start = bench_now_ns();
    done = demo_load_run(&bench_host, &plan, &result->tally);
    result->spent_ns = bench_now_ns() - start;
    result->fsyncs = bench_watched.fsyncs;
    evhost_close(&bench_host);
    result->bytes = bench_file_bytes(demo_load_file_name().ptr);
    return done;
}

static const uint32_t BENCH_MEDIAN_DIVISOR = 2u;

static int by_time(const void *left, const void *right) {
    bench_result first;
    bench_result second;
    memcpy(&first, left, sizeof first);
    memcpy(&second, right, sizeof second);
    return (first.spent_ns > second.spent_ns) - (first.spent_ns < second.spent_ns);
}

static void print_result(const bench_args *args, const bench_result *result) {
    double seconds = (double)result->spent_ns / NS_PER_SECOND;
    double records = (double)result->tally.records;
    printf("{\"asks\":%u,\"group_steps\":%u,\"records\":%llu,\"bytes\":%llu,\"groups\":%llu,\"fsyncs\":%llu,"
           "\"seconds\":%.3f,\"ns_per_record\":%.0f,\"records_per_second\":%.0f,\"runs\":[%.3f,%.3f,%.3f]}\n",
           args->asks, args->group_steps, (unsigned long long)result->tally.records,
           (unsigned long long)result->bytes, (unsigned long long)result->tally.groups,
           (unsigned long long)result->fsyncs, seconds, records > 0 ? (double)result->spent_ns / records : 0.0,
           seconds > 0 ? records / seconds : 0.0, (double)results[0].spent_ns / NS_PER_SECOND,
           (double)results[1].spent_ns / NS_PER_SECOND, (double)results[BENCH_RUNS - 1].spent_ns / NS_PER_SECOND);
}

static int bench_runs(const bench_args *args) {
    bool removed;
    if (!bench_open_disk(args->directory)) return 1;
    for (uint32_t run = 0; run < BENCH_RUNS; run++) {
        if (!run_once(args, &results[run])) {
            posix_fs_close(&bench_disk);
            return 1;
        }
    }
    removed = bench_remove(demo_load_file_name());
    posix_fs_close(&bench_disk);
    if (!removed) return 1;
    qsort(results, BENCH_RUNS, sizeof results[0], by_time);
    print_result(args, &results[BENCH_RUNS / BENCH_MEDIAN_DIVISOR]);
    return 0;
}

static int bench_main(int count, char **words) {
    bench_args args = {.directory = NULL, .asks = 0, .group_steps = 0};
    uint32_t steps = 0;
    if (count == PROBE_WORDS && strcmp(words[OPTION], "--sync-probe") == 0) return bench_sync_probe(words[OPTION_DIRECTORY]);
    if (count == REFOLD_WORDS && strcmp(words[OPTION], "--refold") == 0 &&
        parse_count(words[REFOLD_ASKS], BENCH_MAX_ASKS, &args.asks)) {
        return exit_bench_refold(words[OPTION_DIRECTORY], args.asks);
    }
    if (count != RUN_WORDS || !parse_count(words[RUN_ASKS], BENCH_MAX_ASKS, &args.asks)) return BENCH_WRONG_CALL;
    if (!parse_count(words[RUN_GROUP_STEPS], EVHOST_MAX_GROUP_STEPS, &steps)) return BENCH_WRONG_CALL;
    args.directory = words[RUN_DIRECTORY];
    args.group_steps = testfit_u16(steps);
    return bench_runs(&args);
}

int main(int count, char **words) {
    int result = bench_main(count, words);
    if (result == BENCH_WRONG_CALL) fputs(USAGE, stderr);
    if (result == BENCH_FAILED) fputs("demo_bench: the run failed\n", stderr);
    return result;
}
