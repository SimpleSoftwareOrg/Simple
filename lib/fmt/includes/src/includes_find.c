#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/includes/includes.h"

static bool drop_part(includes_path *path) {
    if (path->length == 0) return false;
    while (path->length != 0 && path->bytes[path->length - 1u] != '/') path->length--;
    if (path->length != 0) path->length--;
    return true;
}

static bool put_part(includes_path *path, core_str_t part) {
    size_t slash = path->length != 0 ? 1u : 0u;
    if (part.len == 0 || core_str_eq(part, core_str_from_cstr("."))) return true;
    if (core_str_eq(part, core_str_from_cstr(".."))) return drop_part(path);
    if (part.len > INCLUDES_PATH_BYTES - 1u || slash + part.len > INCLUDES_PATH_BYTES - 1u - path->length) return false;
    if (slash != 0) path->bytes[path->length] = '/';
    memcpy(path->bytes + path->length + slash, part.ptr, part.len);
    path->length += slash + part.len;
    return true;
}

static bool put_parts(includes_path *path, core_str_t parts) {
    bool more = true;
    while (more) {
        core_str_t part;
        more = core_str_split_once(parts, core_str_from_cstr("/"), &part, &parts);
        if (!put_part(path, part)) return false;
    }
    return true;
}

static bool join(includes_path *path, core_str_t base, core_str_t name) {
    path->length = 0;
    if (core_str_starts_with(name, core_str_from_cstr("/"))) return false;
    if (!put_parts(path, base) || !put_parts(path, name)) return false;
    path->bytes[path->length] = '\0';
    return path->length != 0;
}

static bool found_in(const includes_port *port, core_str_t base, core_str_t name, includes_path *path) {
    return join(path, base, name) && port->has(port->context, (core_str_t){path->bytes, path->length});
}

bool includes_find(const includes_port *port, core_str_t folder, const includes_row *row, includes_path *path) {
    if (row->kind == INCLUDES_QUOTED && found_in(port, folder, row->name, path)) return true;
    for (uint32_t index = 0; index < port->root_count; index++) {
        if (found_in(port, port->roots[index], row->name, path)) return true;
    }
    return false;
}
