#include <string.h>

#include "lib/ds/treerows/treerows.h"
#include "lib/mod/worktree/catalog/worktree_read.h"

static ev_bytes cut(ev_bytes *rest, uint32_t bytes) {
    ev_bytes part = {.bytes = rest->bytes, .len = bytes};
    rest->bytes += bytes;
    rest->len -= bytes;
    return part;
}

static bool cut_parts(const ev_entry *entry, const unsigned char *payload, ev_bytes tail, worktree_texts *texts) {
    uint32_t count = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        uint16_t bytes = 0;
        if (entry->fields[index].role != EV_TAIL_PART) continue;
        memcpy(&bytes, payload + entry->fields[index].offset, sizeof bytes);
        if (count == WORKTREE_PARTS_MOST || bytes > tail.len) return false;
        texts->parts[count] = cut(&tail, bytes);
        count++;
    }
    return tail.len == 0;
}

bool worktree_texts_read(const ev_entry *entry, const unsigned char *payload, uint32_t bytes, worktree_texts *texts) {
    ev_bytes tail = {0};
    memset(texts, 0, sizeof *texts);
    if (bytes < entry->fixed_bytes || bytes > entry->fixed_bytes + entry->tail_max_bytes) return false;
    tail.bytes = payload + entry->fixed_bytes;
    tail.len = bytes - entry->fixed_bytes;
    if (cut_parts(entry, payload, tail, texts)) return true;
    memset(texts, 0, sizeof *texts);
    return false;
}

bool worktree_path_holds(ev_bytes path) {
    return treerows_path_ok((core_str_t){(const char *)path.bytes, path.len});
}

bool worktree_path_next(ev_bytes *list, ev_bytes *path) {
    ev_bytes rest = *list;
    uint32_t length = 0;
    *path = (ev_bytes){0};
    while (length < list->len && list->bytes[length] != 0) length++;
    if (length == list->len) return false;
    *path = cut(&rest, length);
    cut(&rest, 1);
    *list = rest;
    return true;
}

bool worktree_paths_hold(ev_bytes list, uint32_t count) {
    ev_bytes path;
    uint32_t found = 0;
    while (worktree_path_next(&list, &path)) {
        if (!worktree_path_holds(path)) return false;
        found++;
    }
    return list.len == 0 && found == count;
}
