#ifndef APPS_FACTORY_DISK_DISK_CLI_H
#define APPS_FACTORY_DISK_DISK_CLI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct disk_args_t {
    uint64_t seconds;
    uint32_t dir_count;
    char *const *dirs;
} disk_args_t;

__attribute__((warn_unused_result)) bool disk_cli_parse(int32_t count, char *const *words, disk_args_t *args);
__attribute__((warn_unused_result)) size_t disk_cli_clean_chunk(const char *dir, size_t offset, char *out, size_t cap);

#endif
