#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/exit/bench/bench.h"

enum { BENCH_RUNS = 3, BENCH_MAX_ASKS = 10000000 };

enum { MEDIAN_RUN = BENCH_RUNS / 2, LAST_RUN = BENCH_RUNS - 1, DECIMAL_BASE = 10, EXIT_USAGE = 2 };

enum {
    MODE_AT = 1,
    PROBE_WORDS = 3,
    PROBE_DIRECTORY_AT = 2,
    REFOLD_WORDS = 4,
    REFOLD_DIRECTORY_AT = 2,
    REFOLD_ASKS_AT = 3,
    RUN_WORDS = 4,
    RUN_DIRECTORY_AT = 1,
    RUN_ASKS_AT = 2,
    RUN_STEPS_AT = 3
};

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
    if (text == NULL || text[0] < '0' || text[0] > '9') return false;
    parsed = strtoul(text, &end, DECIMAL_BASE);
    if (end == NULL || *end != '\0' || parsed == 0 || parsed > most) return false;
    *value = (uint32_t)parsed;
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

static int by_time(const void *left, const void *right) {
    int64_t first = ((const bench_result *)left)->spent_ns;
    int64_t second = ((const bench_result *)right)->spent_ns;
    return (first > second) - (first < second);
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
           (double)results[1].spent_ns / NS_PER_SECOND, (double)results[LAST_RUN].spent_ns / NS_PER_SECOND);
}

static int bench_runs(const bench_args *args) {
    if (!bench_open_disk(args->directory)) return 1;
    for (uint32_t run = 0; run < BENCH_RUNS; run++) {
        if (!run_once(args, &results[run])) {
            posix_fs_close(&bench_disk);
            return 1;
        }
    }
    (void)bench_remove(demo_load_file_name());
    posix_fs_close(&bench_disk);
    qsort(results, BENCH_RUNS, sizeof results[0], by_time);
    print_result(args, &results[MEDIAN_RUN]);
    return 0;
}

static int bench_main(int count, char **words) {
    bench_args args = {.directory = NULL, .asks = 0, .group_steps = 0};
    uint32_t steps = 0;
    if (count == PROBE_WORDS && strcmp(words[MODE_AT], "--sync-probe") == 0) return bench_sync_probe(words[PROBE_DIRECTORY_AT]);
    if (count == REFOLD_WORDS && strcmp(words[MODE_AT], "--refold") == 0 &&
        parse_count(words[REFOLD_ASKS_AT], BENCH_MAX_ASKS, &args.asks)) {
        return bench_refold(words[REFOLD_DIRECTORY_AT], args.asks);
    }
    if (count != RUN_WORDS || !parse_count(words[RUN_ASKS_AT], BENCH_MAX_ASKS, &args.asks)) return EXIT_USAGE;
    if (!parse_count(words[RUN_STEPS_AT], EVHOST_MAX_GROUP_STEPS, &steps)) return EXIT_USAGE;
    args.directory = words[RUN_DIRECTORY_AT];
    args.group_steps = (uint16_t)steps;
    return bench_runs(&args);
}

int main(int count, char **words) {
    int result = bench_main(count, words);
    if (result == EXIT_USAGE) fputs(USAGE, stderr);
    if (result == 1) fputs("demo_bench: the run failed\n", stderr);
    return result;
}
