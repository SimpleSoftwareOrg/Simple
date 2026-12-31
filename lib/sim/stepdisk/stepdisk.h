#ifndef LIB_SIM_STEPDISK_STEPDISK_H
#define LIB_SIM_STEPDISK_STEPDISK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { STEPDISK_FOLDER_BYTES = 512, STEPDISK_FILES = 16 };

typedef void (*stepdisk_call)(void);

typedef struct stepdisk_ops {
    stepdisk_call call;
} stepdisk_ops;

typedef struct stepdisk_plan {
    uint32_t left;
    const stepdisk_ops *ops;
} stepdisk_plan;

typedef struct stepdisk {
    posix_fs_t files;
    posix_fs_sys_t calls;
    char folder[STEPDISK_FOLDER_BYTES];
    stepdisk_plan step;
    stepdisk_plan sync;
    uint32_t longer;
} stepdisk;

__attribute__((warn_unused_result)) bool stepdisk_open(stepdisk *disk);
__attribute__((warn_unused_result)) bool stepdisk_close(stepdisk *disk);
__attribute__((warn_unused_result)) ports_kfs_t stepdisk_port(stepdisk *disk);
void stepdisk_at_step(stepdisk *disk, uint32_t number, const stepdisk_ops *ops);
__attribute__((warn_unused_result)) bool stepdisk_waits(const stepdisk *disk);
void stepdisk_fail_sync(stepdisk *disk, uint32_t number, const stepdisk_ops *ops);
void stepdisk_say_longer(stepdisk *disk, uint32_t bytes);

#endif
