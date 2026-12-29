#ifndef LIB_IO_POSIX_FS_FOREIGN_H
#define LIB_IO_POSIX_FS_FOREIGN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/foreign.h"
#include "lib/io/posix_fs/posix_fs.h"

typedef struct posix_fs_foreign_look {
    uint64_t size;
    uint64_t links;
    bool regular;
} posix_fs_foreign_look;

typedef struct posix_fs_foreign_sys {
    int64_t (*open_file)(void *context, int32_t folder, const char *name);
    int64_t (*look)(void *context, int32_t file, posix_fs_foreign_look *out_look);
    int64_t (*read)(void *context, int32_t file, void *bytes, size_t len);
    int64_t (*close)(void *context, int32_t file);
} posix_fs_foreign_sys;

extern const posix_fs_foreign_sys posix_fs_foreign_libc;

typedef struct posix_fs_foreign {
    const posix_fs_t *folder;
    const posix_fs_foreign_sys *sys;
    void *context;
} posix_fs_foreign;

__attribute__((warn_unused_result)) ports_foreign posix_fs_foreign_port(posix_fs_foreign *reader);

#endif
