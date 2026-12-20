#ifndef APPS_DESK_ROOT_DESK_ROOT_H
#define APPS_DESK_ROOT_DESK_ROOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/desk/app/desk_app.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    DESK_ROOT_EXIT_OK = 0,
    DESK_ROOT_EXIT_FAILED = 1,
    DESK_ROOT_EXIT_USAGE = 2,
    DESK_ROOT_PLACE_DATA = 1,
    DESK_ROOT_PLACE_BLOBS = 2,
    DESK_ROOT_PLACE_SHOTS = 3,
    DESK_ROOT_PLACE_CREDS = 4,
    DESK_ROOT_PATH_MAX = 255
};

typedef struct desk_root_settings {
    core_str_t data_dir;
    core_str_t blobs_dir;
    core_str_t shots_dir;
    core_str_t creds_dir;
    core_str_t creds_file;
    core_str_t socket_path;
    core_str_t lock_path;
    core_str_t club_host;
    core_str_t club_path;
    core_str_t club_secret_name;
    core_str_t verifier_secret_name;
    uint32_t lock_uid;
    uint32_t display_width;
    uint32_t display_height;
    uint32_t qmp_timeout_ms;
    uint32_t verifier_timeout_s;
    uint32_t reserved;
    uint32_t seen_mask;
    char creds_dir_buf[DESK_ROOT_PATH_MAX + 1u];
} desk_root_settings;

typedef struct desk_root_world {
    void *context;
    bool (*open_place)(void *context, uint8_t place, core_str_t path, ports_kfs_t *out_files);
    void (*close_places)(void *context);
    void (*say)(void *context, bool error, core_str_t line);
    bool (*stopping)(void *context);
    ports_lock_t lock;
    core_str_t lock_key;
    ports_clock_t mono;
    ports_wall_t wall;
    ports_random_t random;
    qmp_port qmp;
    consolelock_stat_port console_stat;
    https_transport transport;
    https_sink sink;
} desk_root_world;

void desk_root_defaults(desk_root_settings *settings);
bool desk_root_parse_args(int32_t count, char **words, desk_root_settings *out, core_buf_t *why);
bool desk_root_validate_settings(const desk_root_settings *settings, core_buf_t *why);
desk_app_rc desk_root_open_app(desk_root_world *world, desk_app *app, desk_app_memory *memory,
                               const desk_root_settings *settings);
int32_t desk_root_run(desk_root_world *world, desk_app *app, desk_app_memory *memory,
                      const desk_root_settings *settings);
int32_t desk_root_main(int32_t count, char **words);

#endif
