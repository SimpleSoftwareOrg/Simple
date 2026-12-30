#ifndef LIB_DRV_OUTSTORE_TESTS_OUTSTORE_REAL_KIT_H
#define LIB_DRV_OUTSTORE_TESTS_OUTSTORE_REAL_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/outstore/outstore.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_fs/posix_fs.h"

enum {
    OUTSTORE_REAL_LOCKS = 4,
    OUTSTORE_REAL_FOLDER_BYTES = 512,
    OUTSTORE_REAL_ROOM_BYTES = 524288
};

typedef struct outstore_real {
    posix_fs_t memory;
    posix_fs_t disk;
    posix_fs_t index_files;
    posix_clock_t clock;
    pflock locks[OUTSTORE_REAL_LOCKS];
    outstore_folders folders;
    outindex index;
    outstore store;
    uint8_t room[OUTSTORE_REAL_ROOM_BYTES];
} outstore_real;

__attribute__((warn_unused_result)) bool outstore_real_begin(const char *tag);
__attribute__((warn_unused_result)) bool outstore_real_end(void);
__attribute__((warn_unused_result)) const char *outstore_real_folder(uint32_t kind);
__attribute__((warn_unused_result)) bool outstore_real_open(outstore_real *real, uint64_t memory_limit, uint64_t disk_limit);
__attribute__((warn_unused_result)) bool outstore_real_open_sys(outstore_real *real, const posix_fs_sys_t *memory_sys, void *memory_ctx);
void outstore_real_close(outstore_real *real);
__attribute__((warn_unused_result)) bool outstore_real_has_tmp(const char *folder);
__attribute__((warn_unused_result)) uint32_t outstore_real_count_files(const char *folder);

#endif
