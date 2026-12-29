#include "lib/ds/fillrule/tests/fillrule_kit.h"

#include <stdint.h>
#include <string.h>

#include "lib/ds/fillrule/fillrule.h"

static uint64_t full_at(uint64_t after_s) {
    return after_s == 0 ? 0 : FILLRULE_KIT_START_S + after_s;
}

fillrule_answer fillrule_kit_look(fillrule *disk, uint64_t second, uint64_t free) {
    fillrule_reading reading = {
        .at_s = FILLRULE_KIT_START_S + second,
        .free = free,
        .size = FILLRULE_KIT_SIZE,
        .floor = FILLRULE_KIT_FLOOR_MB * FILLRULE_KIT_MB,
    };
    return fillrule_look(disk, &reading);
}

uint32_t fillrule_kit_walk(fillrule *disk, const fillrule_kit_step *steps, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const fillrule_kit_step *step = &steps[index];
        fillrule_answer answer = fillrule_kit_look(disk, step->second, step->free_mb * FILLRULE_KIT_MB - step->less_bytes);
        if (answer.verdict != step->verdict || answer.full_s != full_at(step->full_after_s)) return index;
    }
    return count;
}

fillrule_kit_misses fillrule_kit_follow(fillrule *disk, const fillrule_kit_line *line, fillrule_verdict verdict,
                                        uint64_t full_after_s) {
    fillrule_kit_misses misses = {0, 0};
    for (uint64_t second = line->from_s; second <= line->until_s; second += line->apart_s) {
        uint64_t free_mb = line->free_mb - (second - line->from_s) * line->loss_mb_per_s;
        fillrule_answer answer = fillrule_kit_look(disk, second, free_mb * FILLRULE_KIT_MB);
        if (answer.verdict != verdict) misses.verdicts++;
        if (answer.full_s != full_at(full_after_s)) misses.times++;
    }
    return misses;
}

bool fillrule_kit_warned(fillrule *disk) {
    static const fillrule_kit_line line = {0, 4320, 180, 96800, 1};
    memset(disk, 0, sizeof *disk);
    fillrule_kit_misses misses = fillrule_kit_follow(disk, &line, FILLRULE_FILLS, 0);
    return misses.verdicts <= line.until_s / line.apart_s && disk->verdict == FILLRULE_FILLS;
}

bool fillrule_kit_fast(fillrule *disk) {
    static const fillrule_kit_line line = {0, 1800, 180, 400000, 5};
    memset(disk, 0, sizeof *disk);
    fillrule_kit_misses misses = fillrule_kit_follow(disk, &line, FILLRULE_FINE, 0);
    return misses.verdicts <= line.until_s / line.apart_s && disk->verdict == FILLRULE_FINE;
}
