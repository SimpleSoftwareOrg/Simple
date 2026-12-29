#ifndef LIB_DRV_BOXUSE_BOXUSE_H
#define LIB_DRV_BOXUSE_BOXUSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/kerntables/kerntables.h"

enum { BOXUSE_PATH_BYTES = 1024, BOXUSE_TEXT_BYTES = 32768, BOXUSE_DISKS = 32, BOXUSE_SAMPLES = 64 };

static const uint32_t BOXUSE_UNKNOWN = UINT32_MAX;

typedef struct boxuse_sys {
    int64_t (*read)(void *ctx, const char *path, char *bytes, size_t capacity);
} boxuse_sys;

extern const boxuse_sys boxuse_sys_libc;

typedef enum boxuse_known {
    BOXUSE_RUN = 1,
    BOXUSE_PROCESSOR = 2,
    BOXUSE_MEMORY = 4,
    BOXUSE_SPACE = 8,
    BOXUSE_OPERATIONS = 16,
    BOXUSE_DISK = 32,
    BOXUSE_NETWORK = 64,
    BOXUSE_REST = 128
} boxuse_known;

typedef struct boxuse_figures {
    uint32_t run_ms;
    uint32_t processor_ms;
    uint32_t memory_kib;
    uint32_t space_kib;
    uint32_t disk_operations;
    uint32_t disk_kib;
    uint32_t network_kib;
    uint32_t rest_kib;
    uint32_t known;
} boxuse_figures;

typedef struct boxuse_config {
    const boxuse_sys *sys;
    void *sys_ctx;
    core_str_t folder;
    core_str_t network;
    core_str_t card;
} boxuse_config;

typedef struct boxuse_amount {
    uint64_t value;
    bool known;
} boxuse_amount;

typedef struct boxuse_disk {
    kerndevice device;
    boxuse_amount bytes;
    boxuse_amount operations;
} boxuse_disk;

typedef struct boxuse_counts {
    boxuse_amount processor_us;
    boxuse_amount peak;
    boxuse_amount stops;
    boxuse_amount network;
    boxuse_disk disk[BOXUSE_DISKS];
    uint32_t disks;
    bool disks_known;
} boxuse_counts;

typedef struct boxuse {
    boxuse_config config;
    boxuse_counts start;
    boxuse_counts now;
    uint64_t samples[BOXUSE_SAMPLES];
    uint64_t highest;
    uint64_t sampled;
    uint64_t stride;
    uint32_t kept;
    char path[BOXUSE_PATH_BYTES];
    char text[BOXUSE_TEXT_BYTES];
} boxuse;

__attribute__((warn_unused_result)) bool boxuse_begin(boxuse *use, const boxuse_config *config);
void boxuse_sample(boxuse *use);
void boxuse_report(boxuse *use, uint64_t run_ms, uint64_t space_bytes, boxuse_figures *figures);

#endif
