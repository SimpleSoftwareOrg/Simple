#include "apps/factory/loop/loopsys.h"

#include <poll.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/src/loopsys_parts.h"
#include "rt/require.h"

extern void (*sigset(int32_t number, void (*handler)(int32_t)))(int32_t);

enum { LOOPSYS_STAMP_BYTES = 64, LOOPSYS_MILLI = 1000, LOOPSYS_HOME_MOST = 900, LOOPSYS_HOME_MODE = 0700, LOOPSYS_ONE_TRY = 1 };

static volatile sig_atomic_t loopsys_ends;

static void loopsys_on_signal(int32_t number) {
    (void)number;
    loopsys_ends = 1;
}

void loopsys_catch_signals(void) {
    rigor_require(sigset(SIGTERM, loopsys_on_signal) != SIG_ERR);
    rigor_require(sigset(SIGINT, loopsys_on_signal) != SIG_ERR);
}

int32_t loopsys_narrow(int64_t number) {
    if (number < 0) return -1;
    return number > INT32_MAX ? INT32_MAX : number & INT32_MAX;
}

int64_t loopsys_now_ms(void *context) {
    loopsys *system = context;
    const ports_wall_t wall = posix_wall_port(&system->clock);
    ports_wall_time_t now = {0};
    if (wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK) return 0;
    return now.sec * LOOPSYS_MILLI + now.ms;
}

static bool loopsys_local(void *context, const char *form, core_buf_t *into) {
    const time_t now = (time_t)(loopsys_now_ms(context) / LOOPSYS_MILLI);
    const struct tm *local = localtime(&now);
    char stamp[LOOPSYS_STAMP_BYTES];
    size_t length;
    if (local == NULL) return false;
    length = strftime(stamp, sizeof stamp, form, local);
    core_buf_put(into, stamp, length);
    return length > 0;
}

static bool loopsys_rest(void *context, int64_t milliseconds) {
    (void)context;
    if (loopsys_ends == 0) (void)poll(NULL, 0, loopsys_narrow(milliseconds));
    return loopsys_ends == 0;
}

static const loopworld_ops loopsys_ops = {
    .run = loopsys_run,
    .now_ms = loopsys_now_ms,
    .local = loopsys_local,
    .room = loopsys_room,
    .read = loopsys_read,
    .lay = loopsys_lay,
    .make = loopsys_make,
    .open = loopsys_open_folder,
    .move = loopsys_move,
    .real = loopsys_real,
    .look = loopsys_look,
    .clear = loopsys_clear,
    .leave = loopsys_leave,
    .say = loopsys_say,
    .rest = loopsys_rest,
};

static core_str_t loopsys_search_path(char *const *environment) {
    static const char name[] = "PATH=";
    for (size_t index = 0; environment[index] != NULL; index++) {
        const core_str_t setting = core_str_from_cstr(environment[index]);
        if (looptext_begins(setting, name)) return looptext_rest(setting, strlen(name));
    }
    return core_str_from_cstr("/usr/local/bin:/usr/bin:/bin");
}

void loopsys_init(loopsys *system, char *const *environment) {
    system->environment = environment;
    system->folder_open = false;
    system->here = -1;
    system->beside = (loopsys_beside){0};
    system->own = "/proc/self/exe";
    system->world = (loopworld){.ops = &loopsys_ops, .context = system, .process = getpid()};
    system->world.search_path = loopsys_search_path(environment);
}

bool loopsys_open(loopsys *system, const char *home) {
    core_str_t path = core_str_from_cstr(home);
    while (path.len > 1 && path.ptr[path.len - 1u] == '/') path.len--;
    if (path.len == 0 || path.len > LOOPSYS_HOME_MOST || !looptext_copy(system->home_path, sizeof system->home_path, path)) return false;
    if (access(system->home_path, F_OK) != 0 || !posix_clock_init_real(&system->clock) || !pflock_init_real(&system->lock)) return false;
    if (posix_fs_open(&system->home, &posix_fs_sys_libc, NULL, system->home_path, LOOPSYS_HOME_MODE) != PORTS_KFS_OK) return false;
    system->here = loopsys_narrow(posix_fs_sys_libc.open_dir(NULL, "."));
    system->world.home = posix_fs_port(&system->home);
    system->world.home_path = core_str_from_cstr(system->home_path);
    return system->here >= 0;
}

void loopsys_close(loopsys *system) {
    loopsys_leave(system);
    if (system->folder_open) posix_fs_close(&system->folder);
    system->folder_open = false;
    posix_fs_close(&system->home);
    (void)close(system->here);
}

bool loopsys_lock(loopsys *system) {
    const ports_lock_t lock = pflock_port(&system->lock);
    core_buf_t path;
    CORE_BUF_START(&path, system->path);
    looptext_put(&path, system->home_path);
    looptext_put(&path, "/lock");
    return lock.ops->acquire(lock.ctx, core_buf_str(&path), LOOPSYS_ONE_TRY) == PORTS_LOCK_OK;
}
