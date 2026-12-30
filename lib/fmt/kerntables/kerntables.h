#ifndef LIB_FMT_KERNTABLES_KERNTABLES_H
#define LIB_FMT_KERNTABLES_KERNTABLES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef enum kerncpu_tick {
    KERNCPU_USER = 0,
    KERNCPU_NICE,
    KERNCPU_SYSTEM,
    KERNCPU_IDLE,
    KERNCPU_IOWAIT,
    KERNCPU_IRQ,
    KERNCPU_SOFTIRQ,
    KERNCPU_STEAL,
    KERNCPU_GUEST,
    KERNCPU_GUEST_NICE,
    KERNCPU_TICKS
} kerncpu_tick;

typedef struct kernrows {
    core_str_t rest;
    bool broken;
} kernrows;

typedef struct kerncpu_row {
    uint64_t ticks[KERNCPU_TICKS];
    uint32_t cpu;
    bool all;
} kerncpu_row;

typedef struct kerndevice {
    uint32_t major;
    uint32_t minor;
} kerndevice;

typedef struct kerndisk_row {
    kerndevice device;
    core_str_t name;
    uint64_t read_ops;
    uint64_t read_sectors;
    uint64_t write_ops;
    uint64_t write_sectors;
    uint32_t read_ms;
    uint32_t write_ms;
    uint32_t busy_ms;
} kerndisk_row;

typedef struct kerncard_row {
    core_str_t name;
    uint64_t in_bytes;
    uint64_t out_bytes;
} kerncard_row;

typedef struct kerngroup_row {
    kerndevice device;
    uint64_t read_bytes;
    uint64_t write_bytes;
    uint64_t read_ops;
    uint64_t write_ops;
} kerngroup_row;

void kerntables_open(kernrows *rows, core_str_t text);
__attribute__((warn_unused_result)) bool kerntables_cpu(kernrows *rows, kerncpu_row *row);
__attribute__((warn_unused_result)) bool kerntables_disk(kernrows *rows, kerndisk_row *row);
__attribute__((warn_unused_result)) bool kerntables_card(kernrows *rows, kerncard_row *row);
__attribute__((warn_unused_result)) bool kerntables_group(kernrows *rows, kerngroup_row *row);

#endif
