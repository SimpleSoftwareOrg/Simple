#include <string.h>

#include "lib/drv/rootload/src/rootload_internal.h"

enum { NAME_ROOM = 256 };

static bool is_kept(const struct stat *found, rootload_way *way) {
    if (!S_ISDIR(found->st_mode) || (found->st_mode & ROOTLOAD_OTHERS_WRITE) != 0) return false;
    if (found->st_uid == 0) return true;
    if (way->user == 0) return false;
    if (way->owner == 0) way->owner = found->st_uid;
    return found->st_uid == way->owner && found->st_uid != way->user;
}

bool rootload_way_takes(rootload_way *way, const struct stat *found, bool last) {
    if (!is_kept(found, way)) return false;
    return !last || way->owner == found->st_uid;
}

static core_str_t next_name(core_str_t *rest) {
    size_t start = 0;
    size_t end;
    while (start < rest->len && rest->ptr[start] == '/') start++;
    end = start;
    while (end < rest->len && rest->ptr[end] != '/') end++;
    core_str_t name = {rest->ptr + start, end - start};
    *rest = (core_str_t){rest->ptr + end, rest->len - end};
    while (rest->len > 0 && rest->ptr[0] == '/') *rest = (core_str_t){rest->ptr + 1, rest->len - 1u};
    return name;
}

static int32_t step(int32_t folder, core_str_t name) {
    char text[NAME_ROOM];
    if (name.len >= sizeof text) return -1;
    memcpy(text, name.ptr, name.len);
    text[name.len] = '\0';
    return pdl_step(folder, text);
}

static bool is_taken(int32_t folder, rootload_way *way, bool last) {
    struct stat found;
    return folder >= 0 && fstat(folder, &found) == 0 && rootload_way_takes(way, &found, last);
}

int32_t rootload_walk(int32_t start, core_str_t path, rootload_way *way) {
    core_str_t rest = path;
    int32_t folder = start;
    bool taken = is_taken(folder, way, rest.len == 0);
    way->judged = 0;
    while (taken && rest.len > 0) {
        core_str_t name = next_name(&rest);
        int32_t next = step(folder, name);
        way->judged = (size_t)(name.ptr - path.ptr) + name.len;
        rootload_shut(folder);
        folder = next;
        taken = is_taken(folder, way, rest.len == 0);
    }
    if (taken) return folder;
    rootload_shut(folder);
    return -1;
}
