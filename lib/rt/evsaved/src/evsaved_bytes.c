#include <stdint.h>
#include <string.h>

#include "lib/rt/evsaved/src/evsaved_internal.h"
#include "lib/rt/rawfile/rawfile.h"

uint32_t evsaved_load32(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

uint64_t evsaved_load64(const unsigned char *bytes) {
    return (uint64_t)evsaved_load32(bytes) | ((uint64_t)evsaved_load32(bytes + 4) << 32);
}

void evsaved_store32(unsigned char *bytes, uint32_t value) {
    bytes[0] = value & 0xFFu;
    bytes[1] = (value >> 8) & 0xFFu;
    bytes[2] = (value >> 16) & 0xFFu;
    bytes[3] = (value >> 24) & 0xFFu;
}

void evsaved_store64(unsigned char *bytes, uint64_t value) {
    evsaved_store32(bytes, value & UINT32_MAX);
    evsaved_store32(bytes + 4, (value >> 32) & UINT32_MAX);
}

uint32_t evsaved_round8(uint32_t value) {
    return (value + 7u) & ~7u;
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
    evsaved_store32(bytes, evsaved_load32(bytes) ^ before);
    sum = rawfile_crc32c(bytes, count);
    evsaved_store32(bytes, evsaved_load32(bytes) ^ before);
    return sum;
}
