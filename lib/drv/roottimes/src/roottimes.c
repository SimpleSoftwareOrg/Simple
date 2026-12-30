#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/drv/secrets/secrets.h"

static const char FOLDER[] = "/times";
static const char OFF_LINE[] = "REQUEST_TIMES";
static const char NOT_KEPT[] = "request times are not kept: ";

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
    const root_world *world = crew->world;
    reqtime_config config = {.clock = world->micros, .wall = world->wall,
                             .limits = {.day_bytes = REQTIME_DAY_BYTES, .folder_bytes = REQTIME_FOLDER_BYTES}};
    if (!folder_path(memory) || !world->open(world->context, ROOT_PLACE_TIMES, memory->path, &config.files)) return false;
    return reqtime_init(&memory->times.times, &config);
}

static void times_listen(const root_crew *crew) {
    const root_world *world = crew->world;
    root_times *watch = &crew->memory->times;
    watch->calls = reqtime_listen(&watch->times, world->listener, TIMEROW_CALL);
    watch->pages = reqtime_listen(&watch->times, world->pages_listener, TIMEROW_PAGE);
    (void)reqtime_listen(&watch->times, world->media_listener, TIMEROW_MEDIA);
    (void)reqtime_listen(&watch->times, world->hooks_listener, TIMEROW_HOOK);
    (void)reqtime_listen(&watch->times, world->keys_listener, TIMEROW_KEYS);
}

void root_times_start(const root_crew *crew, bool wanted) {
    root_memory *memory = crew->memory;
    root_times *watch = &memory->times;
    if (!wanted || crew->world->micros.now_us == NULL || switched_off(memory)) return;
    if (!times_open(crew)) {
        say(crew, "the folder cannot be opened");
        return;
    }
    watch->running = true;
    times_listen(crew);
}

static void flush(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (reqtime_flush(&watch->times)) {
        watch->told = false;
        return;
    }
    if (!watch->told) say(crew, "the file cannot be written");
    watch->told = true;
}

void root_times_turn_begin(root_memory *memory) {
    if (memory->times.running) reqtime_turn_begin(&memory->times.times);
}

void root_times_turn_end(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (!watch->running) return;
    reqtime_turn_end(&watch->times, core_str_from_cstr("run"));
    if (!crew->memory->low_space && reqtime_flush_due(&watch->times)) flush(crew);
}

void root_times_end(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (!watch->running) return;
    if (!crew->memory->low_space) flush(crew);
    reqtime_unlisten(&watch->times);
    watch->running = false;
}

static bool driver_take(void *self, const evhost_delivery *delivery) {
    const root_timed_driver *timed = self;
    return timed->inner.take(timed->inner.self, delivery);
}

static uint32_t driver_idle_ms(const void *self) {
    const root_timed_driver *timed = self;
    return timed->inner.idle_ms(timed->inner.self);
}

static bool driver_busy(const void *self) {
    const root_timed_driver *timed = self;
    return timed->inner.busy(timed->inner.self);
}

static uint32_t driver_report(const void *self, drv_watch *watches, uint32_t capacity) {
    const root_timed_driver *timed = self;
    return timed->inner.report(timed->inner.self, watches, capacity);
}

static void driver_turn(void *self, const drv_turn *turn) {
    const root_timed_driver *timed = self;
    timed->inner.turn(timed->inner.self, turn);
    reqtime_turn_part(timed->times, timed->name);
}

drv root_times_driver(root_memory *memory, uint8_t slot, const char *name, drv inner) {
    root_timed_driver *timed;
    drv outer = {.take = driver_take, .idle_ms = driver_idle_ms, .turn = driver_turn, .busy = driver_busy,
                 .inlet = inner.inlet, .watch_max = inner.watch_max};
    if (!memory->times.running || slot >= DRVLOOP_DRIVERS || inner.take == NULL || inner.turn == NULL) return inner;
    if (inner.idle_ms == NULL || inner.busy == NULL) return inner;
    timed = &memory->times.drivers[slot];
    *timed = (root_timed_driver){.times = &memory->times.times, .inner = inner, .name = core_str_from_cstr(name)};
    outer.self = timed;
    if (inner.report != NULL) outer.report = driver_report;
    return outer;
}
