#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tools/hwwarn/src/hwwarn_parts.h"

enum { WINDOW_MS = 7 * HWWARN_HOUR_MS, BYTES_A_KIB = 1024 };

static const int64_t most_kib = INT64_MAX / BYTES_A_KIB;
static const hwline_column heat_columns[HWWARN_HEATS] = {HWLINE_CPU_HEAT, HWLINE_DISK0_HEAT, HWLINE_DISK1_HEAT};
static const hwline_column size_columns[HWWARN_DISKS] = {HWLINE_DISK0_SIZE_KIB, HWLINE_DISK1_SIZE_KIB};
static const hwline_column free_columns[HWWARN_DISKS] = {HWLINE_DISK0_FREE_KIB, HWLINE_DISK1_FREE_KIB};

static void follow_machine(hwwarn *warn) {
    core_str_t known = {warn->machine, warn->machine_len};
    core_str_t found = {warn->line.machine, warn->line.machine_len};
    if (core_str_eq(known, found)) return;
    if (known.len > 0) warn->counts.renamed++;
    memset(warn->disks, 0, sizeof warn->disks);
    memset(warn->heats, 0, sizeof warn->heats);
    memcpy(warn->machine, found.ptr, found.len);
    warn->machine_len = warn->line.machine_len;
    (void)hwwarn_rules_read(warn->settings, found, &warn->rules);
}

static void follow_heat(hwwarn *warn, uint32_t place, uint64_t at_ms) {
    hwwarn_heat *heat = &warn->heats[place];
    harmrule_heat_sample sample = {at_ms / HWWARN_SECOND_MS, warn->line.value[heat_columns[place]]};
    harmrule_answer answer = harmrule_heat_look(&warn->rules.heat[place], &heat->state, &sample);
    if (answer.verdict != heat->verdict) heat->since_ms = at_ms;
    heat->verdict = answer.verdict;
}

static bool is_space(int64_t size_kib, int64_t free_kib) {
    return size_kib > 0 && size_kib <= most_kib && free_kib >= 0 && free_kib <= size_kib;
}

static void follow_disk(hwwarn *warn, uint32_t place, uint64_t at_ms) {
    hwwarn_disk *disk = &warn->disks[place];
    int64_t size_kib = warn->line.value[size_columns[place]];
    int64_t free_kib = warn->line.value[free_columns[place]];
    fillrule_reading reading = {.at_s = at_ms / HWWARN_SECOND_MS};
    fillrule_answer answer;
    if (!is_space(size_kib, free_kib)) return;
    reading.size = (uint64_t)size_kib * BYTES_A_KIB;
    reading.free = (uint64_t)free_kib * BYTES_A_KIB;
    reading.floor = warn->rules.floor[place] > 0 ? warn->rules.floor[place] : fillrule_usual_floor(reading.size);
    answer = fillrule_look(&disk->state, &reading);
    if (answer.verdict != disk->answer.verdict) disk->since_ms = at_ms;
    disk->answer = answer;
    disk->floor = reading.floor;
}

static bool is_wanted(hwwarn *warn, uint64_t at_ms) {
    if (warn->line.fold != HWLINE_FOLD_MEAN) return false;
    if (at_ms > warn->now_ms) {
        warn->counts.ahead++;
        return false;
    }
    return warn->now_ms - at_ms <= WINDOW_MS;
}

void hwwarn_follow(hwwarn *warn, core_str_t text) {
    uint64_t at_ms;
    if (core_str_eq(text, core_buf_str(&warn->header))) return;
    if (!hwline_read(text, &warn->line)) {
        warn->counts.skipped++;
        return;
    }
    at_ms = (uint64_t)warn->line.at_ms;
    if (!is_wanted(warn, at_ms)) return;
    follow_machine(warn);
    for (uint32_t place = 0; place < HWWARN_HEATS; place++) follow_heat(warn, place, at_ms);
    for (uint32_t place = 0; place < HWWARN_DISKS; place++) follow_disk(warn, place, at_ms);
    if (at_ms > warn->newest_ms) warn->newest_ms = at_ms;
    warn->counts.used++;
}
