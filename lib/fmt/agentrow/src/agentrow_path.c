#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/fmt/agentrow/src/agentrow_inner.h"

void agentrow_path_begin(agentrow_scan *scan) {
    scan->depth = 0;
    scan->open = 0;
    scan->path_len = 0;
    scan->named = true;
}

static bool agentrow_key_plain(const jpull_tok_t *key) {
    return key->text.len > 0u && memchr(key->text.ptr, '.', key->text.len) == NULL;
}

void agentrow_path_key(agentrow_scan *scan, const jpull_tok_t *key) {
    size_t used;
    if (scan->depth != scan->open) {
        return;
    }
    used = scan->level_end[scan->open - 1u];
    scan->named = agentrow_key_plain(key) && key->text.len < AGENTROW_PATH_MAX - used;
    if (!scan->named) {
        return;
    }
    if (used > 0u) {
        scan->path[used] = '.';
        used++;
    }
    memcpy(scan->path + used, key->text.ptr, key->text.len);
    scan->path_len = used + key->text.len;
}

void agentrow_path_open(agentrow_scan *scan, bool object) {
    if (object && agentrow_path_seen(scan) && scan->open < AGENTROW_LEVELS) {
        scan->level_end[scan->open] = scan->path_len;
        scan->open++;
    }
    scan->depth++;
}

void agentrow_path_close(agentrow_scan *scan) {
    scan->depth--;
    if (scan->open > scan->depth) {
        scan->open = scan->depth;
    }
}

bool agentrow_path_seen(const agentrow_scan *scan) {
    return scan->named && scan->depth == scan->open;
}
