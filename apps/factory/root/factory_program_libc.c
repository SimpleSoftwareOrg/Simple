#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/root/factory_program.h"

static uint8_t libc_kind_of(void *ctx, const char *path) {
    struct stat info;
    (void)ctx;
    if (path == NULL || stat(path, &info) != 0) return FACTORY_PROGRAM_MISSING;
    return S_ISREG(info.st_mode) ? FACTORY_PROGRAM_REGULAR : FACTORY_PROGRAM_OTHER;
}

static bool libc_can_exec(void *ctx, const char *path) {
    (void)ctx;
    return path != NULL && access(path, X_OK) == 0;
}

const factory_program_sys factory_program_sys_libc = {
    .kind_of = libc_kind_of,
    .can_exec = libc_can_exec,
};

bool factory_program_runnable(const factory_program_sys *sys, void *ctx, const char *path) {
    if (sys == NULL || sys->kind_of == NULL || sys->can_exec == NULL) return false;
    if (path == NULL || path[0] == '\0') return false;
    if (sys->kind_of(ctx, path) != FACTORY_PROGRAM_REGULAR) return false;
    return sys->can_exec(ctx, path);
}
