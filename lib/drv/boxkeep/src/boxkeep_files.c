#include "lib/drv/boxkeep/src/boxkeep_parts.h"

uint64_t boxkeep_now(const boxkeep *keep) {
    return keep->config.clock.ops->now_ms(keep->config.clock.ctx);
}

boxkeep_presence boxkeep_look(const boxkeep *keep, const char *name) {
    const ports_kfs_t *files = &keep->config.files;
    size_t count = 0;
    ports_kfs_err_t result = files->ops->read_all(files->ctx, core_str_from_cstr(name), (ports_room_t){NULL, 0}, &count);
    if (result == PORTS_KFS_E_NOT_FOUND) {
        return BOXKEEP_ABSENT;
    }
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG ? BOXKEEP_PRESENT : BOXKEEP_UNKNOWN;
}

ports_kfs_err_t boxkeep_load(boxkeep *keep, const char *name, core_str_t *text) {
    const ports_kfs_t *files = &keep->config.files;
    size_t count = 0;
    ports_kfs_err_t result = files->ops->read_all(files->ctx, core_str_from_cstr(name), (ports_room_t){keep->scratch, sizeof keep->scratch}, &count);
    *text = (core_str_t){keep->scratch, result == PORTS_KFS_OK ? count : 0u};
    return result;
}

bool boxkeep_store(const boxkeep *keep, const char *name, const void *bytes, size_t count) {
    const ports_kfs_t *files = &keep->config.files;
    return files->ops->replace(files->ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, count}, BOXKEEP_FILE_MODE) == PORTS_KFS_OK;
}

void boxkeep_release(boxkeep *keep) {
    keep->phase = BOXKEEP_IDLE;
    (void)keep->config.lock.ops->release(keep->config.lock.ctx);
}
