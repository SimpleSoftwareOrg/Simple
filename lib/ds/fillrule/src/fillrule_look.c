#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/fillrule/fillrule.h"
#include "lib/ds/fillrule/src/fillrule_internal.h"

enum { CLEAR_PART_OF_FLOOR = 10, FLOOR_PART_OF_SIZE = 10 };

static void begin_anew(fillrule *disk, uint64_t size) {
    memset(disk, 0, sizeof *disk);
    disk->size = size;
    disk->verdict = FILLRULE_FINE;
}

static uint64_t loss_since(const fillrule_sample *before, const fillrule_reading *reading) {
    if (reading->free >= before->free) return 0;
    return (before->free - reading->free) / (reading->at_s - before->at_s);
}

static void enter(fillrule *disk, const fillrule_reading *reading) {
    fillrule_sample sample = {reading->at_s, reading->free, 0};
    if (disk->entered != 0) {
        const fillrule_sample *newest = &disk->samples[(disk->entered - 1) % FILLRULE_SAMPLES];
        if (reading->at_s - newest->at_s < FILLRULE_APART_S) return;
        sample.loss_per_s = loss_since(newest, reading);
    }
    disk->samples[disk->entered % FILLRULE_SAMPLES] = sample;
    disk->entered++;
}

static uint64_t seconds_for(uint64_t bytes, fillrule_pace pace) {
    return pace.loss_per_s == 0 ? UINT64_MAX : bytes / pace.loss_per_s;
}

static uint64_t above_floor(const fillrule_reading *reading) {
    return reading->free > reading->floor ? reading->free - reading->floor : 0;
}

static void follow_near(fillrule *disk, uint64_t left_s) {
    bool near = left_s <= FILLRULE_NEAR_S;
    if (near && !disk->near) disk->near_since_s = disk->looked_s;
    disk->near = near;
}

static void follow_rush(fillrule *disk, const fillrule_reading *reading, fillrule_pace pace) {
    disk->rush = seconds_for(reading->free, pace) <= FILLRULE_RUSH_S;
    if (!disk->rush) return;
    disk->rushed = true;
    disk->rush_s = disk->looked_s;
}

static bool is_quiet(const fillrule *disk) {
    return !disk->rushed || disk->looked_s - disk->rush_s >= FILLRULE_QUIET_S;
}

static bool is_filling(const fillrule *disk) {
    return disk->rush || (disk->near && disk->looked_s - disk->near_since_s >= FILLRULE_AGAIN_S);
}

static fillrule_verdict judge(const fillrule *disk, const fillrule_reading *reading, bool calm) {
    bool clear = reading->free >= reading->floor && reading->free - reading->floor >= reading->floor / CLEAR_PART_OF_FLOOR;
    if (reading->free < reading->floor || reading->free == 0) return FILLRULE_LOW;
    if (disk->verdict == FILLRULE_LOW && !clear) return FILLRULE_LOW;
    if (is_filling(disk)) return FILLRULE_FILLS;
    return clear && calm ? FILLRULE_FINE : disk->verdict;
}

static uint64_t full_at(const fillrule_reading *reading, fillrule_pace pace) {
    uint64_t left_s = seconds_for(reading->free, pace);
    if (pace.loss_per_s == 0) return 0;
    return left_s > UINT64_MAX - reading->at_s ? UINT64_MAX : reading->at_s + left_s;
}

uint64_t fillrule_usual_floor(uint64_t size) {
    return size / FLOOR_PART_OF_SIZE < FILLRULE_FLOOR_MOST ? size / FLOOR_PART_OF_SIZE : FILLRULE_FLOOR_MOST;
}

fillrule_answer fillrule_look(fillrule *disk, const fillrule_reading *reading) {
    fillrule_pace long_pace = {0};
    fillrule_pace short_pace = {0};
    uint64_t left_s = 0;
    if (reading->size == 0 || reading->free > reading->size) return (fillrule_answer){0, FILLRULE_UNKNOWN};
    if (reading->size != disk->size || reading->at_s < disk->looked_s) begin_anew(disk, reading->size);
    disk->looked_s = reading->at_s;
    enter(disk, reading);
    long_pace = fillrule_pace_of(disk, FILLRULE_WINDOW_S);
    short_pace = fillrule_pace_of(disk, FILLRULE_SHORT_S);
    left_s = seconds_for(above_floor(reading), long_pace);
    follow_near(disk, left_s);
    follow_rush(disk, reading, short_pace);
    disk->verdict = judge(disk, reading, long_pace.known && left_s > FILLRULE_FAR_S && is_quiet(disk));
    return (fillrule_answer){full_at(reading, disk->rush ? short_pace : long_pace), disk->verdict};
}
