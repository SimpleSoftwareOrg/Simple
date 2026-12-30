#include <string.h>

#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/drv/secrets/secrets.h"

enum { FOLDER_MODE = 0700, VERSION_PATIENCE_US = 30000000 };

static const char EVENTS[] = "events.raw";
static const char FOLDER[] = "/times";
static const char OFF_LINE[] = "REQUEST_TIMES";
static const char NOT_KEPT[] = "request times are not kept: ";

static const char *const WHY[] = {[REQTIME_KEPT] = "", [REQTIME_DAY_FULL] = "the file of this day is full",
                                  [REQTIME_FOLDER_FULL] = "the folder is full", [REQTIME_NOT_WRITTEN] = "the file cannot be written"};

static int64_t fsync_skipped(void *context, int descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

static void say(const root_crew *crew, const char *text) {
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, NOT_KEPT);
    root_line_put(&line, text);
    root_line_say(crew, &line, false);
}

static bool switched_off(const root_memory *memory) {
    return core_str_eq(secrets_local(&memory->store, core_str_from_cstr(OFF_LINE)), core_str_from_cstr("off"));
}

static bool folder_path(root_memory *memory) {
    core_buf_t path;
    if (!core_buf_init(&path, memory->path, sizeof memory->path)) return false;
    core_buf_put_str(&path, core_str_from_cstr(memory->args.dir));
    core_buf_put_str(&path, core_str_from_cstr(FOLDER));
    return !core_buf_overflow(&path) && core_buf_cstr(&path) != NULL;
}

static bool times_open(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const root_times_ports *ports = &crew->world->times;
    posix_fs_sys_t *system = &memory->times.system;
    const reqtime_config config = {.clock = ports->clock, .files = ports->folder,
                                   .limits = {.day_bytes = REQTIME_DAY_BYTES, .folder_bytes = REQTIME_FOLDER_BYTES}};
    *system = *ports->system;
    system->fsync = fsync_skipped;
    if (!folder_path(memory) || posix_fs_open(ports->folder, system, NULL, (posix_fs_dir_t){memory->path, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    return reqtime_init(&memory->times.times, &config);
}

static void times_listen(const root_crew *crew) {
    const root_world *world = crew->world;
    root_times *watch = &crew->memory->times;
    watch->calls = reqtime_listen(&watch->times, TIMEROW_CALL);
    watch->pages = reqtime_listen(&watch->times, TIMEROW_PAGE);
    plis_times(world->listener, watch->calls);
    plis_times(world->pages_listener, watch->pages);
    plis_times(world->media_listener, reqtime_listen(&watch->times, TIMEROW_MEDIA));
    plis_times(world->hooks_listener, reqtime_listen(&watch->times, TIMEROW_HOOK));
    plis_times(world->keys_listener, reqtime_listen(&watch->times, TIMEROW_KEYS));
}

static void times_unlisten(const root_world *world) {
    plis_times(world->listener, NULL);
    plis_times(world->pages_listener, NULL);
    plis_times(world->media_listener, NULL);
    plis_times(world->hooks_listener, NULL);
    plis_times(world->keys_listener, NULL);
}

void root_times_start(const root_crew *crew, bool wanted) {
    root_memory *memory = crew->memory;
    const root_times_ports *ports = &crew->world->times;
    if (!wanted || ports->clock == NULL || ports->folder == NULL || ports->system == NULL || switched_off(memory)) return;
    if (!times_open(crew)) {
        say(crew, "the folder cannot be opened");
        return;
    }
    memory->times.running = true;
    memory->counter.book = &memory->times.times.book;
    times_listen(crew);
}

static uint64_t next_hour_us(root_times *watch) {
    static const int64_t HOUR_US = 3600000000;
    const int64_t now_us = posix_clock_utc_us(watch->times.book.clock);
    return reqtime_look(&watch->times.book).at_us + (uint64_t)(HOUR_US - (now_us > 0 ? now_us % HOUR_US : 0));
}

static void live(const root_crew *crew, timelife_kind kind) {
    const ports_kfs_t *data = &crew->memory->data;
    const root_times *watch = &crew->memory->times;
    timelife life = {.kind = kind & UINT8_MAX, .ended = TIMEROW_WHOLE};
    size_t bytes = 0;
    ports_kfs_err_t looked = data->ops->read_all(data->ctx, core_str_from_cstr(EVENTS), NULL, 0, &bytes);
    if (looked == PORTS_KFS_OK || looked == PORTS_KFS_E_TOO_BIG) life.log_bytes = bytes;
    memcpy(life.host, watch->version, sizeof life.host);
    memcpy(life.application, watch->version, sizeof life.application);
    if (watch->application.len > 0) timelife_digits(life.application, watch->application);
    reqtime_live(&crew->memory->times.times, &life);
    crew->memory->times.size_due_us = next_hour_us(&crew->memory->times);
}

static void size_turn(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (watch->serving && reqtime_look(&watch->times.book).at_us >= watch->size_due_us) live(crew, TIMELIFE_SIZE);
}

void root_times_serving(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (!watch->running) return;
    watch->versioned = false;
    watch->served_us = reqtime_look(&watch->times.book).at_us;
    memset(watch->version, 0, sizeof watch->version);
    live(crew, TIMELIFE_START);
    watch->serving = true;
}

void root_times_stopping(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (!watch->running || !watch->serving) return;
    live(crew, TIMELIFE_STOP);
    watch->serving = false;
}

static void flush(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    reqtime_kept kept = reqtime_flush(&watch->times);
    if (kept != REQTIME_KEPT && kept != watch->told) say(crew, WHY[kept]);
    watch->told = kept;
}

static bool version_turn(root_memory *memory) {
    root_times *watch = &memory->times;
    if (reqtime_nobody_waits(&watch->times) && drvloop_wait_ms(&memory->loop) > 0) return true;
    return reqtime_look(&watch->times.book).at_us - watch->served_us >= VERSION_PATIENCE_US;
}

static void version_read_on(const root_crew *crew) {
    const root_times_ports *ports = &crew->world->times;
    root_times *watch = &crew->memory->times;
    core_str_t digits = {NULL, 0};
    if (watch->versioned || !watch->serving || ports->read_on == NULL || !version_turn(crew->memory)) return;
    if (!ports->read_on(ports->program, &digits)) {
        drvloop_stay_awake(&crew->memory->loop);
        return;
    }
    watch->versioned = true;
    timelife_digits(watch->version, digits);
    if (digits.len > 0) live(crew, TIMELIFE_VERSION);
}

void root_times_turn_begin(root_memory *memory) {
    if (memory->times.running) reqtime_turn_begin(&memory->times.times);
}

uint8_t root_times_ran(root_memory *memory) {
    root_times_note_presses(memory);
    reqtime_turn_part(&memory->times.times, ROOT_TIMES_RUN);
    return memory->times.times.turn.longest;
}

void root_times_turn_end(const root_crew *crew, core_str_t longest) {
    root_times *watch = &crew->memory->times;
    reqtime_turn_end(&watch->times, longest);
    size_turn(crew);
    if (!crew->memory->low_space && reqtime_flush_due(&watch->times)) flush(crew);
    reqtime_catch_up(&watch->times);
    version_read_on(crew);
}

void root_times_end(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (!watch->running) return;
    if (!crew->memory->low_space) flush(crew);
    times_unlisten(crew->world);
    posix_fs_close(crew->world->times.folder);
    watch->running = false;
}
