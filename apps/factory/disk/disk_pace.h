#ifndef APPS_FACTORY_DISK_DISK_PACE_H
#define APPS_FACTORY_DISK_DISK_PACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct disk_pace_t {
    uint64_t start_ms;
    uint64_t limit_ms;
    uint64_t work_start_ms;
    uint64_t pressure_ms;
    uint32_t pressure;
    uint32_t pressure_high;
    bool has_pressure;
} disk_pace_t;

__attribute__((warn_unused_result)) uint32_t disk_pace_parse_pressure(const char *text, size_t len);
__attribute__((warn_unused_result)) uint32_t disk_pace_parse_pressure_avg60(const char *text, size_t len);
void disk_pace_start(disk_pace_t *pace, uint64_t now_ms, uint64_t limit_ms);
void disk_pace_set_high(disk_pace_t *pace, uint32_t high);
__attribute__((warn_unused_result)) bool disk_pace_need_pressure(const disk_pace_t *pace, uint64_t now_ms);
void disk_pace_set_pressure(disk_pace_t *pace, uint64_t now_ms, uint32_t pressure);
__attribute__((warn_unused_result)) uint64_t disk_pace_rest(const disk_pace_t *pace, uint64_t now_ms, bool *stop);
void disk_pace_resume(disk_pace_t *pace, uint64_t now_ms);

#endif
