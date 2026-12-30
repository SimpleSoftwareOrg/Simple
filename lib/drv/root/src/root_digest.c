#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/hex.h"
#include "lib/drv/root/src/root_production.h"
#include "lib/fmt/sha256/sha256_steps.h"

enum { PIECE_BYTES = 65536 };

static bool add_all(sha256_steps *steps, int32_t file) {
    static unsigned char piece[PIECE_BYTES];
    int64_t got = 1;
    while (got > 0) {
        got = posix_fs_sys_libc.read(NULL, file, piece, sizeof piece);
        if (got > 0) sha256_steps_add(steps, piece, (size_t)got);
    }
    return got == 0;
}

core_str_t root_file_digest(const char *path, char *digits) {
    unsigned char digest[SHA256_BYTES];
    sha256_steps steps;
    int32_t file = open(path, O_RDONLY | O_CLOEXEC);
    bool read;
    if (file < 0) return (core_str_t){NULL, 0};
    sha256_steps_begin(&steps);
    read = add_all(&steps, file);
    if (!sha256_steps_end(&steps, digest) || posix_fs_sys_libc.close(NULL, file) != 0 || !read) return (core_str_t){NULL, 0};
    core_hex_write(digits, digest, ROOT_DIGITS / CORE_HEX_SIGNS_OF_BYTE);
    return (core_str_t){digits, ROOT_DIGITS};
}
