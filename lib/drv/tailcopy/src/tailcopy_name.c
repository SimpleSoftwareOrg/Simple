#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/drv/tailcopy/src/tailcopy_internal.h"

enum { NAME_LEAST_PRINT = 32, NAME_DEL = 127, NAME_GEN_DIGITS = 10, MACHINE_DIGITS = 2 };

static bool tailcopy_is_set_byte(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-';
}

static bool tailcopy_is_digit(unsigned char byte) { return byte >= '0' && byte <= '9'; }

bool tailcopy_set_valid(core_str_t name) {
    if (name.len == 0u || name.len > TAILCOPY_SET_MOST || name.ptr == NULL) return false;
    for (size_t idx = 0; idx < name.len; idx++) {
        if (!tailcopy_is_set_byte((unsigned char)name.ptr[idx])) return false;
    }
    return true;
}

static bool tailcopy_ends_gen(core_str_t part) {
    size_t pos = part.len;
    size_t digits = 0;
    while (pos > 0u && tailcopy_is_digit((unsigned char)part.ptr[pos - 1u])) {
        pos--;
        digits++;
    }
    return digits >= 1u && digits <= NAME_GEN_DIGITS && pos > 0u && part.ptr[pos - 1u] == '~';
}

static bool tailcopy_bytes_print(core_str_t part) {
    for (size_t idx = 0; idx < part.len; idx++) {
        unsigned char byte = (unsigned char)part.ptr[idx];
        if (byte < NAME_LEAST_PRINT || byte == NAME_DEL) return false;
    }
    return true;
}

static bool tailcopy_part_valid(core_str_t part, bool is_folder) {
    if (part.len == 0u || tailcopy_part_dots(part)) return false;
    if (!tailcopy_bytes_print(part)) return false;
    return is_folder ? !tailcopy_ends_gen(part) : true;
}

bool tailcopy_path_valid(core_str_t path) {
    size_t begin = 0;
    if (path.len == 0u || path.ptr == NULL) return false;
    for (size_t idx = 0; idx <= path.len; idx++) {
        bool at_end = idx == path.len;
        if (!at_end && path.ptr[idx] != '/') continue;
        if (!tailcopy_part_valid((core_str_t){path.ptr + begin, idx - begin}, !at_end)) return false;
        begin = idx + 1u;
    }
    return true;
}

static uint32_t tailcopy_parse_machine(core_str_t text) {
    uint32_t val = 0;
    if (text.len == 0u || text.len > MACHINE_DIGITS || text.ptr[0] == '0') return 0;
    for (size_t idx = 0; idx < text.len; idx++) {
        unsigned char byte = (unsigned char)text.ptr[idx];
        if (!tailcopy_is_digit(byte)) return 0;
        val = val * CORE_DECIMAL_BASE + (byte - (unsigned char)'0');
    }
    return val >= 1u && val <= LISTFRAME_MACHINES ? val : 0;
}

static bool tailcopy_split_all(core_str_t name, core_str_t *set, core_str_t *mach, core_str_t *path) {
    core_str_t rest;
    if (name.len == 0u || name.len > TAILCOPY_NAME_MOST || name.ptr == NULL) return false;
    if (!core_str_split_once(name, core_str_from_cstr("/"), set, &rest)) return false;
    return core_str_split_once(rest, core_str_from_cstr("/"), mach, path);
}

bool tailcopy_name_valid(core_str_t name) {
    core_str_t set;
    core_str_t mach;
    core_str_t path;
    return tailcopy_split_all(name, &set, &mach, &path) && tailcopy_set_valid(set) &&
           tailcopy_parse_machine(mach) > 0u && tailcopy_path_valid(path);
}

uint32_t tailcopy_name_machine(core_str_t name) {
    core_str_t set;
    core_str_t mach;
    core_str_t path;
    return tailcopy_split_all(name, &set, &mach, &path) ? tailcopy_parse_machine(mach) : 0u;
}

bool tailcopy_name_from(core_str_t name, uint32_t machine) { return tailcopy_name_valid(name) && tailcopy_name_machine(name) == machine; }

bool tailcopy_name_split(core_str_t name, core_str_t *set, core_str_t *path) {
    core_str_t mach;
    return tailcopy_split_all(name, set, &mach, path) && tailcopy_set_valid(*set) &&
           tailcopy_parse_machine(mach) > 0u && tailcopy_path_valid(*path);
}

uint32_t tailcopy_set_find(const tailcopy *copy, core_str_t set_name) {
    for (uint32_t idx = 0; idx < copy->config.set_count; idx++) {
        if (core_str_eq(copy->sets[idx].name, set_name)) return idx;
    }
    return TAILCOPY_SETS;
}

static uint32_t tailcopy_put_u32(char *out, uint32_t val) {
    static const char digits[] = "0123456789";
    char rev[NAME_GEN_DIGITS];
    uint32_t len = 0;
    if (val == 0u) {
        out[0] = '0';
        return 1u;
    }
    while (val > 0u) {
        rev[len] = digits[val % CORE_DECIMAL_BASE];
        len++;
        val /= CORE_DECIMAL_BASE;
    }
    for (uint32_t idx = 0; idx < len; idx++) out[idx] = rev[len - 1u - idx];
    return len;
}

core_str_t tailcopy_name(const tailcopy *copy, char room[TAILCOPY_NAME_MOST], uint32_t set, core_str_t path) {
    core_str_t set_name;
    char mach_buf[NAME_GEN_DIGITS];
    uint32_t mach_len;
    size_t total;
    if (copy == NULL || room == NULL || set >= copy->config.set_count || !tailcopy_path_valid(path)) return (core_str_t){NULL, 0};
    set_name = copy->sets[set].name;
    mach_len = tailcopy_put_u32(mach_buf, copy->config.machine);
    total = set_name.len + 1u + mach_len + 1u + path.len;
    if (total > TAILCOPY_NAME_MOST) return (core_str_t){NULL, 0};
    memcpy(room, set_name.ptr, set_name.len);
    room[set_name.len] = '/';
    memcpy(room + set_name.len + 1u, mach_buf, mach_len);
    room[set_name.len + 1u + mach_len] = '/';
    memcpy(room + set_name.len + 1u + mach_len + 1u, path.ptr, path.len);
    return (core_str_t){room, total};
}

uint32_t tailcopy_format_gen(char out[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1], core_str_t name, uint32_t generation) {
    uint32_t len = 0;
    if (name.len == 0u || name.len > TAILCOPY_NAME_MOST || generation == 0u || !core_narrow_u32(name.len, &len)) return 0;
    memcpy(out, name.ptr, len);
    out[len] = '~';
    len++;
    len += tailcopy_put_u32(out + len, generation);
    out[len] = '\0';
    return len;
}

tailcopy_spot tailcopy_original_spot(const tailcopy *copy, const tailcopy_file *file) {
    return (tailcopy_spot){.path = {file->name + file->path_at, file->length - file->path_at}, .folder = copy->sets[file->set].folder};
}

tailcopy_spot tailcopy_copy_spot(const tailcopy *copy, char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1], core_str_t name, uint32_t generation) {
    uint32_t len = tailcopy_format_gen(room, name, generation);
    if (len == 0u) return (tailcopy_spot){.path = {NULL, 0}, .folder = -1};
    return (tailcopy_spot){.path = {room, len}, .folder = copy->config.copies};
}
