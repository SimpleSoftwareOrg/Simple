#include "apps/factory/disk_watch/disk_watch_cli.h"

#include <string.h>

enum {
    DW_CLI_MIN_WORDS = 5,
    DW_CLI_MAX_WORDS = 12,
    DW_CLI_CMD_IDX = 1,
    DW_CLI_SEC_IDX = 2,
    DW_CLI_LIST_IDX = 3,
    DW_CLI_ROOT_IDX = 4,
    DW_CLI_ITEM_MIN_LEN = 20,
    DW_CLI_HEX_AT = 2,
    DW_CLI_LIM_AT = 19,
    DW_CLI_GIB_SHIFT = 30
};

static bool dw_cli_is_digit(unsigned char byte) {
    return byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
}

static bool dw_cli_hex_digit(unsigned char byte, uint64_t *val) {
    if (dw_cli_is_digit(byte)) {
        *val = (uint64_t)(byte - (unsigned char)'0');
        return true;
    }
    if (byte >= (unsigned char)'a' && byte <= (unsigned char)'f') {
        *val = (uint64_t)(byte - (unsigned char)'a') + 10u;
        return true;
    }
    return false;
}

static bool dw_cli_parse_uint(const char *text, size_t len, uint64_t max_val, uint64_t *out) {
    uint64_t value = 0u;
    if (text == NULL || len == 0u || (len > 1u && text[0] == '0')) {
        return false;
    }
    for (size_t idx = 0u; idx < len; idx++) {
        unsigned char byte = (unsigned char)text[idx];
        if (!dw_cli_is_digit(byte)) {
            return false;
        }
        value = value * 10u + (uint64_t)(byte - (unsigned char)'0');
        if (value > max_val) {
            return false;
        }
    }
    *out = value;
    return true;
}

static bool dw_cli_parse_hex16(const char *text, uint64_t *out) {
    uint64_t value = 0u;
    uint64_t digit = 0u;
    for (size_t idx = 0u; idx < DISK_WATCH_HEX_LEN; idx++) {
        if (!dw_cli_hex_digit((unsigned char)text[idx], &digit)) {
            return false;
        }
        value = (value << 4u) | digit;
    }
    *out = value;
    return value != 0u;
}

static size_t dw_cli_find_sep(const char *text, char sep) {
    size_t idx = 0u;
    while (text[idx] != '\0' && text[idx] != sep) {
        idx++;
    }
    return idx;
}

static bool dw_cli_parse_root_num(char letter, uint8_t *root) {
    static const char digits[] = "01234567";
    for (uint8_t idx = 0u; idx < DISK_WATCH_ROOT_MAX; idx++) {
        if (letter == digits[idx]) {
            *root = idx;
            return true;
        }
    }
    return false;
}

static bool dw_cli_strip_now(const char *tail, size_t tail_len, size_t *lim_len, bool *urgent) {
    const void *dash = memchr(tail, '-', tail_len);
    if (dash == NULL) {
        *lim_len = tail_len;
        *urgent = false;
        return true;
    }
    size_t pos = (size_t)((const char *)dash - tail);
    if (tail_len - pos != 4u || memcmp(dash, "-now", 4u) != 0) {
        return false;
    }
    *lim_len = pos;
    *urgent = true;
    return true;
}

static bool dw_cli_parse_limit_part(const char *tail, size_t tail_len, uint32_t *limit_out, bool *urgent) {
    size_t lim_len = 0u;
    uint64_t limit = 0u;
    if (!dw_cli_strip_now(tail, tail_len, &lim_len, urgent)) {
        return false;
    }
    if (!dw_cli_parse_uint(tail, lim_len, DISK_WATCH_LIMIT_MAX, &limit) || limit < DISK_WATCH_LIMIT_MIN) {
        return false;
    }
    *limit_out = limit & UINT32_MAX;
    return true;
}

static bool dw_cli_parse_item(const char *text, size_t len, disk_watch_item_t *item) {
    if (len < DW_CLI_ITEM_MIN_LEN || text[1] != '-' || text[DW_CLI_LIM_AT - 1] != '-') {
        return false;
    }
    if (!dw_cli_parse_root_num(text[0], &item->root) || !dw_cli_parse_hex16(text + DW_CLI_HEX_AT, &item->number)) {
        return false;
    }
    return dw_cli_parse_limit_part(text + DW_CLI_LIM_AT, len - DW_CLI_LIM_AT, &item->limit_sec, &item->urgent);
}

static bool dw_cli_parse_item_step(const char *cursor, size_t len, disk_watch_args_t *args) {
    if (len == 0u || args->item_count >= DISK_WATCH_ITEM_MAX) {
        return false;
    }
    if (!dw_cli_parse_item(cursor, len, &args->items[args->item_count])) {
        return false;
    }
    args->item_count++;
    return true;
}

static bool dw_cli_parse_list(const char *word, disk_watch_args_t *args) {
    const char *cursor = word;
    if (word == NULL || word[0] == '\0') {
        return false;
    }
    if (strcmp(word, "none") == 0) {
        return true;
    }
    for (;;) {
        size_t len = dw_cli_find_sep(cursor, '.');
        if (!dw_cli_parse_item_step(cursor, len, args)) {
            return false;
        }
        if (cursor[len] == '\0') {
            return true;
        }
        cursor += len + 1u;
    }
}

static bool dw_cli_segment_ok(const char *seg, size_t len) {
    if (len == 0u) {
        return false;
    }
    if (len == 1u && seg[0] == '.') {
        return false;
    }
    if (len == 2u && seg[0] == '.' && seg[1] == '.') {
        return false;
    }
    return true;
}

static bool dw_cli_path_ok(const char *path, size_t len) {
    size_t start = 1u;
    if (len == 0u || len > DISK_WATCH_PATH_MAX || path[0] != '/') {
        return false;
    }
    if (len == 1u) {
        return true;
    }
    for (size_t idx = 1u; idx <= len; idx++) {
        if (idx == len || path[idx] == '/') {
            if (!dw_cli_segment_ok(path + start, idx - start)) {
                return false;
            }
            start = idx + 1u;
        }
    }
    return true;
}

static bool dw_cli_add_hidden(disk_watch_args_t *args, uint8_t root_idx, const char *name, size_t len) {
    disk_watch_hidden_t *slot = NULL;
    if (len == 0u || len > DISK_WATCH_NAME_MAX || memchr(name, '/', len) != NULL) {
        return false;
    }
    if (args->hidden_count >= DISK_WATCH_HIDDEN_MAX) {
        return false;
    }
    slot = &args->hidden[args->hidden_count];
    args->hidden_count++;
    slot->root = root_idx;
    slot->name_len = len & UINT8_MAX;
    memcpy(slot->name, name, len);
    slot->name[len] = '\0';
    return true;
}

static bool dw_cli_names_folder(char mark) {
    return mark == '-' || mark == '!';
}

static bool dw_cli_apply_opt(disk_watch_args_t *args, uint8_t root_idx, const char *opt, size_t len) {
    disk_watch_root_t *root = &args->roots[root_idx];
    if (len == 5u && memcmp(opt, "mount", 5u) == 0) {
        if (root->mount_only) {
            return false;
        }
        root->mount_only = true;
        return true;
    }
    if (!dw_cli_names_folder(opt[0]) || !dw_cli_add_hidden(args, root_idx, opt + 1u, len - 1u)) {
        return false;
    }
    args->hidden[args->hidden_count - 1u].left_out = opt[0] == '!';
    return true;
}

static bool dw_cli_parse_opts(const char *cursor, uint8_t root_idx, disk_watch_args_t *args) {
    bool seen_hide = false;
    while (*cursor == ':') {
        cursor++;
        size_t len = dw_cli_find_sep(cursor, ':');
        bool is_mount = len == 5u && memcmp(cursor, "mount", 5u) == 0;
        if (len == 0u || (is_mount && seen_hide)) {
            return false;
        }
        if (!dw_cli_apply_opt(args, root_idx, cursor, len)) {
            return false;
        }
        seen_hide = seen_hide || dw_cli_names_folder(cursor[0]);
        cursor += len;
    }
    return *cursor == '\0';
}

static bool dw_cli_parse_depth(const char *text, size_t len, uint8_t *depth) {
    if (len != 1u) {
        return false;
    }
    if (text[0] == '0') {
        *depth = 0u;
        return true;
    }
    if (text[0] == '1') {
        *depth = 1u;
        return true;
    }
    return false;
}

static bool dw_cli_store_root(disk_watch_root_t *root, const char *path, size_t path_len, uint64_t floor_gb) {
    memcpy(root->path, path, path_len);
    root->path[path_len] = '\0';
    root->path_len = path_len & UINT8_MAX;
    root->floor_bytes = floor_gb << DW_CLI_GIB_SHIFT;
    return true;
}

static bool dw_cli_parse_root_head(const char *word, uint64_t *floor_gb, const char **depth_at, size_t *path_len) {
    *path_len = dw_cli_find_sep(word, ':');
    if (!dw_cli_path_ok(word, *path_len) || word[*path_len] != ':') {
        return false;
    }
    const char *cursor = word + *path_len + 1u;
    size_t floor_len = dw_cli_find_sep(cursor, ':');
    if (!dw_cli_parse_uint(cursor, floor_len, DISK_WATCH_FLOOR_MAX, floor_gb) || cursor[floor_len] != ':') {
        return false;
    }
    *depth_at = cursor + floor_len + 1u;
    return true;
}

static bool dw_cli_parse_root(const char *word, uint8_t root_idx, disk_watch_args_t *args) {
    uint64_t floor_gb = 0u;
    size_t path_len = 0u;
    const char *depth_at = NULL;
    disk_watch_root_t *root = &args->roots[root_idx];
    if (word == NULL || !dw_cli_parse_root_head(word, &floor_gb, &depth_at, &path_len)) {
        return false;
    }
    size_t depth_len = dw_cli_find_sep(depth_at, ':');
    return dw_cli_parse_depth(depth_at, depth_len, &root->depth) &&
           dw_cli_store_root(root, word, path_len, floor_gb) &&
           dw_cli_parse_opts(depth_at + depth_len, root_idx, args);
}

static bool dw_cli_items_fit_roots(const disk_watch_args_t *args) {
    for (uint32_t idx = 0u; idx < args->item_count; idx++) {
        if ((uint32_t)args->items[idx].root >= args->root_count) {
            return false;
        }
    }
    return true;
}

const char *disk_watch_usage_line(void) {
    return "usage: factory-disk watch SECONDS LIST ROOT... (item: ROOT-NUMBER-LIMIT[-now]; non-now holds at avg60 >= 10)\n";
}

static bool dw_cli_parse_roots(int32_t count, char *const *words, disk_watch_args_t *args) {
    args->root_count = (uint32_t)(count - DW_CLI_ROOT_IDX);
    for (uint8_t idx = 0u; (uint32_t)idx < args->root_count; idx++) {
        if (!dw_cli_parse_root(words[DW_CLI_ROOT_IDX + (int32_t)idx], idx, args)) {
            return false;
        }
    }
    return dw_cli_items_fit_roots(args);
}

bool disk_watch_cli_parse(int32_t count, char *const *words, disk_watch_args_t *args) {
    uint64_t seconds = 0u;
    if (args == NULL || words == NULL || count < DW_CLI_MIN_WORDS || count > DW_CLI_MAX_WORDS) {
        return false;
    }
    if (words[DW_CLI_CMD_IDX] == NULL || strcmp(words[DW_CLI_CMD_IDX], "watch") != 0 || words[DW_CLI_SEC_IDX] == NULL) {
        return false;
    }
    memset(args, 0, sizeof *args);
    if (!dw_cli_parse_uint(words[DW_CLI_SEC_IDX], strlen(words[DW_CLI_SEC_IDX]), DISK_WATCH_SEC_MAX, &seconds)) {
        return false;
    }
    if (!dw_cli_parse_list(words[DW_CLI_LIST_IDX], args)) {
        return false;
    }
    args->seconds = seconds & UINT32_MAX;
    return dw_cli_parse_roots(count, words, args);
}

static uint64_t dw_cli_fnv_bytes(uint64_t hash, const char *data, size_t len) {
    uint64_t factor = 1099511628211ULL;
    for (size_t idx = 0u; idx < len; idx++) {
        hash ^= (uint64_t)(unsigned char)data[idx];
        hash *= factor;
    }
    return hash;
}

uint64_t disk_watch_fnv1a(const char *path, size_t path_len, const char *name, size_t name_len) {
    uint64_t hash = 14695981039346656037ULL;
    char slash = '/';
    if (path != NULL && path_len > 0u) {
        hash = dw_cli_fnv_bytes(hash, path, path_len);
    }
    hash = dw_cli_fnv_bytes(hash, &slash, 1u);
    if (name != NULL && name_len > 0u) {
        hash = dw_cli_fnv_bytes(hash, name, name_len);
    }
    return hash == 0u ? 1u : hash;
}

static bool dw_cli_is_named(const disk_watch_hidden_t *slot, uint8_t root_idx, const char *name, size_t name_len) {
    return slot->root == root_idx && (size_t)slot->name_len == name_len && memcmp(slot->name, name, name_len) == 0;
}

bool disk_watch_is_hidden(const disk_watch_args_t *args, uint8_t root_idx, const char *name, size_t name_len) {
    if (args == NULL || name == NULL) {
        return false;
    }
    for (uint32_t idx = 0u; idx < args->hidden_count; idx++) {
        if (!args->hidden[idx].left_out && dw_cli_is_named(&args->hidden[idx], root_idx, name, name_len)) {
            return true;
        }
    }
    return false;
}

bool disk_watch_is_left_out(const disk_watch_args_t *args, uint8_t root_idx, const char *name, size_t name_len) {
    if (args == NULL || name == NULL) {
        return false;
    }
    for (uint32_t idx = 0u; idx < args->hidden_count; idx++) {
        if (args->hidden[idx].left_out && dw_cli_is_named(&args->hidden[idx], root_idx, name, name_len)) {
            return true;
        }
    }
    return false;
}
