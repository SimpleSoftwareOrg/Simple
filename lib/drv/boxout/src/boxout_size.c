#include "lib/drv/boxout/src/boxout_size.h"

#include <stddef.h>

bool boxout_size(const ports_kfs_t *files, core_str_t name, uint64_t *size) {
    size_t count = 0;
    ports_kfs_err_t result = files->ops->read_all(files->ctx, name, (ports_room_t){NULL, 0}, &count);
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG && result != PORTS_KFS_E_NOT_FOUND) {
        return false;
    }
    *size = count;
    return true;
}
