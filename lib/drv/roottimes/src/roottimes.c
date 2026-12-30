#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/drv/secrets/secrets.h"

enum { FOLDER_MODE = 0700 };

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
    const root_times_ports *ports = &crew->world->times;
    const reqtime_config config = {.clock = ports->clock, .files = ports->folder,
                                   .limits = {.day_bytes = REQTIME_DAY_BYTES, .folder_bytes = REQTIME_FOLDER_BYTES}};
    if (!folder_path(memory) || posix_fs_open(ports->folder, ports->system, NULL, memory->path, FOLDER_MODE) != PORTS_KFS_OK) return false;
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
    if (!wanted || ports->clock == NULL || ports->folder == NULL || switched_off(memory)) return;
    if (!times_open(crew)) {
        say(crew, "the folder cannot be opened");
        return;
    }
    memory->times.running = true;
    memory->counter.book = &memory->times.times.book;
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

uint8_t root_times_ran(root_memory *memory) {
    if (!memory->times.running) return ROOT_TIMES_RUN;
    root_times_note_presses(memory);
    reqtime_turn_part(&memory->times.times, ROOT_TIMES_RUN);
    return memory->times.times.turn.longest;
}

void root_times_turn_end(const root_crew *crew, core_str_t longest) {
    root_times *watch = &crew->memory->times;
    if (!watch->running) return;
    reqtime_turn_end(&watch->times, longest);
    if (!crew->memory->low_space && reqtime_flush_due(&watch->times)) flush(crew);
}

void root_times_end(const root_crew *crew) {
    root_times *watch = &crew->memory->times;
    if (!watch->running) return;
    if (!crew->memory->low_space) flush(crew);
    times_unlisten(crew->world);
    posix_fs_close(crew->world->times.folder);
    watch->running = false;
}
