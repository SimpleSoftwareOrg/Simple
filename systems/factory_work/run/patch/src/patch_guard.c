#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/patch/patch.h"

enum { GUARD_WAYS = 5, GUARD_FIELDS_BEFORE_PATH = 3 };

typedef struct guard_text {
    const char *ptr;
    size_t len;
} guard_text;

const char patch_guard_list_path[] = "tools/guard/files.tsv";

static const char *const guard_ways[GUARD_WAYS] = {"lines_open", "lines_shut", "numbers_max", "numbers_min", "toml_lists"};
static const char *const guard_words[] = {[PATCH_GUARD_NOBODY] = "", [PATCH_GUARD_READERS] = "readers ", [PATCH_GUARD_OWNER] = "owner "};

static bool next_line(guard_text *rest, guard_text *line) {
    const char *end = rest->len == 0u ? NULL : memchr(rest->ptr, '\n', rest->len);
    if (rest->len == 0u) return false;
    line->ptr = rest->ptr;
    line->len = end == NULL ? rest->len : (size_t)(end - rest->ptr);
    rest->len -= line->len + (end == NULL ? 0u : 1u);
    rest->ptr = end == NULL ? line->ptr + line->len : end + 1;
    return true;
}

static guard_text upto(guard_text text, char mark) {
    const char *end = text.len == 0u ? NULL : memchr(text.ptr, mark, text.len);
    if (end != NULL) text.len = (size_t)(end - text.ptr);
    return text;
}

static guard_text after(guard_text text, size_t count) {
    size_t gone = count < text.len ? count : text.len;
    return (guard_text){.ptr = text.ptr + gone, .len = text.len - gone};
}

static bool same(guard_text text, const char *word) {
    return text.len == strlen(word) && memcmp(text.ptr, word, text.len) == 0;
}

static bool covers(guard_text rule, guard_text path) {
    if (rule.len > 0u && rule.ptr[rule.len - 1u] == '/') rule.len--;
    if (rule.len == 0u || rule.len > path.len || memcmp(rule.ptr, path.ptr, rule.len) != 0) return false;
    return rule.len == path.len || path.ptr[rule.len] == '/';
}

static patch_guard_who who_of(guard_text way) {
    guard_text word = upto(upto(way, ' '), '\t');
    for (size_t index = 0; index < GUARD_WAYS; index++) {
        if (same(word, guard_ways[index])) return PATCH_GUARD_READERS;
    }
    return PATCH_GUARD_OWNER;
}

static patch_guard_who who_agrees(guard_text list, guard_text path) {
    patch_guard_who worst = same(path, patch_guard_list_path) ? PATCH_GUARD_READERS : PATCH_GUARD_NOBODY;
    guard_text line;
    while (next_line(&list, &line)) {
        guard_text rule = upto(line, '\t');
        patch_guard_who who;
        if (line.len == 0u || line.ptr[0] == '#') continue;
        if (rule.len == line.len) return PATCH_GUARD_OWNER;
        if (!covers(rule, path)) continue;
        who = who_of(after(line, rule.len + 1u));
        if (who > worst) worst = who;
    }
    return worst;
}

static guard_text path_of(guard_text row) {
    for (uint32_t field = 0; field < GUARD_FIELDS_BEFORE_PATH; field++) row = after(row, upto(row, ' ').len + 1u);
    return row;
}

static void put_row(patch_guard_sum *sum, const char *word, guard_text path) {
    size_t head = strlen(word);
    if (head + path.len + 1u > sizeof sum->rows - sum->rows_bytes) return;
    memcpy(sum->rows + sum->rows_bytes, word, head);
    memcpy(sum->rows + sum->rows_bytes + head, path.ptr, path.len);
    sum->rows[sum->rows_bytes + head + path.len] = '\n';
    sum->rows_bytes += (head + path.len + 1u) & UINT32_MAX;
}

static uint32_t take(const patch_guard_ask *ask, patch_guard_who wanted, patch_guard_sum *sum) {
    guard_text rows = {.ptr = ask->rows, .len = ask->rows_len};
    guard_text list = {.ptr = ask->list, .len = ask->list_len};
    guard_text row;
    uint32_t seen = 0;
    while (next_line(&rows, &row)) {
        guard_text path = path_of(row);
        seen++;
        if (who_agrees(list, path) != wanted) continue;
        sum->files++;
        put_row(sum, guard_words[wanted], path);
    }
    return seen;
}

void patch_guard(const patch_guard_ask *ask, patch_guard_sum *sum) {
    uint32_t seen;
    memset(sum, 0, sizeof *sum);
    seen = take(ask, PATCH_GUARD_OWNER, sum);
    sum->owner_files = sum->files;
    (void)take(ask, PATCH_GUARD_READERS, sum);
    sum->unread_files = ask->file_count > seen ? ask->file_count - seen : 0u;
}
