#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

#include "lib/drv/root/src/root_production.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_rand/posix_rand.h"
#include "lib/io/posix_signal/posix_signal.h"
#include "lib/io/posix_unix/posix_unix.h"

enum { STANDARD_OUT = 1, STANDARD_ERROR = 2, DIRECTORY_MODE = 0700 };

typedef struct root_production {
    root_world world;
    posix_fs_t data;
    posix_fs_t blobs;
    posix_fs_t credentials;
    posix_fs_t media;
    posix_fs_t exports;
    posix_fs_t times;
    root_times *watched;
    posix_fs_sys_t timed_sys;
    posix_fs_sys_t credentials_sys;
    root_keydir keys;
    posix_clock_t clock;
    plis_t listener;
    plis_t media_listener;
    plis_t hooks_listener;
    plis_t keys_listener;
    plis_t pages_listener;
    plis_t line_listener;
    root_flock lock;
    root_httpsx transport;
    root_digest program;
    bool is_begun;
} root_production;

static const char OWN_FILE[] = "/proc/self/exe";
static const char NOT_STARTED[] = "root: cannot start: the clock, the listener or the HTTPS client did not initialise";
static const char NO_SIGNALS[] = "root: cannot start: the signals that stop it cannot be caught";

static root_production production;
static volatile sig_atomic_t stop_asked;

static void on_signal(int signal_number) {
    (void)signal_number;
    stop_asked = 1;
}

static bool catch_signals(void) {
    return posix_signal_catch(SIGTERM, on_signal) && posix_signal_catch(SIGINT, on_signal);
}

static int64_t fsync_timed(void *context, int descriptor) {
    const root_production *self = context;
    root_times *watch = self->watched;
    reqtime_class was;
    int64_t result;
    if (watch == NULL || !watch->running) return posix_fs_libc_fsync(descriptor);
    was = reqtime_enter(&watch->times.book, REQTIME_SYNC);
    result = posix_fs_libc_fsync(descriptor);
    reqtime_leave(&watch->times.book, was);
    return result;
}

static int64_t write_counted(void *context, int descriptor, const void *bytes, size_t len) {
    const root_production *self = context;
    ssize_t wrote = write(descriptor, bytes, len);
    if (wrote < 0) return -(int64_t)errno;
    if (self->watched != NULL) self->watched->times.book.sums.written += (uint64_t)wrote;
    return wrote;
}

static posix_fs_t *place_of(root_production *self, uint8_t place, const posix_fs_sys_t **sys) {
    *sys = &self->timed_sys;
    if (place == ROOT_PLACE_DATA) return &self->data;
    if (place == ROOT_PLACE_BLOBS) return &self->blobs;
    if (place == ROOT_PLACE_MEDIA) return &self->media;
    if (place == ROOT_PLACE_EXPORTS) return &self->exports;
    self->credentials_sys = posix_fs_sys_libc;
    self->credentials_sys.mkdir = root_mkdir_refused;
    *sys = &self->credentials_sys;
    return &self->credentials;
}

static bool open_place(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    root_production *self = context;
    const posix_fs_sys_t *sys = NULL;
    posix_fs_t *opened;
    if (place == ROOT_PLACE_KEYS) {
        posix_fs_close(&self->keys.files);
        *files = posix_fs_port(&self->keys.files);
        return root_keydir_open(&self->keys, &posix_fs_sys_libc, path);
    }
    opened = place_of(self, place, &sys);
    posix_fs_close(opened);
    if (posix_fs_open(opened, sys, self, (posix_fs_dir_t){path, DIRECTORY_MODE}) != PORTS_KFS_OK) return false;
    *files = posix_fs_port(opened);
    return true;
}

static void close_place(void *context, uint8_t place) {
    root_production *self = context;
    if (place == ROOT_PLACE_KEYS) posix_fs_close(&self->keys.files);
}

static void write_all(int descriptor, core_str_t text) {
    size_t done = 0;
    while (done < text.len) {
        ssize_t wrote = write(descriptor, text.ptr + done, text.len - done);
        if (wrote <= 0) return;
        done += (size_t)wrote;
    }
}

static void say_line(void *context, const root_said *said) {
    (void)context;
    write_all(said->error ? STANDARD_ERROR : STANDARD_OUT, said->line);
    write_all(said->error ? STANDARD_ERROR : STANDARD_OUT, (core_str_t){"\n", 1});
}

static bool stopping(void *context) {
    (void)context;
    return stop_asked != 0;
}

static bool production_listeners(root_production *self) {
    root_world *world = &self->world;
    world->listener = &self->listener;
    world->media_listener = &self->media_listener;
    world->hooks_listener = &self->hooks_listener;
    world->keys_listener = &self->keys_listener;
    world->pages_listener = &self->pages_listener;
    world->line_listener = &self->line_listener;
    return plis_init_real(&self->listener) && plis_init_real(&self->media_listener) &&
           plis_init_real(&self->hooks_listener) && plis_init_real(&self->keys_listener) &&
           plis_init_real(&self->pages_listener) && plis_init_real(&self->line_listener);
}

static void production_files(root_production *self) {
    self->timed_sys = posix_fs_sys_libc;
    self->timed_sys.fsync = fsync_timed;
    self->timed_sys.write = write_counted;
    self->world.times = (root_times_ports){.clock = &self->clock, .folder = &self->times, .system = &posix_fs_sys_libc, .watched = &self->watched,
                                             .program = &self->program, .read_on = root_digest_read_on};
}

static bool production_init(root_production *self) {
    root_world *world = &self->world;
    root_digest_open(&self->program, OWN_FILE);
    if (!posix_clock_init_real(&self->clock) || !production_listeners(self)) return false;
    production_files(self);
    world->context = self;
    world->open = open_place;
    world->close = close_place;
    world->say = say_line;
    world->stopping = stopping;
    world->mono = posix_clock_port(&self->clock);
    world->wall = posix_wall_port(&self->clock);
    world->random = prand_port();
    world->local = &punix_sys_libc;
    world->lock = root_flock_port(&self->lock);
    if (!root_httpsx_init(&self->transport, &pnet_sys_libc, world->mono, world->wall)) return false;
    world->transport = root_httpsx_transport(&self->transport);
    return true;
}

static const root_world *not_started(const char *cause) {
    root_said said = {.line = core_str_from_cstr(cause), .error = true};
    say_line(NULL, &said);
    return NULL;
}

const root_world *root_world_real(void) {
    if (!production.is_begun && !production_init(&production)) return not_started(NOT_STARTED);
    production.is_begun = true;
    return catch_signals() ? &production.world : not_started(NO_SIGNALS);
}
