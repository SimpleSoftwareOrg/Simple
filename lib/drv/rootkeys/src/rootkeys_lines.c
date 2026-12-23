#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/fmt/keyset/keyset.h"

enum { ROOT_KEYS_PORT_DIGITS = 5, ROOT_KEYS_FIRST_BYTE = 0x20, ROOT_KEYS_DELETE_BYTE = 0x7F };

enum { ROOT_KEYS_PATH_BYTES = 5, ROOT_KEYS_ORIGIN_MAX = KEYSERVE_ADDRESS_BYTES - ROOT_KEYS_PATH_BYTES };

static const char NO_ISSUER[] = "it needs a sign-in with ACCESS_ISSUER";
static const char NO_DIR[] = "the credentials file lacks KEYS_DIR";
static const char NO_PORT[] = "the credentials file lacks KEYS_PORT";
static const char NO_ORIGIN[] = "the credentials file lacks KEYS_ORIGIN";
static const char NO_AUDIENCE[] = "the credentials file lacks KEYS_AUDIENCE";
static const char BAD_DIR[] = "KEYS_DIR must be an absolute path without . and .. and outside --dir, which must be such a path too";
static const char BAD_PORT[] = "KEYS_PORT must be 1 to 65535 and differ from the other ports of this server";
static const char BAD_ORIGIN[] = "KEYS_ORIGIN must be https:// followed by a host name";
static const char BAD_AUDIENCE[] = "KEYS_AUDIENCE must be 1 to 128 printable ASCII characters";
static const char SAME_AUDIENCE[] = "KEYS_AUDIENCE must differ from ACCESS_AUDIENCE";

static core_str_t root_keys_part(core_str_t *path) {
    core_str_t part;
    size_t end = 0;
    while (path->len > 0 && path->ptr[0] == '/') {
        path->ptr++;
        path->len--;
    }
    while (end < path->len && path->ptr[end] != '/') end++;
    part = (core_str_t){path->ptr, end};
    path->ptr += end;
    path->len -= end;
    return part;
}

static bool root_keys_bytes_plain(core_str_t path) {
    for (size_t index = 0; index < path.len; index++) {
        unsigned char byte = (unsigned char)path.ptr[index];
        if (byte < ROOT_KEYS_FIRST_BYTE || byte == ROOT_KEYS_DELETE_BYTE) return false;
    }
    return true;
}

static bool root_keys_path_plain(core_str_t path) {
    core_str_t part;
    if (path.ptr == NULL || path.len == 0 || path.len > ROOT_WORD_MAX || path.ptr[0] != '/') return false;
    if (!root_keys_bytes_plain(path)) return false;
    part = root_keys_part(&path);
    while (part.len > 0) {
        if (core_str_eq(part, core_str_from_cstr(".")) || core_str_eq(part, core_str_from_cstr(".."))) return false;
        part = root_keys_part(&path);
    }
    return true;
}

bool root_keys_dir_apart(core_str_t dir, core_str_t data_dir) {
    core_str_t wanted;
    if (!root_keys_path_plain(dir) || !root_keys_path_plain(data_dir)) return false;
    wanted = root_keys_part(&data_dir);
    while (wanted.len > 0) {
        if (!core_str_eq(root_keys_part(&dir), wanted)) return true;
        wanted = root_keys_part(&data_dir);
    }
    return false;
}

static bool root_keys_port_of(core_str_t text, uint16_t *port) {
    uint64_t value = 0;
    if (text.len == 0 || text.len > ROOT_KEYS_PORT_DIGITS || text.ptr[0] == '0') return false;
    if (!core_parse_u64(text, &value) || value > UINT16_MAX) return false;
    *port = value & UINT16_MAX;
    return true;
}

static bool root_keys_port_free(uint16_t port, const root_keys_around *around) {
    for (uint32_t index = 0; index < ROOT_KEYS_OTHER_PORTS; index++) {
        if (around->ports[index] == port) return false;
    }
    return true;
}

static const char *root_keys_missing(const root_keys_lines *lines) {
    if (lines->dir.ptr == NULL) return NO_DIR;
    if (lines->port.ptr == NULL) return NO_PORT;
    if (lines->origin.ptr == NULL) return NO_ORIGIN;
    return lines->audience.ptr == NULL ? NO_AUDIENCE : NULL;
}

static const char *root_keys_site_problem(const root_keys_lines *lines, const root_keys_around *around) {
    core_str_t host = {NULL, 0};
    edgetoken_config_t token = {around->issuer, lines->audience};
    if (lines->origin.len > ROOT_KEYS_ORIGIN_MAX) return BAD_ORIGIN;
    if (!keyset_issuer_host(lines->origin, &host)) return BAD_ORIGIN;
    if (around->issuer.len == 0) return NO_ISSUER;
    if (lines->audience.len > EDGETOKEN_AUDIENCE_MAX || !edgetoken_config_ok(&token)) return BAD_AUDIENCE;
    return core_str_eq(lines->audience, around->audience) ? SAME_AUDIENCE : NULL;
}

root_keys_verdict root_keys_judge(const root_keys_lines *lines, const root_keys_around *around) {
    root_keys_verdict verdict = {.problem = root_keys_missing(lines)};
    bool port_good;
    verdict.dir_usable = around->data_dir != NULL && root_keys_dir_apart(lines->dir, core_str_from_cstr(around->data_dir));
    port_good = root_keys_port_of(lines->port, &verdict.port) && root_keys_port_free(verdict.port, around);
    if (verdict.problem == NULL && !verdict.dir_usable) verdict.problem = BAD_DIR;
    if (verdict.problem == NULL && !port_good) verdict.problem = BAD_PORT;
    if (verdict.problem == NULL) verdict.problem = root_keys_site_problem(lines, around);
    return verdict;
}
