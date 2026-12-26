#include "tools/measure/file/tests/measurekit.h"

#include <string.h>

#include "lib/sim/simrng/simrng.h"

enum { KIT_SEED = 5, KIT_LABEL_BYTES = 3, KIT_MS_US = 1000, KIT_MACHINE_BYTES = sizeof(measure_machine) + MEASURE_FIGURES_MOST * sizeof(measure_figure) };

static simrng_t kit_random;

int64_t measurekit_noon(void) {
    return INT64_C(1767268800000);
}

measurefile_settings measurekit_settings(ports_kfs_t folder) {
    simrng_seed(&kit_random, KIT_SEED);
    return (measurefile_settings){.folder = folder, .random = simrng_port(&kit_random), .hours = 48, .bytes_most = UINT64_MAX, .bytes_free = 1000};
}

void measurekit_open(measurekit_run *run, ports_kfs_t folder, int64_t now_ms) {
    measurefile_settings settings = measurekit_settings(folder);
    run->number = 0;
    run->given = 0;
    measurefile_open(&run->file, &settings, now_ms);
}

void measurekit_say(measurekit_run *run, const ev_head *head, const unsigned char *payload) {
    bool taken = head->seq > run->file.number;
    measurefile_add(&run->file, head, payload);
    taken = taken && run->file.number == head->seq;
    run->given += taken && head->kind == measurefile_kind(&measure_source_entry) ? 0u : 1u;
}

static void say(measurekit_run *run, const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = measurefile_kind(entry), .seq = ++run->number, .time_us = run->file.now_ms * KIT_MS_US};
    measurekit_say(run, &head, payload);
}

void measurekit_source(measurekit_run *run, uint32_t source, uint64_t starts) {
    unsigned char payload[sizeof(measure_source) + KIT_LABEL_BYTES] = {0};
    measure_source told = {.source = source, .starts = starts, .label_bytes = KIT_LABEL_BYTES};
    memcpy(payload, &told, sizeof told);
    memcpy(payload + sizeof told, "hub", KIT_LABEL_BYTES);
    say(run, &measure_source_entry, payload, sizeof payload);
}

void measurekit_step(measurekit_run *run, uint32_t source) {
    unsigned char payload[sizeof(measure_step)];
    measure_step step = {.source = source, .system = 1, .seq = run->number, .steps = 1};
    memcpy(payload, &step, sizeof step);
    say(run, &measure_step_entry, payload, sizeof payload);
}

void measurekit_machine(measurekit_run *run, uint32_t source) {
    static unsigned char payload[KIT_MACHINE_BYTES];
    measure_machine machine = {.source = source, .known = (UINT64_C(1) << MEASURE_FIGURES_MOST) - 1u, .fold = MEASURE_FOLD_ONE, .count = MEASURE_FIGURES_MOST};
    memcpy(payload, &machine, sizeof machine);
    say(run, &measure_machine_entry, payload, sizeof payload);
}

void measurekit_second(measurekit_run *run, int64_t now_ms) {
    measurefile_turn(&run->file, now_ms);
    if (run->number == 0u) measurekit_source(run, MEASUREKIT_OWN, 1);
    measurekit_step(run, MEASUREKIT_OWN);
}
