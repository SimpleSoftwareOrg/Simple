#ifndef APPS_FACTORY_DISK_WATCH_DISK_WATCH_PLAN_H
#define APPS_FACTORY_DISK_WATCH_DISK_WATCH_PLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/disk/disk_walk.h"
#include "apps/factory/disk_watch/disk_watch_cli.h"
#include "lib/fmt/diskline/diskline.h"

enum {
    DISK_WATCH_LOOK_MS = 60000,
    DISK_WATCH_LIFE_MS = 3600000,
    DISK_WATCH_MS_PER_SEC = 1000,
    DISK_WATCH_FOUND_MAX = 256,
    DISK_WATCH_FOUND_BYTES_MAX = 24000,
    DISK_WATCH_OUT_HARD_MAX = 60000,
    DISK_WATCH_OUT_BYTES_MAX = DISK_WATCH_OUT_HARD_MAX - DISKLINE_LONGEST_FREE - DISKLINE_LONGEST_END,
    DISK_WATCH_EXIT_OK = 0,
    DISK_WATCH_EXIT_IO = 1,
    DISK_WATCH_EXIT_USAGE = 2,
    DISK_WATCH_PRESSURE_HIGH = 10
};

typedef struct disk_watch_root_info_t {
    bool readable;
    uint64_t dev;
    uint64_t ino;
    uint64_t free_bytes;
    uint64_t size_bytes;
} disk_watch_root_info_t;

typedef struct disk_watch_entry_t {
    const char *name;
    size_t name_len;
    uint64_t dev;
    uint64_t ino;
} disk_watch_entry_t;

typedef struct disk_watch_state_t disk_watch_state_t;

typedef struct disk_watch_entry_ops_t {
    bool (*handle)(void *cb_ctx, const disk_watch_entry_t *entry);
} disk_watch_entry_ops_t;

typedef struct disk_watch_tick_ops_t {
    bool (*on_tick)(disk_watch_state_t *state);
} disk_watch_tick_ops_t;

typedef struct disk_watch_measure_req_t {
    const disk_watch_root_t *root;
    uint64_t root_dev;
    const char *name;
    size_t name_len;
    uint64_t limit_ms;
    const disk_watch_tick_ops_t *tick_ops;
    disk_watch_state_t *tick_ctx;
} disk_watch_measure_req_t;

typedef struct disk_watch_list_req_t {
    const disk_watch_root_t *root;
    uint64_t root_dev;
    const disk_watch_entry_ops_t *ops;
    void *cb_ctx;
} disk_watch_list_req_t;

typedef struct disk_watch_ops_t {
    uint64_t (*now_ms)(void *ctx);
    void (*rest_ms)(void *ctx, uint64_t millis);
    bool (*check_out)(void *ctx);
    bool (*write_all)(void *ctx, const char *data, size_t len);
    bool (*root_stat)(void *ctx, const disk_watch_root_t *root, disk_watch_root_info_t *info);
    bool (*list_folders)(void *ctx, const disk_watch_list_req_t *req);
    bool (*measure_folder)(void *ctx, const disk_watch_measure_req_t *req, disk_result_t *result);
} disk_watch_ops_t;

typedef uint32_t (*disk_watch_pressure_fn)(void *ctx);

typedef struct disk_watch_cfg_t {
    const disk_watch_args_t *args;
    const disk_watch_ops_t *ops;
    void *ctx;
    disk_watch_pressure_fn pressure;
} disk_watch_cfg_t;

typedef struct disk_watch_root_state_t {
    bool has_first;
    bool has_sent_free;
    bool readable;
    uint8_t last_state;
    uint64_t first_dev;
    uint64_t first_ino;
    uint64_t last_free;
    uint64_t last_size;
} disk_watch_root_state_t;

struct disk_watch_state_t {
    const disk_watch_args_t *args;
    const disk_watch_ops_t *ops;
    void *ctx;
    uint64_t start_ms;
    uint64_t min_end_ms;
    uint64_t max_end_ms;
    uint64_t last_look_ms;
    uint32_t folders_sent;
    uint32_t found_sent;
    uint32_t found_bytes;
    uint32_t total_bytes;
    bool all_answered;
    bool byte_capped;
    bool io_failed;
    bool active_root_bad;
    bool life_ended;
    bool found_stopped;
    bool has_active_root;
    uint8_t active_root;
    uint32_t active_pressure_high;
    disk_watch_pressure_fn pressure_fn;
    disk_watch_root_state_t roots[DISK_WATCH_ROOT_MAX];
    uint64_t match_number;
    bool match_found;
    size_t match_len;
    char match_name[DISK_WATCH_DIR_NAME_MAX + 1];
    char line_buf[DISKLINE_MAX + 1];
};

typedef void (*disk_watch_look_fn)(disk_watch_state_t *state, uint64_t now_ms);
typedef void (*disk_watch_item_fn)(disk_watch_state_t *state, const disk_watch_item_t *item);

__attribute__((warn_unused_result)) int32_t disk_watch_run(const disk_watch_args_t *args, const disk_watch_ops_t *ops, void *ctx, disk_watch_state_t *state);
__attribute__((warn_unused_result)) int32_t disk_watch_run_held(const disk_watch_cfg_t *cfg, disk_watch_state_t *state);
__attribute__((warn_unused_result)) uint32_t disk_watch_hold_threshold(void);
__attribute__((warn_unused_result)) bool disk_watch_hold_is_high(uint32_t pressure);
__attribute__((warn_unused_result)) uint32_t disk_watch_hold_pressure_for(const disk_watch_item_t *item);
__attribute__((warn_unused_result)) bool disk_watch_hold_wait(disk_watch_state_t *state, disk_watch_look_fn look);
void disk_watch_hold_run_items(disk_watch_state_t *state, disk_watch_look_fn look, disk_watch_item_fn handle);

#endif
