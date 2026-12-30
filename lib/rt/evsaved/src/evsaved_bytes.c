#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evsaved/src/evsaved_internal.h"
#include "lib/rt/rawfile/rawfile.h"

uint32_t evsaved_round8(uint32_t value) {
    return (value + (EVSAVED_ALIGN - 1)) & ~(uint32_t)(EVSAVED_ALIGN - 1);
}

bool evsaved_all_zero(const unsigned char *bytes, uint32_t from, uint32_t until) {
    for (uint32_t index = from; index < until; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

bool evsaved_name_sound(core_str_t name) {
    if (name.ptr == NULL || name.len == 0u || name.len > EVSAVED_NAME_MOST) return false;
    return memchr(name.ptr, 0, name.len) == NULL;
}

core_str_t evsaved_file_name(uint32_t file) {
    return core_str_from_cstr(file == 0u ? "saved.0" : "saved.1");
}

evsaved_rc evsaved_rc_of(ports_kfs_err_t err) {
    if (err == PORTS_KFS_OK) return EVSAVED_OK;
    return err == PORTS_KFS_E_NO_SPACE ? EVSAVED_NO_SPACE : EVSAVED_IO;
}

uint32_t evsaved_chain(uint32_t before, unsigned char *bytes, uint32_t count) {
    uint32_t sum;
    if (count == 0u) return before;
    core_store_le32(bytes, core_load_le32(bytes) ^ before);
    sum = rawfile_crc32c(bytes, count);
    core_store_le32(bytes, core_load_le32(bytes) ^ before);
    return sum;
}
