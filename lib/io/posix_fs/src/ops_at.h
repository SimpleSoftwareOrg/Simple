#ifndef POSIX_FS_SRC_OPS_AT_H
#define POSIX_FS_SRC_OPS_AT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { POSIX_FS_PERMISSION_BITS = 0777 };

typedef struct posix_fs_cbytes_t {
    const unsigned char *data;
    size_t len;
} posix_fs_cbytes_t;

__attribute__((warn_unused_result)) int64_t posix_fs_sys_pread(void *ctx, int32_t fd, posix_fs_span_t span, uint64_t offset);
__attribute__((warn_unused_result)) ports_kfs_err_t posix_fs_map(int64_t r);
__attribute__((warn_unused_result)) ports_kfs_err_t posix_fs_gate_name(const posix_fs_t *f, core_str_t name, char *nm);
__attribute__((warn_unused_result)) int64_t posix_fs_c_openat(const posix_fs_t *f, const char *nm, posix_fs_open_kind_t kind, int *fd);
__attribute__((warn_unused_result)) int64_t posix_fs_c_fsize(const posix_fs_t *f, int32_t fd);
__attribute__((warn_unused_result)) int64_t posix_fs_c_fsync(const posix_fs_t *f, int32_t fd);
void posix_fs_c_take_back(const posix_fs_t *f, const char *nm);
void posix_fs_c_close(const posix_fs_t *f, int32_t fd);
__attribute__((warn_unused_result)) int64_t posix_fs_c_unlinkat(const posix_fs_t *f, const char *nm);
__attribute__((warn_unused_result)) ports_kfs_err_t posix_fs_write_all(const posix_fs_t *f, int32_t fd, posix_fs_cbytes_t src, size_t *done);
__attribute__((warn_unused_result)) ports_kfs_err_t posix_fs_op_replace(void *c, core_str_t name, const void *p, size_t n, uint16_t mode);
__attribute__((warn_unused_result)) ports_kfs_err_t posix_fs_op_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *n);
__attribute__((warn_unused_result)) ports_kfs_err_t posix_fs_op_truncate(void *ctx, core_str_t name, uint64_t size);

#endif
