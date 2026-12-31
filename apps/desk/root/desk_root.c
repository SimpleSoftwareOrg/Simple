#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/desk/root/desk_root.h"
#include "apps/desk/root/desk_root_transport.h"
#include "lib/io/httpsx/httpsx.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/foreign.h"
#include "lib/io/posix_fs/own_file.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_rand/posix_rand.h"
#include "systems/desk/guest/screen/screen.h"
#include "systems/desk/work/club_calls/club_calls.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/verify/verify.h"

enum {
    DESK_ROOT_DIR_MODE = 0700,
    DESK_ROOT_MEDIA_DIR_MODE = 0750,
    DESK_ROOT_STDERR = 2
};

typedef struct desk_root_flock {
    int32_t descriptor;
    char path[DESK_ROOT_PATH_MAX + 32u];
} desk_root_flock;

typedef struct desk_root_prod {
    desk_app app;
    desk_app_memory memory;
    desk_ctl_state ctl;
    desk_root_world world;
    posix_fs_t data_fs;
    posix_fs_t blobs_fs;
    posix_fs_t shots_fs;
    posix_fs_foreign shots_reader;
    posix_fs_t media_fs;
    posix_fs_t creds_fs;
    posix_fs_t settings_fs;
    posix_fs_t status_fs;
    posix_fs_t spool_fs;
    posix_fs_t guest_fs;
    posix_fs_t guest_config_fs;
    posix_fs_sys_t ro_sys;
    posix_fs_sys_t guest_sys;
    posix_clock_t clock;
    qmp_io qmp_client;
    char qmp_rx[GUESTMON_LINE_CAP];
    desk_root_flock lock;
    desk_root_https transport;
    char why_buf[256];
    char lock_buf[DESK_ROOT_PATH_MAX + 32u];
    desk_ctl_status_io status_io;
    desk_root_guest_args_io guest_args_io;
    unsigned char cfg_buf[512];
    desk_root_settings settings;
} desk_root_prod;

static desk_root_prod desk_prod;
static volatile sig_atomic_t desk_stop_asked;

static void desk_root_on_signal(int signal_num) {
    (void)signal_num;
    desk_stop_asked = 1;
}

static void desk_root_say(void *context, bool error, core_str_t line) {
    int32_t desc = error ? DESK_ROOT_STDERR : 1;
    size_t done = 0u;
    (void)context;
    while (done < line.len) {
        ssize_t wrote = write(desc, line.ptr + done, line.len - done);
        if (wrote <= 0) return;
        done += (size_t)wrote;
    }
    (void)write(desc, "\n", 1u);
}

static void desk_root_say_msg(desk_root_world *world, bool error, const char *text) {
    if (world != NULL && world->ops != NULL && world->ops->say != NULL) {
        world->ops->say(world->context, error, core_str_from_cstr(text));
    }
}

static bool desk_root_stopping(void *context) {
    (void)context;
    return desk_stop_asked != 0;
}

static int64_t desk_root_refuse_mkdir(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -1;
}

static posix_fs_t *desk_root_guest_slot(desk_root_prod *prod, uint8_t place, const posix_fs_sys_t **sys) {
    prod->guest_sys = posix_fs_own_sys();
    prod->guest_sys.mkdir = desk_root_refuse_mkdir;
    *sys = &prod->guest_sys;
    return place == DESK_ROOT_PLACE_GUEST ? &prod->guest_fs : &prod->guest_config_fs;
}

static posix_fs_t *desk_root_fs_slot(desk_root_prod *prod, uint8_t place,
                                     const posix_fs_sys_t **sys) {
    *sys = &posix_fs_sys_libc;
    if (place == DESK_ROOT_PLACE_DATA) return &prod->data_fs;
    if (place == DESK_ROOT_PLACE_BLOBS) return &prod->blobs_fs;
    if (place == DESK_ROOT_PLACE_SHOTS) return &prod->shots_fs;
    if (place == DESK_ROOT_PLACE_MEDIA) return &prod->media_fs;
    prod->ro_sys = posix_fs_sys_libc;
    prod->ro_sys.mkdir = desk_root_refuse_mkdir;
    *sys = &prod->ro_sys;
    if (place == DESK_ROOT_PLACE_SETTINGS) return &prod->settings_fs;
    if (place == DESK_ROOT_PLACE_STATUS) return &prod->status_fs;
    if (place == DESK_ROOT_PLACE_SPOOL) return &prod->spool_fs;
    return &prod->creds_fs;
}

static bool desk_root_open_place(void *context, uint8_t place, core_str_t path, ports_kfs_t *out_files) {
    desk_root_prod *prod = context;
    const posix_fs_sys_t *sys = NULL;
    posix_fs_t *slot;
    char zpath[DESK_ROOT_PATH_MAX + 1u];
    if (path.len == 0u || path.len > DESK_ROOT_PATH_MAX) return false;
    memcpy(zpath, path.ptr, path.len);
    zpath[path.len] = '\0';
    slot = place >= DESK_ROOT_PLACE_GUEST ? desk_root_guest_slot(prod, place, &sys) : desk_root_fs_slot(prod, place, &sys);
    posix_fs_close(slot);
    posix_fs_dir_t dir = {zpath, place == DESK_ROOT_PLACE_MEDIA ? DESK_ROOT_MEDIA_DIR_MODE : DESK_ROOT_DIR_MODE};
    if (posix_fs_open(slot, sys, NULL, dir) != PORTS_KFS_OK) {
        return false;
    }
    *out_files = posix_fs_port(slot);
    return true;
}

static void desk_root_close_places(void *context) {
    desk_root_prod *prod = context;
    posix_fs_close(&prod->guest_config_fs);
    posix_fs_close(&prod->guest_fs);
    posix_fs_close(&prod->spool_fs);
    posix_fs_close(&prod->status_fs);
    posix_fs_close(&prod->settings_fs);
    posix_fs_close(&prod->creds_fs);
    posix_fs_close(&prod->media_fs);
    posix_fs_close(&prod->shots_fs);
    posix_fs_close(&prod->blobs_fs);
    posix_fs_close(&prod->data_fs);
}

static int32_t desk_root_desc_of(int64_t raw) {
    int32_t out = -1;
    if (raw < 0 || raw > INT32_MAX) return -1;
    memcpy(&out, &raw, sizeof out);
    return out;
}

static int64_t desk_root_open_lock_desc(desk_root_flock *lock) {
    const posix_fs_sys_t *sys = &posix_fs_sys_libc;
    size_t cut = strlen(lock->path);
    int32_t dir_desc;
    int64_t file_desc;
    while (cut > 0u && lock->path[cut - 1u] != '/') cut--;
    if (cut == 0u) dir_desc = desk_root_desc_of(sys->open_dir(NULL, "."));
    else if (cut == 1u) dir_desc = desk_root_desc_of(sys->open_dir(NULL, "/"));
    else {
        lock->path[cut - 1u] = '\0';
        dir_desc = desk_root_desc_of(sys->open_dir(NULL, lock->path));
    }
    if (dir_desc < 0) return -1;
    file_desc = sys->openat(NULL, dir_desc, lock->path + cut, POSIX_FS_OPEN_APPEND_NEW);
    if (file_desc == -EEXIST) file_desc = sys->openat(NULL, dir_desc, lock->path + cut, POSIX_FS_OPEN_APPEND);
    (void)sys->close(NULL, dir_desc);
    return file_desc;
}

static ports_lock_err_t desk_root_lock_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    desk_root_flock *lock = context;
    int32_t file_desc;
    (void)deadline_ms;
    if (key.ptr == NULL || key.len == 0u || key.len >= sizeof lock->path) return PORTS_LOCK_E_ARG;
    if (lock->descriptor >= 0) return PORTS_LOCK_E_HELD;
    memcpy(lock->path, key.ptr, key.len);
    lock->path[key.len] = '\0';
    file_desc = desk_root_desc_of(desk_root_open_lock_desc(lock));
    if (file_desc < 0) return PORTS_LOCK_E_ERROR;
    if (flock(file_desc, LOCK_EX | LOCK_NB) == 0) {
        lock->descriptor = file_desc;
        return PORTS_LOCK_OK;
    }
    (void)posix_fs_sys_libc.close(NULL, file_desc);
    return errno == EWOULDBLOCK ? PORTS_LOCK_E_BUSY : PORTS_LOCK_E_ERROR;
}

static ports_lock_err_t desk_root_lock_release(void *context) {
    desk_root_flock *lock = context;
    if (lock->descriptor < 0) return PORTS_LOCK_E_NOT_HELD;
    (void)posix_fs_sys_libc.close(NULL, lock->descriptor);
    lock->descriptor = -1;
    return PORTS_LOCK_OK;
}

static bool desk_root_lock_held(void *context) {
    const desk_root_flock *lock = context;
    return lock->descriptor >= 0;
}

static const ports_lock_ops_t desk_root_lock_ops = {
    .acquire = desk_root_lock_acquire,
    .release = desk_root_lock_release,
    .held = desk_root_lock_held,
};

static void desk_root_push_display(desk_app *app, const desk_root_settings *settings) {
    guest_input_frame_set frame = {.width = settings->display_width, .height = settings->display_height};
    guest_screen_size_set sz_ev = {.width = settings->display_width, .height = settings->display_height};
    uint32_t bytes = 0u;
    const screen_state *screen = desk_app_selector_state(app, app->sel_screen, &bytes);
    if (screen != NULL && bytes == sizeof *screen && screen->size_set != 0u) return;
    desk_app_tell_host(app, GUEST_INPUT_FRAME_SET, &frame, sizeof frame);
    desk_app_tell_host(app, GUEST_SCREEN_SIZE_SET, &sz_ev, sizeof sz_ev);
}

static uint16_t desk_root_u16(size_t value) {
    uint16_t out = 0u;
    if (value > UINT16_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

enum { CLUB_BACKOFF_FIRST_S = 5, CLUB_BACKOFF_MOST_S = 300, CLUB_BUDGET_MS = 10000 };

static void desk_root_push_club_cfg(desk_app *app, const desk_root_settings *settings) {
    uint32_t bytes = 0u;
    const club_calls_state *club = desk_app_selector_state(app, app->sel_club_calls, &bytes);
    if (club != NULL && bytes == sizeof *club && club_calls_is_configured(club)) return;
    club_calls_config_text parts = {
        .host = settings->club_host, .path = settings->club_path,
        .secret_name = settings->club_secret_name,
    };
    work_club_config_set hdr = {
        .lease_renew_s = 0u, .report_backoff_base_s = CLUB_BACKOFF_FIRST_S, .report_backoff_max_s = CLUB_BACKOFF_MOST_S,
        .host_bytes = desk_root_u16(settings->club_host.len),
        .path_bytes = desk_root_u16(settings->club_path.len),
        .secret_name_bytes = desk_root_u16(settings->club_secret_name.len), .budget_ms = CLUB_BUDGET_MS,
    };
    uint32_t len = club_calls_pack_config(&hdr, &parts, desk_prod.cfg_buf, sizeof desk_prod.cfg_buf);
    if (len > 0u) desk_app_tell_host(app, WORK_CLUB_CONFIG_SET, desk_prod.cfg_buf, len);
}

static bool desk_root_open_all_places(desk_root_world *world, const desk_root_settings *settings,
                                      desk_app_config *cfg) {
    if (!world->ops->open_place(world->context, DESK_ROOT_PLACE_DATA, settings->data_dir, &cfg->data_files)) return false;
    if (!world->ops->open_place(world->context, DESK_ROOT_PLACE_BLOBS, settings->blobs_dir, &cfg->blob_files)) return false;
    if (!world->ops->open_place(world->context, DESK_ROOT_PLACE_SHOTS, settings->shots_dir, &cfg->shots_files)) return false;
    if (settings->media_dir.len > 0u &&
        !world->ops->open_place(world->context, DESK_ROOT_PLACE_MEDIA, settings->media_dir, &cfg->media_files)) {
        return false;
    }
    return world->ops->open_place(world->context, DESK_ROOT_PLACE_CREDS, settings->creds_dir, &cfg->creds_dir);
}

static void desk_root_fill_ports(const desk_root_world *world, desk_app_config *cfg) {
    cfg->lock = world->lock; cfg->lock_key = world->lock_key; cfg->mono = world->mono;
    cfg->shots_reader = world->shots_reader;
    cfg->reader_sys = world->reader_sys; cfg->reader_context = world->reader_context;
    cfg->wall = world->wall; cfg->random = world->random; cfg->qmp = world->qmp;
    cfg->console_stat = world->console_stat; cfg->transport = world->transport; cfg->sink = world->sink;
}

static void desk_root_fill_app_cfg(desk_root_world *world, const desk_root_settings *settings,
                                   desk_app_config *cfg) {
    desk_root_fill_ports(world, cfg);
    cfg->event_file_name = core_str_from_cstr("events.raw");
    cfg->creds_file = settings->creds_file;
    cfg->socket_path = settings->socket_path;
    cfg->reader_socket = settings->reader_socket;
    cfg->link = desk_root_link_port(world, settings->guest_folder);
    cfg->shots_dir = settings->shots_dir;
    cfg->lock_path = settings->lock_path;
    cfg->lock_uid = settings->lock_uid;
    cfg->club_host = settings->club_host;
    cfg->club_path = settings->club_path;
    cfg->club_secret_name = settings->club_secret_name;
    cfg->verifier_secret_name = settings->verifier_secret_name;
    cfg->display_width = settings->display_width;
    cfg->display_height = settings->display_height;
    cfg->qmp_timeout_ms = settings->qmp_timeout_ms;
    cfg->verifier_timeout_s = settings->verifier_timeout_s;
    cfg->check_states = true;
}

static void desk_root_push_verify_timeout(desk_app *app, const desk_root_settings *settings) {
    uint32_t bytes = 0u;
    const verify_state *ver = desk_app_selector_state(app, app->sel_verify, &bytes);
    work_verify_timeout_set cfg = {.timeout_ticks = settings->verifier_timeout_s};
    if (ver != NULL && bytes == sizeof *ver &&
        ver->verify_timeout_set != 0u && ver->verify_timeout_ticks == settings->verifier_timeout_s) {
        return;
    }
    desk_app_tell_host(app, WORK_VERIFY_TIMEOUT_SET, &cfg, sizeof cfg);
}

static uint32_t desk_root_u32(size_t value) {
    uint32_t out = 0u;
    if (value > UINT32_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static void desk_root_push_media_dir(desk_app *app, const desk_root_settings *settings) {
    uint32_t bytes = 0u;
    const run_state *run = desk_app_selector_state(app, app->sel_run, &bytes);
    work_media_dir_set hdr = {.path_bytes = desk_root_u16(settings->guest_media_dir.len)};
    uint32_t total = desk_root_u32(sizeof hdr + settings->guest_media_dir.len);
    if (total == 0u || settings->guest_media_dir.len == 0u || settings->guest_media_dir.len > WORK_MEDIA_DIR_MAX) return;
    if (run != NULL && bytes == sizeof *run && run->media_dir_len == settings->guest_media_dir.len &&
        memcmp(run->media_dir, settings->guest_media_dir.ptr, settings->guest_media_dir.len) == 0) return;
    memcpy(desk_prod.cfg_buf, &hdr, sizeof hdr);
    memcpy(desk_prod.cfg_buf + sizeof hdr, settings->guest_media_dir.ptr, settings->guest_media_dir.len);
    desk_app_tell_host(app, WORK_MEDIA_DIR_SET, desk_prod.cfg_buf, total);
}

static void desk_root_push_defaults(desk_app *app, const desk_root_settings *settings) {
    if (settings->settings_full.len != 0u) return;
    desk_root_push_display(app, settings);
    desk_root_push_club_cfg(app, settings);
    desk_app_flush_host_queue(app);
    desk_root_push_media_dir(app, settings);
    desk_root_push_verify_timeout(app, settings);
}

desk_app_rc desk_root_open_app(desk_root_world *world, desk_app *app, desk_app_memory *memory,
                               const desk_root_settings *settings) {
    desk_app_config *cfg;
    desk_app_rc status;
    if (world == NULL || app == NULL || memory == NULL || settings == NULL) return DESK_APP_E_ARG;
    if (!desk_root_validate_settings(settings, NULL)) return DESK_APP_E_CONFIG;
    cfg = &memory->open_config;
    memset(cfg, 0, sizeof *cfg);
    if (!desk_root_open_all_places(world, settings, cfg)) {
        world->ops->close_places(world->context);
        return DESK_APP_E_HOST;
    }
    desk_root_fill_app_cfg(world, settings, cfg);
    status = desk_app_start(app, memory, cfg);
    if (status != DESK_APP_OK) { world->ops->close_places(world->context); return status; }
    desk_root_push_defaults(app, settings);
    return DESK_APP_OK;
}

static int32_t desk_root_run_turns(desk_root_world *world, desk_app *app,
                                   const desk_root_settings *settings) {
    desk_app_rc turn_rc = desk_root_open_ctl(world, app, &desk_prod.ctl, settings);
    while (!world->ops->stopping(world->context)) {
        if (turn_rc == DESK_APP_OK) turn_rc = desk_root_turn_ctl(app, &desk_prod.ctl);
        if (turn_rc != DESK_APP_OK && turn_rc != DESK_APP_E_LOW_SPACE) {
            desk_app_stop(app);
            world->ops->close_places(world->context);
            desk_root_say_msg(world, true, "desk_worker: stopped on host error");
            return DESK_ROOT_EXIT_FAILED;
        }
    }
    desk_app_stop(app);
    world->ops->close_places(world->context);
    return DESK_ROOT_EXIT_OK;
}

int32_t desk_root_run(desk_root_world *world, desk_app *app, desk_app_memory *memory,
                      const desk_root_settings *settings) {
    desk_app_rc status;
    int32_t mode_rc = desk_root_check_modes(world, settings);
    if (mode_rc != DESK_ROOT_EXIT_OK) return mode_rc;
    status = desk_root_open_app(world, app, memory, settings);
    if (status != DESK_APP_OK) {
        desk_root_say_msg(world, true, "desk_worker: failed to start");
        return DESK_ROOT_EXIT_FAILED;
    }
    return desk_root_run_turns(world, app, settings);
}

static bool desk_root_init_https(desk_root_prod *prod) {
    httpsx_config_t hcfg = {.net = &pnet_sys_libc, .clock = posix_clock_port(&prod->clock),
                            .wall = posix_wall_port(&prod->clock), .user_agent = core_str_from_cstr("simple-desk/0.1"),
                            .heap = prod->transport.heap, .heap_size = sizeof prod->transport.heap,
                            .out = prod->transport.outgoing, .out_cap = sizeof prod->transport.outgoing,
                            .in = prod->transport.incoming, .in_cap = sizeof prod->transport.incoming};
    return httpsx_init(&prod->transport.client, &hcfg);
}

static bool desk_root_init_prod(desk_root_prod *prod, const desk_root_settings *settings, char *lock_buf) {
    prod->lock.descriptor = -1;
    if (!posix_clock_init_real(&prod->clock)) return false;
    if (!qmp_io_init_real(&prod->qmp_client, prod->qmp_rx, sizeof prod->qmp_rx)) return false;
    if (!desk_root_init_https(prod)) return false;
    memcpy(lock_buf, settings->data_dir.ptr, settings->data_dir.len);
    memcpy(lock_buf + settings->data_dir.len, "/events.raw.lock", sizeof "/events.raw.lock");
    return true;
}

static const desk_root_world_ops desk_root_prod_world_ops = {
    .open_place = desk_root_open_place,
    .close_places = desk_root_close_places,
    .say = desk_root_say,
    .stopping = desk_root_stopping,
};

static void desk_root_bind_prod_min(desk_root_prod *prod) {
    prod->world = (desk_root_world){
        .context = prod, .ops = &desk_root_prod_world_ops, .mono = posix_clock_port(&prod->clock),
        .wall = posix_wall_port(&prod->clock), .random = prand_port(),
        .ctl_stat = desk_root_stat_port()};
}

static const https_transport_ops desk_root_transport_ops = {.exchange = desk_root_https_exchange};

static void desk_root_bind_prod(desk_root_prod *prod, const char *lock_buf) {
    desk_root_bind_prod_min(prod);
    prod->world.lock = (ports_lock_t){.ops = &desk_root_lock_ops, .ctx = &prod->lock};
    prod->world.lock_key = core_str_from_cstr(lock_buf);
    prod->shots_reader = (posix_fs_foreign){.folder = &prod->shots_fs, .sys = &posix_fs_foreign_libc};
    prod->world.shots_reader = posix_fs_foreign_port(&prod->shots_reader);
    prod->world.qmp = qmp_io_port(&prod->qmp_client);
    prod->world.reader_sys = &qmp_sys_libc;
    prod->world.console_stat = consolelock_posix_stat_port();
    prod->world.transport = (https_transport){.context = &prod->transport, .ops = &desk_root_transport_ops};
    prod->world.sink = (https_sink){.context = prod, .say = desk_root_say};
}

static int32_t desk_root_run_cmd(desk_root_prod *prod) {
    if (!posix_clock_init_real(&prod->clock)) return DESK_ROOT_EXIT_FAILED;
    desk_root_bind_prod_min(prod);
    if (prod->settings.mode == DESK_CTL_MODE_STATUS) return desk_root_cmd_status(&prod->world, &prod->settings, &prod->status_io);
    if (prod->settings.mode == DESK_CTL_MODE_GUEST_ARGS) {
        return desk_root_cmd_guest_args(&prod->world, &prod->settings, &prod->guest_args_io);
    }
    return desk_root_cmd_request(&prod->world, &prod->settings);
}

static int32_t desk_root_serve_main(desk_root_prod *prod) {
    if (prod->settings.has_owner_uid == 0u) {
        prod->settings.owner_uid = (uint32_t)geteuid(); prod->settings.has_owner_uid = 1u;
    }
    if (!desk_root_init_prod(prod, &prod->settings, prod->lock_buf)) {
        desk_root_say(NULL, true, core_str_from_cstr("desk_worker: driver init failed")); return DESK_ROOT_EXIT_FAILED;
    }
    desk_root_bind_prod(prod, prod->lock_buf);
    desk_stop_asked = 0;
    (void)signal(SIGTERM, desk_root_on_signal); (void)signal(SIGINT, desk_root_on_signal);
    return desk_root_run(&prod->world, &prod->app, &prod->memory, &prod->settings);
}

int32_t desk_root_main(int32_t count, char **words) {
    core_buf_t why;
    CORE_BUF_START(&why, desk_prod.why_buf);
    if (!desk_root_parse_args(count, words, &desk_prod.settings, &why)) {
        desk_root_say(NULL, true, core_buf_str(&why)); return DESK_ROOT_EXIT_USAGE;
    }
    if (desk_prod.settings.mode != DESK_CTL_MODE_SERVE) {
        return desk_root_run_cmd(&desk_prod);
    }
    return desk_root_serve_main(&desk_prod);
}
