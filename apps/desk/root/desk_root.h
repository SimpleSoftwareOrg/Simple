#ifndef APPS_DESK_ROOT_DESK_ROOT_H
#define APPS_DESK_ROOT_DESK_ROOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/desk/app/desk_app.h"
#include "apps/desk/ctl/desk_ctl.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"

enum {
    DESK_ROOT_EXIT_OK = 0,
    DESK_ROOT_EXIT_FAILED = 1,
    DESK_ROOT_EXIT_USAGE = 2,
    DESK_ROOT_PLACE_DATA = 1,
    DESK_ROOT_PLACE_BLOBS = 2,
    DESK_ROOT_PLACE_SHOTS = 3,
    DESK_ROOT_PLACE_CREDS = 4,
    DESK_ROOT_PLACE_SETTINGS = 5,
    DESK_ROOT_PLACE_STATUS = 6,
    DESK_ROOT_PLACE_SPOOL = 7,
    DESK_ROOT_PLACE_MEDIA = 8,
    DESK_ROOT_PLACE_GUEST = 9,
    DESK_ROOT_PLACE_GUEST_CONFIG = 10,
    DESK_ROOT_PATH_MAX = 255
};

enum {
    DESK_ROOT_WORD_MODE = 1,
    DESK_ROOT_WORD_AFTER_MODE = 2,
    DESK_ROOT_WORD_SITE = DESK_ROOT_WORD_AFTER_MODE,
    DESK_ROOT_WORD_MINUTES = DESK_ROOT_WORD_SITE + 1,
    DESK_ROOT_WORDS_OF_OPTION = 2
};

typedef struct desk_root_settings {
    core_str_t data_dir;
    core_str_t blobs_dir;
    core_str_t shots_dir;
    core_str_t media_dir;
    core_str_t guest_media_dir;
    core_str_t creds_dir;
    core_str_t creds_file;
    core_str_t socket_path;
    core_str_t reader_socket;
    core_str_t guest_folder;
    core_str_t lock_path;
    core_str_t club_host;
    core_str_t club_path;
    core_str_t club_secret_name;
    core_str_t verifier_secret_name;
    core_str_t settings_dir;
    core_str_t settings_file;
    core_str_t settings_full;
    core_str_t status_dir;
    core_str_t status_file;
    core_str_t net_counter_dir;
    core_str_t net_counter_file;
    core_str_t net_counter_full;
    core_str_t spool_dir;
    core_str_t clear_site;
    core_str_t guest_program;
    uint32_t lock_uid;
    uint32_t owner_uid;
    uint32_t rest_minutes;
    uint32_t display_width;
    uint32_t display_height;
    uint32_t qmp_timeout_ms;
    uint32_t verifier_timeout_s;
    uint32_t status_max_age_s;
    uint32_t seen_mask;
    uint8_t mode;
    uint8_t has_owner_uid;
    uint8_t reserved[6];
    char creds_dir_buf[DESK_ROOT_PATH_MAX + 1u];
    char settings_dir_buf[DESK_ROOT_PATH_MAX + 1u];
    char status_dir_buf[DESK_ROOT_PATH_MAX + 1u];
    char net_counter_dir_buf[DESK_ROOT_PATH_MAX + 1u];
} desk_root_settings;

typedef struct desk_root_guest_args_io {
    desk_ctl_parsed parsed;
    desk_ctl_parse_err parse_error;
    char settings_text[DESK_CTL_SETTINGS_FILE_MAX];
    char monitor_default[GUEST_LAUNCH_PATH_BYTES_MAX + 1u];
    char shared_default[GUEST_LAUNCH_PATH_BYTES_MAX + 1u];
    char args_buffer[GUEST_LAUNCH_ARGUMENT_BYTES_MAX];
    size_t settings_len;
    uint32_t reserved;
} desk_root_guest_args_io;

typedef struct desk_root_world_ops {
    bool (*open_place)(void *context, uint8_t place, core_str_t path, ports_kfs_t *out_files);
    void (*close_places)(void *context);
    void (*say)(void *context, bool error, core_str_t line);
    bool (*stopping)(void *context);
} desk_root_world_ops;

typedef struct desk_root_world {
    void *context;
    const desk_root_world_ops *ops;
    ports_foreign shots_reader;
    ports_lock_t lock;
    core_str_t lock_key;
    ports_clock_t mono;
    ports_wall_t wall;
    ports_random_t random;
    qmp_port qmp;
    const qmp_sys *reader_sys;
    void *reader_context;
    consolelock_stat_port console_stat;
    desk_ctl_stat_port ctl_stat;
    https_transport transport;
    https_sink sink;
} desk_root_world;

void desk_root_defaults(desk_root_settings *settings);
__attribute__((warn_unused_result)) bool desk_root_parse_args(int32_t count, char **words, desk_root_settings *out, core_buf_t *why);
__attribute__((warn_unused_result)) bool desk_root_parse_guest_args(int32_t count, char **words, desk_root_settings *out, core_buf_t *why);
__attribute__((warn_unused_result)) bool desk_root_validate_guest_args(const desk_root_settings *settings, core_buf_t *why);
__attribute__((warn_unused_result)) bool desk_root_validate_settings(const desk_root_settings *settings, core_buf_t *why);
__attribute__((warn_unused_result)) int32_t desk_root_check_modes(desk_root_world *world, const desk_root_settings *settings);
__attribute__((warn_unused_result)) desk_ctl_stat_port desk_root_stat_port(void);
__attribute__((warn_unused_result)) desk_opening_port desk_root_link_port(desk_root_world *world, core_str_t guest_folder);
__attribute__((warn_unused_result)) desk_app_rc desk_root_open_app(desk_root_world *world, desk_app *app, desk_app_memory *memory,
                                                                   const desk_root_settings *settings);
__attribute__((warn_unused_result)) desk_app_rc desk_root_open_ctl(desk_root_world *world, desk_app *app, desk_ctl_state *ctl,
                                                                   const desk_root_settings *settings);
__attribute__((warn_unused_result)) desk_app_rc desk_root_turn_ctl(desk_app *app, desk_ctl_state *ctl);
__attribute__((warn_unused_result)) int32_t desk_root_cmd_status(desk_root_world *world, const desk_root_settings *settings,
                                                                 desk_ctl_status_io *io_buf);
__attribute__((warn_unused_result)) int32_t desk_root_cmd_clear(desk_root_world *world, const desk_root_settings *settings);
__attribute__((warn_unused_result)) int32_t desk_root_cmd_request(desk_root_world *world, const desk_root_settings *settings);
__attribute__((warn_unused_result)) int32_t desk_root_cmd_guest_args(desk_root_world *world, const desk_root_settings *settings,
                                                                     desk_root_guest_args_io *io_buf);
__attribute__((warn_unused_result)) int32_t desk_root_run(desk_root_world *world, desk_app *app, desk_app_memory *memory,
                                                          const desk_root_settings *settings);
__attribute__((warn_unused_result)) int32_t desk_root_main(int32_t count, char **words);

#endif
