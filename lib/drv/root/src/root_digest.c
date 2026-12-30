#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/root/src/root_production.h"

enum { PIECE_BYTES = 65536 };

void root_digest_open(root_digest *digest, const char *path) {
    if (digest->opened) return;
    digest->opened = true;
    if (!core_narrow_i32(posix_fs_sys_libc.openat(NULL, -1, path, POSIX_FS_OPEN_READ), &digest->file)) digest->file = -1;
    sha256_steps_begin(&digest->steps);
}

static core_str_t digest_told(const root_digest *digest) {
    return digest->known ? (core_str_t){digest->digits, ROOT_DIGITS} : (core_str_t){NULL, 0};
}

static void digest_end(root_digest *digest, bool whole) {
    unsigned char bytes[SHA256_BYTES];
    bool ended = sha256_steps_end(&digest->steps, bytes);
    bool closed = posix_fs_sys_libc.close(NULL, digest->file) == 0;
    digest->file = -1;
    digest->known = whole && ended && closed;
    if (digest->known) core_hex_write(digest->digits, bytes, ROOT_DIGITS / CORE_HEX_SIGNS_OF_BYTE);
}

bool root_digest_read_on(void *context, core_str_t *digits) {
    static unsigned char piece[PIECE_BYTES];
    root_digest *digest = context;
    int64_t got;
    *digits = digest_told(digest);
    if (digest->file < 0) return true;
    got = posix_fs_sys_libc.read(NULL, digest->file, piece, sizeof piece);
    if (got > 0) sha256_steps_add(&digest->steps, piece, (size_t)got);
    if (got <= 0) digest_end(digest, got == 0);
    *digits = digest_told(digest);
    return got <= 0;
}
