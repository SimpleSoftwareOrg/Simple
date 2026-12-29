#ifndef LIB_FMT_BOXASK_BOXASK_H
#define LIB_FMT_BOXASK_BOXASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { BOXASK_TEXT = 16384, BOXASK_LIST = 20480, BOXASK_LONGEST = 256, BOXASK_LONGEST_NAME = 64 };

enum { BOXASK_FOLDERS = 16, BOXASK_SOCKETS = 4, BOXASK_COMMAND = 32 };

enum { BOXASK_DISKS = 4, BOXASK_ROOTS = 16, BOXASK_STARTS = 8 };

typedef enum boxask_number {
    BOXASK_USER = 0,
    BOXASK_GROUP,
    BOXASK_PROCESSOR,
    BOXASK_MEMORY,
    BOXASK_OPERATIONS,
    BOXASK_PROCESSES,
    BOXASK_SECONDS,
    BOXASK_NUMBERS
} boxask_number;

typedef enum boxask_refusal {
    BOXASK_FINE = 0,
    BOXASK_TOO_LONG,
    BOXASK_NO_FORM,
    BOXASK_TOO_MANY,
    BOXASK_BAD_NAME,
    BOXASK_BAD_IMAGE,
    BOXASK_BAD_NUMBER,
    BOXASK_BAD_PATH,
    BOXASK_BAD_WORD,
    BOXASK_RESERVED_PLACE,
    BOXASK_TWICE,
    BOXASK_OTHER_IMAGE,
    BOXASK_OTHER_USER,
    BOXASK_OVER_LIMIT,
    BOXASK_OTHER_FOLDER,
    BOXASK_ONLY_READ,
    BOXASK_ONLY_OFFLINE,
    BOXASK_OTHER_SOCKET
} boxask_refusal;

typedef struct boxask_folder {
    core_str_t from;
    core_str_t into;
    bool writable;
} boxask_folder;

typedef struct boxask {
    core_str_t name;
    core_str_t image;
    uint64_t numbers[BOXASK_NUMBERS];
    boxask_folder folders[BOXASK_FOLDERS];
    boxask_folder sockets[BOXASK_SOCKETS];
    core_str_t command[BOXASK_COMMAND];
    uint32_t folder_count;
    uint32_t socket_count;
    uint32_t command_count;
} boxask;

typedef enum boxask_reach { BOXASK_READ = 1, BOXASK_WRITE, BOXASK_OFFLINE } boxask_reach;

typedef struct boxask_root {
    core_str_t path;
    boxask_reach reach;
} boxask_root;

typedef struct boxask_start {
    core_str_t program;
    core_str_t image;
    core_str_t scratch;
    uint64_t scratch_bytes;
    bool online;
} boxask_start;

typedef struct boxask_policy {
    core_str_t client;
    uint64_t numbers[BOXASK_NUMBERS];
    core_str_t disks[BOXASK_DISKS];
    boxask_root roots[BOXASK_ROOTS];
    core_str_t sockets[BOXASK_SOCKETS];
    boxask_start starts[BOXASK_STARTS];
    uint32_t disk_count;
    uint32_t root_count;
    uint32_t socket_count;
    uint32_t start_count;
} boxask_policy;

__attribute__((warn_unused_result)) boxask_refusal boxask_read(boxask *ask, core_str_t text);
__attribute__((warn_unused_result)) size_t boxask_write(char text[BOXASK_TEXT + 1], const boxask *ask);
__attribute__((warn_unused_result)) boxask_refusal boxask_policy_read(boxask_policy *policy, core_str_t text);
__attribute__((warn_unused_result)) boxask_refusal boxask_judge(const boxask *ask, const boxask_policy *policy);
__attribute__((warn_unused_result)) boxask_refusal boxask_list(char list[BOXASK_LIST], size_t *used, const boxask *ask, const boxask_policy *policy);

#endif
