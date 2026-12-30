#ifndef APPS_FACTORY_DISK_ROWS_DISK_ROWS_H
#define APPS_FACTORY_DISK_ROWS_DISK_ROWS_H

#include <stdbool.h>
#include <stddef.h>

#include "apps/factory/disk_watch/disk_watch_cli.h"
#include "lib/drv/proc/proc.h"

enum {
    DISK_ROWS_ROOT_WORK = 0,
    DISK_ROWS_ROOT_RUNS = 1,
    DISK_ROWS_ROOT_CACHE = 2,
    DISK_ROWS_OWN_ROOTS = 3,
    DISK_ROWS_EXTRA_MAX = DISK_WATCH_ROOT_MAX - DISK_ROWS_OWN_ROOTS,
    DISK_ROWS_FIXED_HEAD = 3,
    DISK_ROWS_TEMPLATES_MAX = DISK_ROWS_FIXED_HEAD + DISK_WATCH_ROOT_MAX,
    DISK_ROWS_ENV = 1,
    DISK_ROWS_ROOTS_MAX = 1024,
    DISK_ROWS_WORK_SUFFIX = 5,
    DISK_ROWS_CACHE_SUFFIX = 6,
    DISK_ROWS_WORK_MAX = DISK_WATCH_PATH_MAX - DISK_ROWS_CACHE_SUFFIX,
    DISK_ROWS_DIR_MAX = DISK_ROWS_WORK_MAX - DISK_ROWS_WORK_SUFFIX,
    DISK_ROWS_OWN_BYTES = DISK_WATCH_PATH_MAX + 5
};

typedef enum disk_rows_err {
    DISK_ROWS_OK = 0,
    DISK_ROWS_ERR_SPEC,
    DISK_ROWS_ERR_WORK_LEN,
    DISK_ROWS_ERR_ROOTS_LEN,
    DISK_ROWS_ERR_ROOTS_EMPTY,
    DISK_ROWS_ERR_ROOTS_COUNT,
    DISK_ROWS_ERR_ROOTS_WORD,
    DISK_ROWS_ERR_ROOTS_DUP
} disk_rows_err;

typedef struct disk_rows_spec {
    const char *disk;
    const char *work;
    const char *roots;
} disk_rows_spec;

typedef struct disk_rows {
    char own[DISK_ROWS_OWN_ROOTS][DISK_ROWS_OWN_BYTES];
    char setting[DISK_ROWS_ROOTS_MAX + 1];
    char *extra[DISK_ROWS_EXTRA_MAX];
    disk_watch_args_t parsed;
    procd_template templates[DISK_ROWS_TEMPLATES_MAX];
    procd_program row;
    disk_rows_err err;
} disk_rows;

extern const char disk_rows_program[];
extern const char disk_rows_name[];

__attribute__((warn_unused_result)) const char *disk_rows_refusal_text(disk_rows_err err);
__attribute__((warn_unused_result)) bool disk_rows_beside(const char *scan, char *into, size_t cap);
__attribute__((warn_unused_result)) bool disk_rows_build(const disk_rows_spec *spec, disk_rows *rows);

#endif
