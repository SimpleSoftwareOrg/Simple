#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/clone_rows/follow_git_test.h"
#include "apps/factory/publish_rows/publish_rows.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"

static const clone_rows_spec clone_spec = {.git = "/usr/bin/git", .usage = "/usr/bin/du",
                                           .mirror = "/srv/factory/work/mirror", .hooks = "/srv/factory/work/hooks",
                                           .gate = "/srv/factory/work/gate-mirror", .blobs = "/srv/factory/blobs"};
static const publish_rows_spec publish_spec = {.git = "/usr/bin/git", .hub = "/usr/bin/gh",
                                               .blobs = "/srv/factory/blobs", .home = "/srv/factory/work/gh",
                                               .config = "/srv/settings/gh"};
static clone_rows_list list;
static publish_rows published;

static uint32_t find_clone_word(const char *word) {
    for (uint32_t index = 0; index < list.count; index++) {
        if (list.pieces[index].text != NULL && strcmp(list.pieces[index].text, word) == 0) return index;
    }
    return list.count;
}

static uint32_t find_publish_word(const procd_program *row, const char *word) {
    for (uint32_t index = 0; index < row->template_count; index++) {
        if (row->templates[index].prefix != NULL && strcmp(row->templates[index].prefix, word) == 0) return index;
    }
    return row->template_count;
}

static void t_diff_options_match_publish_rows(ctest_t *test) {
    const procd_program *row = &published.rows[PUBLISH_ROWS_DIFF];
    uint32_t first_clone;
    uint32_t last_clone;
    uint32_t first_pub;
    uint32_t last_pub;
    CHECK(test, clone_rows_build(&clone_spec, CLONE_ROWS_DIFF, &list));
    CHECK(test, publish_rows_build(&publish_spec, &published));
    first_clone = find_clone_word("--no-ext-diff");
    last_clone = find_clone_word("--ignore-submodules=none");
    first_pub = find_publish_word(row, "--no-ext-diff");
    last_pub = find_publish_word(row, "--ignore-submodules=none");
    CHECK(test, first_clone < list.count && last_clone < list.count && first_clone < last_clone);
    CHECK(test, first_pub < row->template_count && last_pub < row->template_count && first_pub < last_pub);
    CHECK_EQ_U64(test, last_clone - first_clone, last_pub - first_pub);
    for (uint32_t offset = 0; offset <= last_clone - first_clone; offset++) {
        CHECK_EQ_STR(test, list.pieces[first_clone + offset].text, row->templates[first_pub + offset].prefix);
    }
}

static bool word_denied(const char *raw) {
    static char clean[PATCH_PATH_MAX + 1];
    static char inside[PATCH_PATH_MAX + 4];
    size_t len;
    bool folder = false;
    if (raw[0] == '!') raw++;
    len = strlen(raw);
    while (len > 0u && raw[len - 1u] == '/') {
        folder = true;
        len--;
    }
    if (len == 0u || len >= PATCH_PATH_MAX) return false;
    memcpy(clean, raw, len);
    clean[len] = '\0';
    memcpy(inside, clean, len);
    memcpy(inside + len, "/x", 3u);
    if (folder) return patch_path_denied(inside, len + 2u) && patch_path_denied(clean, len);
    return patch_path_denied(clean, len);
}

static void t_every_sparse_word_is_denied_by_patch_path(ctest_t *test) {
    uint32_t start;
    CHECK(test, clone_rows_build(&clone_spec, CLONE_ROWS_SPARSE, &list));
    start = find_clone_word("*");
    CHECK(test, start < list.count && start + 1u < list.count);
    for (uint32_t index = start + 1u; index < list.count; index++) {
        CHECK(test, list.pieces[index].text != NULL);
        CHECK(test, list.pieces[index].text[0] == '!');
        CHECK(test, word_denied(list.pieces[index].text));
    }
}

static bool piece_is_path(const char *text) {
    return strstr(text, clone_spec.mirror) != NULL || strstr(text, clone_spec.hooks) != NULL ||
           strstr(text, clone_spec.gate) != NULL || strstr(text, clone_spec.blobs) != NULL;
}

static size_t append_text(char *buf, size_t used, size_t cap, const char *text) {
    size_t len = strlen(text);
    if (len >= cap - used) return cap;
    memcpy(buf + used, text, len);
    buf[used + len] = '\0';
    return used + len;
}

static bool build_row_line(uint8_t step, const char *name, char *line, size_t cap) {
    size_t used = 0;
    bool any = false;
    if (!clone_rows_build(&clone_spec, step, &list)) return false;
    used = append_text(line, used, cap, name);
    used = append_text(line, used, cap, "='");
    for (uint32_t index = 1; index < list.count && used < cap; index++) {
        const clone_rows_piece *piece = &list.pieces[index];
        if (piece->slot != CLONE_ROWS_FIXED || piece->text == NULL || piece_is_path(piece->text)) continue;
        if (any) used = append_text(line, used, cap, " ");
        used = append_text(line, used, cap, piece->text);
        any = true;
    }
    used = append_text(line, used, cap, "'");
    return any && used < cap;
}

static bool script_has_line(const char *line) {
    size_t len = strlen(line);
    size_t pos = 0;
    while (pos < clone_rows_follow_git_test_len) {
        size_t end = pos;
        while (end < clone_rows_follow_git_test_len && clone_rows_follow_git_test[end] != '\n') end++;
        if (end - pos == len && memcmp(clone_rows_follow_git_test + pos, line, len) == 0) return true;
        pos = end + 1u;
    }
    return false;
}

static void t_script_row_lines_match_built_rows(ctest_t *test) {
    static const uint8_t steps[] = {CLONE_ROWS_COPY, CLONE_ROWS_SPARSE, CLONE_ROWS_SWITCH, CLONE_ROWS_APPLY,
                                    CLONE_ROWS_DIFF};
    static const char *const names[] = {"row_copy", "row_sparse", "row_switch", "row_apply", "row_diff"};
    static char line[CLONE_ROWS_TEXT_BYTES];
    for (size_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        CHECK(test, build_row_line(steps[index], names[index], line, sizeof line));
        CHECK(test, script_has_line(line));
    }
}

CTEST_SUITE("clone_rows_follow",
            {"diff_options_match_publish_rows", t_diff_options_match_publish_rows},
            {"every_sparse_word_is_denied_by_patch_path", t_every_sparse_word_is_denied_by_patch_path},
            {"script_row_lines_match_built_rows", t_script_row_lines_match_built_rows})
