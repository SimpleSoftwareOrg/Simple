#include "lib/drv/outstore/outstore.h"

#include <errno.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"

int64_t outstore_open_real(void *context, outbook_place place, const char *name) {
    outstore_folders *folders = context;
    if (folders == NULL || name == NULL || (place != OUTBOOK_MEMORY && place != OUTBOOK_DISK)) return -(int64_t)EINVAL;
    const core_str_t base = folders->paths[place];
    const size_t name_len = strlen(name);
    if (base.ptr == NULL || base.len == 0u) return -(int64_t)EINVAL;
    if (base.len + 1u + name_len + 1u > sizeof folders->path) return -(int64_t)ENAMETOOLONG;
    memcpy(folders->path, base.ptr, base.len);
    folders->path[base.len] = '/';
    memcpy(folders->path + base.len + 1u, name, name_len + 1u);
    return posix_fs_open_file(folders->path);
}
