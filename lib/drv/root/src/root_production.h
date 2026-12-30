#ifndef LIB_DRV_ROOT_SRC_ROOT_PRODUCTION_H
#define LIB_DRV_ROOT_SRC_ROOT_PRODUCTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/fmt/sha256/sha256_steps.h"
#include "lib/io/httpsx/httpsx.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_net/posix_net.h"

enum { ROOT_DIGITS = 12 };

typedef struct root_digest {
    sha256_steps steps;
    int32_t file;
    char digits[ROOT_DIGITS];
    bool opened;
    bool known;
    uint8_t reserved[6];
} root_digest;

typedef struct root_flock {
    int32_t descriptor;
    char path[ROOT_PATH_BYTES];
} root_flock;

typedef struct root_httpsx {
    httpsx_t client;
    const pnet_sys_t *net;
    _Alignas(16) unsigned char heap[HTTPSX_HEAP_BYTES];
    char outgoing[HTTPSX_OUT_BYTES];
    char incoming[HTTPSX_IN_BYTES];
} root_httpsx;

typedef struct root_keydir {
    posix_fs_t files;
    posix_fs_sys_t sys;
    char book[ROOT_PATH_BYTES];
} root_keydir;

__attribute__((warn_unused_result)) bool root_keydir_private(const struct stat *found, uint32_t user);
__attribute__((warn_unused_result)) bool root_keybook_private(posix_fs_lstat_rc looked, const posix_fs_lstat_info *found, uint32_t user);
__attribute__((warn_unused_result)) bool root_keydir_open(root_keydir *keydir, const posix_fs_sys_t *sys, const char *path);
__attribute__((warn_unused_result)) int64_t root_mkdir_refused(void *context, const char *path, uint32_t mode);
void root_digest_open(root_digest *digest, const char *path);
__attribute__((warn_unused_result)) bool root_digest_read_on(void *context, core_str_t *digits);
__attribute__((warn_unused_result)) ports_lock_t root_flock_port(root_flock *lock);
__attribute__((warn_unused_result)) bool root_httpsx_init(root_httpsx *transport, const pnet_sys_t *net, ports_clock_t clock, ports_wall_t wall);
__attribute__((warn_unused_result)) root_exchanger root_httpsx_transport(root_httpsx *transport);

#endif
