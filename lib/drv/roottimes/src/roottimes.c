#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/drv/secrets/secrets.h"

enum { FOLDER_MODE = 0700, MICROS_OF_MILLI = 1000 };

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
    if (!folder_path(memory) || posix_fs_open(ports->folder, system, NULL, memory->path, FOLDER_MODE) != PORTS_KFS_OK) return false;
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
    if (ports->watched != NULL) *ports->watched = &memory->times;
    memory->counter.book = &memory->times.times.book;
    times_listen(crew);
}

static void name_application(char *digits, const evhost_config *host, core_str_t program) {
    char hex[TIMELIFE_DIGITS];
    core_str_t name = program;
    if (host->code_count > 0) {
        core_hex_write(hex, host->codes[0].digest, sizeof hex / CORE_HEX_SIGNS_OF_BYTE);
        name = (core_str_t){hex, sizeof hex};
    }
    timelife_digits(digits, name);
}

static timelife life_of(const root_crew *crew, timelife_kind kind) {
    const ports_kfs_t *data = &crew->memory->data;
    timelife life = {.kind = kind & UINT8_MAX, .ended = TIMEROW_WHOLE};
    size_t bytes = 0;
    ports_kfs_err_t looked = data->ops->read_all(data->ctx, core_str_from_cstr(EVENTS), NULL, 0, &bytes);
    if (looked == PORTS_KFS_OK || looked == PORTS_KFS_E_TOO_BIG) life.log_bytes = bytes;
    timelife_digits(life.host, crew->world->times.program);
    name_application(life.application, &crew->memory->hosting, crew->world->times.program);
    return life;
}

void root_times_serving(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    timelife life;
    if (!watch->running) return;
    life = life_of(crew, TIMELIFE_START);
    reqtime_live(&watch->times, &life);
    watch->serving = true;
}

void root_times_stopping(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    timelife life;
    if (!watch->running || !watch->serving) return;
    life = life_of(crew, TIMELIFE_STOP);
    reqtime_live(&watch->times, &life);
    watch->serving = false;
}

void root_times_switched(const root_crew *crew, const root_times_switch *how) {
    root_times *watch = &crew->memory->times;
    timelife life;
    if (!watch->running) return;
    life = life_of(crew, TIMELIFE_SWITCH);
    if (how->came_back) life.ended = TIMEROW_CUT;
    life.whole_us = core_at_most_u32(how->waited_ms * MICROS_OF_MILLI, UINT32_MAX);
    name_application(life.before, how->before, crew->world->times.program);
    reqtime_live(&watch->times, &life);
    watch->serving = true;
}

static void flush(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    reqtime_kept kept = reqtime_flush(&watch->times);
    if (kept != REQTIME_KEPT && kept != watch->told) say(crew, WHY[kept]);
    watch->told = kept;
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
    if (!crew->memory->low_space && reqtime_flush_due(&watch->times)) flush(crew);
    reqtime_catch_up(&watch->times);
}

void root_times_end(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (!watch->running) return;
    if (!crew->memory->low_space) flush(crew);
    times_unlisten(crew->world);
    if (crew->world->times.watched != NULL) *crew->world->times.watched = NULL;
    posix_fs_close(crew->world->times.folder);
    watch->running = false;
}
