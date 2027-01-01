#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/drv/pageserve/src/pageserve_internal.h"
#include "lib/fmt/sha256/sha256.h"

enum { PAGESERVE_FILE_NAME_BYTES = 48, PAGESERVE_TYPE_BYTES = 64 };

static const char PAGESERVE_ALONE_WISH[] = "<meta http-equiv=\"Cross-Origin-Embedder-Policy\" content=\"require-corp\">";

static bool pageserve_name_sign(unsigned char code) {
    return (code >= 'a' && code <= 'z') || (code >= '0' && code <= '9') || code == '.' || code == '_' || code == '-';
}

static bool pageserve_name_sound(const char *name) {
    core_str_t text = core_str_from_cstr(name);
    if (name == NULL || text.len == 0 || text.len > PAGESERVE_FILE_NAME_BYTES) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!pageserve_name_sign((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static bool pageserve_type_sound(const char *type) {
    core_str_t text = core_str_from_cstr(type);
    if (type == NULL || text.len == 0 || text.len > PAGESERVE_TYPE_BYTES) return false;
    for (size_t index = 0; index < text.len; index++) {
        const unsigned char code = (unsigned char)text.ptr[index];
        if (code < ' ' || code > '~') return false;
    }
    return true;
}

static bool pageserve_name_new(const pageserve_config *config, size_t place) {
    core_str_t name = core_str_from_cstr(config->files[place].name);
    for (size_t index = 0; index < place; index++) {
        if (core_str_eq(core_str_from_cstr(config->files[index].name), name)) return false;
    }
    return true;
}

static bool pageserve_file_sound(const pageserve_file *file) {
    if (file->bytes == NULL || file->len == 0) return false;
    return pageserve_name_sound(file->name) && pageserve_type_sound(file->type);
}

bool pageserve_files_sound(const pageserve_config *config) {
    if (config->files == NULL || config->file_count == 0 || config->file_count > PAGESERVE_FILES) return false;
    for (size_t index = 0; index < config->file_count; index++) {
        if (!pageserve_file_sound(&config->files[index]) || !pageserve_name_new(config, index)) return false;
    }
    return config->files_mark != NULL && core_str_from_cstr(config->files_mark).len == PAGESERVE_MARK_SIGNS;
}

static bool pageserve_mark_make(pageserve *driver) {
    uint8_t digests[(PAGESERVE_FILES + 1) * SHA256_BYTES];
    uint8_t whole[SHA256_BYTES];
    const pageserve_config *config = &driver->config;
    for (size_t index = 0; index < config->file_count; index++) {
        if (!sha256_of(config->files[index].bytes, config->files[index].len, digests + index * SHA256_BYTES)) return false;
    }
    if (!sha256_of(PAGESERVE_ALONE_WISH, sizeof PAGESERVE_ALONE_WISH - 1u, digests + config->file_count * SHA256_BYTES)) return false;
    if (!sha256_of(digests, (config->file_count + driver->alone) * SHA256_BYTES, whole)) return false;
    core_hex_write(driver->mark, whole, sizeof driver->mark / CORE_HEX_SIGNS_OF_BYTE);
    return true;
}

bool pageserve_shell_write(pageserve *driver) {
    core_str_t place = core_str_from_cstr(driver->config.files_mark);
    core_str_t left = {.ptr = driver->shell, .len = driver->config.shell.len};
    if (left.len > sizeof driver->shell) return false;
    memcpy(driver->shell, driver->config.shell.bytes, left.len);
    driver->alone = core_str_find(left, core_str_from_cstr(PAGESERVE_ALONE_WISH)) != CORE_NPOS;
    driver->shell_len = left.len;
    size_t found = core_str_find(left, place);
    if (found == CORE_NPOS || !pageserve_mark_make(driver)) return false;
    while (found != CORE_NPOS) {
        size_t start = driver->shell_len - left.len + found;
        memcpy(driver->shell + start, driver->mark, sizeof driver->mark);
        left = (core_str_t){.ptr = left.ptr + found + place.len, .len = left.len - found - place.len};
        found = core_str_find(left, place);
    }
    return true;
}

static bool pageserve_mark_sign(unsigned char code) {
    return (code >= '0' && code <= '9') || (code >= 'a' && code <= 'f');
}

static bool pageserve_mark_sound(webhead_bytes rest) {
    if (rest.len <= PAGESERVE_MARK_SIGNS + 1u || rest.bytes[PAGESERVE_MARK_SIGNS] != '/') return false;
    for (size_t index = 0; index < PAGESERVE_MARK_SIGNS; index++) {
        if (!pageserve_mark_sign(rest.bytes[index])) return false;
    }
    return true;
}

pageserve_place pageserve_file_place(const pageserve *driver, webhead_bytes rest) {
    pageserve_place none = {.route = PAGESERVE_ROUTE_NONE, .kept = false, .file = NULL};
    webhead_bytes name;
    if (!pageserve_mark_sound(rest)) return none;
    name = (webhead_bytes){.bytes = rest.bytes + PAGESERVE_MARK_SIGNS + 1u, .len = rest.len - PAGESERVE_MARK_SIGNS - 1u};
    for (size_t index = 0; index < driver->config.file_count; index++) {
        const pageserve_file *file = &driver->config.files[index];
        if (!webhead_equal(name, core_str_from_cstr(file->name))) continue;
        return (pageserve_place){.route = PAGESERVE_ROUTE_FILE, .file = file,
                                 .kept = memcmp(rest.bytes, driver->mark, sizeof driver->mark) == 0};
    }
    return none;
}
