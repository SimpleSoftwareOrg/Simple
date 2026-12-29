#ifndef APPS_FACTORY_DISK_WATCH_DISK_WATCH_CLI_H
#define APPS_FACTORY_DISK_WATCH_DISK_WATCH_CLI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    DISK_WATCH_SEC_MAX = 3600,
    DISK_WATCH_LIMIT_MIN = 1,
    DISK_WATCH_LIMIT_MAX = 3600,
    DISK_WATCH_ROOT_MAX = 8,
    DISK_WATCH_ITEM_MAX = 32,
    DISK_WATCH_PATH_MAX = 64,
    DISK_WATCH_NAME_MAX = 64,
    DISK_WATCH_HIDDEN_MAX = 16,
    DISK_WATCH_FLOOR_MAX = 100000,
    DISK_WATCH_HEX_LEN = 16,
    DISK_WATCH_DIR_NAME_MAX = 255
};

typedef struct disk_watch_item_t {
    uint8_t root;
    uint32_t limit_sec;
    uint64_t number;
    bool urgent;
} disk_watch_item_t;

typedef struct disk_watch_hidden_t {
    uint8_t root;
    uint8_t name_len;
    bool left_out;
    char name[DISK_WATCH_NAME_MAX + 1];
} disk_watch_hidden_t;

typedef struct disk_watch_root_t {
    char path[DISK_WATCH_PATH_MAX + 1];
    uint8_t path_len;
    uint8_t depth;
    bool mount_only;
    uint64_t floor_bytes;
} disk_watch_root_t;

typedef struct disk_watch_args_t {
    uint32_t seconds;
    uint32_t item_count;
    uint32_t root_count;
    uint32_t hidden_count;
    disk_watch_item_t items[DISK_WATCH_ITEM_MAX];
    disk_watch_root_t roots[DISK_WATCH_ROOT_MAX];
    disk_watch_hidden_t hidden[DISK_WATCH_HIDDEN_MAX];
} disk_watch_args_t;

__attribute__((warn_unused_result)) const char *disk_watch_usage_line(void);
__attribute__((warn_unused_result)) bool disk_watch_cli_parse(int32_t count, char *const *words, disk_watch_args_t *args);
__attribute__((warn_unused_result)) uint64_t disk_watch_fnv1a(const char *path, size_t path_len, const char *name, size_t name_len);
__attribute__((warn_unused_result)) bool disk_watch_is_hidden(const disk_watch_args_t *args, uint8_t root_idx, const char *name, size_t name_len);
__attribute__((warn_unused_result)) bool disk_watch_is_left_out(const disk_watch_args_t *args, uint8_t root_idx, const char *name, size_t name_len);

#endif
