#include <stdint.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

bool rawfile_aligned(const void *pointer) {
    return pointer != NULL && __builtin_is_aligned(pointer, RAWFILE_ALIGN);
}

uint64_t rawfile_round8(uint64_t value) {
    return (value + (RAWFILE_ALIGN - 1)) & ~(uint64_t)(RAWFILE_ALIGN - 1);
}

bool rawfile_all_zero(const unsigned char *bytes, uint64_t from, uint64_t until) {
    uint64_t index;
    for (index = from; index < until; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

rawfile_rc rawfile_rc_of(ports_kfs_err_t err) {
    if (err == PORTS_KFS_OK) return RAWFILE_OK;
    if (err == PORTS_KFS_E_NO_SPACE) return RAWFILE_NO_SPACE;
    if (err == PORTS_KFS_E_NAME) return RAWFILE_ARG;
    return RAWFILE_IO;
}
