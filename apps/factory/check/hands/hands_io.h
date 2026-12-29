#ifndef APPS_FACTORY_CHECK_HANDS_HANDS_IO_H
#define APPS_FACTORY_CHECK_HANDS_HANDS_IO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/check/hands/hands.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    HANDS_FILE_MAX = 16777216,
    HANDS_GROUP_BUFFER = 8388608 + RAWFILE_COMMIT_BYTES
};

typedef enum hands_collect_rc {
    HANDS_COLLECT_OK = 0,
    HANDS_COLLECT_IO,
    HANDS_COLLECT_DAMAGED,
    HANDS_COLLECT_TOO_MANY,
    HANDS_COLLECT_FULL,
    HANDS_COLLECT_CUT
} hands_collect_rc;

typedef struct hands_runner {
    rawfile_guard guard;
    rawfile file;
    rawfile_cursor cursor;
    rawfile_opened opened;
    rawfile_open_args open_args;
    rawfile_record record;
    proc_start_wanted fixed;
    hands_wish wish;
    hands_block scratch_block;
    uint64_t unread_bytes;
    _Alignas(16) unsigned char open_buffer[HANDS_GROUP_BUFFER];
    _Alignas(16) unsigned char window[RAWFILE_MIN_WINDOW_BYTES];
} hands_runner;

typedef struct hands_work {
    factory_programs programs;
    hands_list primary;
    hands_list secondary;
    hands_compare_work cmp;
    hands_runner runner;
    hands_filled filled;
    char file_buffer[HANDS_FILE_MAX];
} hands_work;

typedef struct hands_collect_args {
    hands_list *list;
    const procd_program *rows;
    uint32_t row_count;
    uint32_t group_bytes;
    const char *work_root;
    const char *set_name;
    bool append;
    hands_runner *runner;
    hands_filled *filled;
    ports_kfs_t files;
} hands_collect_args;

__attribute__((warn_unused_result)) hands_collect_rc hands_collect(const hands_collect_args *args);
__attribute__((warn_unused_result)) int32_t hands_main(hands_work *work, int32_t count, char *const *words);

#endif
