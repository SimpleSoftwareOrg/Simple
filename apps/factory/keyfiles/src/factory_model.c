#include "apps/factory/keyfiles/factory_model.h"

#include <stdbool.h>
#include <string.h>

enum { FACTORY_MODEL_HEX_WIDTH = 2, FACTORY_MODEL_NIBBLE_BITS = 4, FACTORY_MODEL_NIBBLE_MASK = 15 };

static const char factory_model_digits[] = "0123456789abcdef";
static const char *const factory_model_texts[] = {
    "",
    "",
    "FACTORY_MODEL_KEY_FILE must be an absolute path of printable bytes without : or ,\n",
    "cannot read the model key file: it must be a regular file the factory can open\n",
    "the model key file must have mode 0600 or narrower\n",
    "the model key file must hold 8 to 4096 printable bytes and at most one line feed\n",
};

static void model_wipe(char *bytes, size_t len) {
    volatile char *each = bytes;
    for (size_t index = 0; index < len; index++) each[index] = 0;
}

static bool printable(char byte) {
    unsigned char each = (unsigned char)byte;
    return each >= FACTORY_MODEL_FIRST_BYTE && each <= FACTORY_MODEL_LAST_BYTE;
}

static bool path_byte(char byte) {
    return printable(byte) && byte != ':' && byte != ',';
}

factory_model_rc factory_model_path(core_str_t value, char *path) {
    path[0] = 0;
    if (value.ptr == NULL || value.len == 0u) return FACTORY_MODEL_NONE;
    if (value.len >= FACTORY_MODEL_PATH_MAX || value.ptr[0] != '/') return FACTORY_MODEL_BAD_PATH;
    for (size_t index = 0; index < value.len; index++) {
        if (!path_byte(value.ptr[index])) return FACTORY_MODEL_BAD_PATH;
    }
    memcpy(path, value.ptr, value.len);
    path[value.len] = 0;
    return FACTORY_MODEL_OK;
}

static bool mode_narrow(int64_t mode) {
    uint64_t extra = (uint64_t)mode & FACTORY_MODEL_MODE_BITS & ~(uint64_t)FACTORY_MODEL_MODE_ALLOWED;
    return extra == 0u;
}

static factory_model_rc model_fill(const factory_model_port *port, int64_t descriptor, char *key, size_t *len) {
    size_t used = 0;
    for (uint32_t round = 0; round < FACTORY_MODEL_READ_MAX && used < FACTORY_MODEL_READ_MAX; round++) {
        int64_t got = port->sys->read(port->ctx, descriptor, key + used, FACTORY_MODEL_READ_MAX - used);
        if (got < 0 || (uint64_t)got > FACTORY_MODEL_READ_MAX - used) return FACTORY_MODEL_UNREADABLE;
        if (got == 0) break;
        used += (size_t)got;
    }
    if (used == FACTORY_MODEL_READ_MAX) return FACTORY_MODEL_BAD_KEY;
    if (used > 0u && key[used - 1u] == '\n') used--;
    *len = used;
    return FACTORY_MODEL_OK;
}

static factory_model_rc model_read(const factory_model_port *port, const char *path, char *key, size_t *len) {
    factory_model_rc result = FACTORY_MODEL_UNREADABLE;
    int64_t descriptor;
    int64_t mode;
    if (port == NULL || port->sys == NULL) return FACTORY_MODEL_UNREADABLE;
    descriptor = port->sys->open_read(port->ctx, path);
    if (descriptor < 0) return FACTORY_MODEL_UNREADABLE;
    mode = port->sys->mode_of(port->ctx, descriptor);
    if (mode >= 0) result = mode_narrow(mode) ? model_fill(port, descriptor, key, len) : FACTORY_MODEL_WIDE;
    port->sys->close(port->ctx, descriptor);
    return result;
}

static bool model_sound(const char *key, size_t len) {
    if (len < FACTORY_MODEL_KEY_MIN || len > FACTORY_MODEL_KEY_MAX) return false;
    for (size_t index = 0; index < len; index++) {
        if (!printable(key[index])) return false;
    }
    return true;
}

static factory_model_rc model_add(cred_index *echo, const char *key, size_t len, char *hex) {
    if (!model_sound(key, len)) return FACTORY_MODEL_BAD_KEY;
    cred_index_add(echo, (core_str_t){key, len});
    for (size_t index = 0; index < len; index++) {
        unsigned char each = (unsigned char)key[index];
        hex[FACTORY_MODEL_HEX_WIDTH * index] = factory_model_digits[each >> FACTORY_MODEL_NIBBLE_BITS];
        hex[FACTORY_MODEL_HEX_WIDTH * index + 1u] = factory_model_digits[each & FACTORY_MODEL_NIBBLE_MASK];
    }
    cred_index_add(echo, (core_str_t){hex, FACTORY_MODEL_HEX_WIDTH * len});
    model_wipe(hex, FACTORY_MODEL_HEX_MAX);
    return FACTORY_MODEL_OK;
}

factory_model_rc factory_model_index(const factory_model_port *port, const char *path, cred_index *echo,
                                     factory_model_scratch *scratch) {
    size_t len = 0;
    factory_model_rc result = FACTORY_MODEL_UNREADABLE;
    cred_index_wipe(echo);
    if (path == NULL || path[0] == 0) {
        cred_index_seal(echo);
        return FACTORY_MODEL_NONE;
    }
    if (scratch != NULL) result = model_read(port, path, scratch->key, &len);
    if (result == FACTORY_MODEL_OK) result = model_add(echo, scratch->key, len, scratch->hex);
    if (scratch != NULL) model_wipe(scratch->key, sizeof scratch->key);
    if (result == FACTORY_MODEL_OK) cred_index_seal(echo);
    if (result != FACTORY_MODEL_OK) cred_index_wipe(echo);
    return result;
}

factory_model_rc factory_model_check(const factory_model_port *port, const char *path, factory_model_scratch *scratch) {
    size_t len = 0;
    factory_model_rc result;
    if (path == NULL || path[0] == 0) return FACTORY_MODEL_NONE;
    if (scratch == NULL) return FACTORY_MODEL_UNREADABLE;
    result = model_read(port, path, scratch->key, &len);
    if (result == FACTORY_MODEL_OK && !model_sound(scratch->key, len)) result = FACTORY_MODEL_BAD_KEY;
    model_wipe(scratch->key, sizeof scratch->key);
    return result;
}

factory_model_rc factory_model_login(const factory_model_port *port, const char *path) {
    int64_t descriptor;
    int64_t mode;
    if (path == NULL || path[0] == 0) return FACTORY_MODEL_NONE;
    if (port == NULL || port->sys == NULL) return FACTORY_MODEL_UNREADABLE;
    descriptor = port->sys->open_read(port->ctx, path);
    if (descriptor < 0) return FACTORY_MODEL_UNREADABLE;
    mode = port->sys->mode_of(port->ctx, descriptor);
    port->sys->close(port->ctx, descriptor);
    if (mode < 0) return FACTORY_MODEL_UNREADABLE;
    return mode_narrow(mode) ? FACTORY_MODEL_OK : FACTORY_MODEL_WIDE;
}

const char *factory_model_text(factory_model_rc result) {
    if ((size_t)result >= sizeof factory_model_texts / sizeof factory_model_texts[0]) return "";
    return factory_model_texts[result];
}
