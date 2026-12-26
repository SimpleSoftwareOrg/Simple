#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/treepack/tests/treepack_fuzz_run.h"

enum {
    KIT_PATHS_COUNT = 64,
    FOLDERS = 8,
    NAMES = 8,
    STEP = 3,
    MODES = 5,
    TEXTS = 6,
    BUF_ROOM = 8192
};

static treepack_kit_tree g_old;
static treepack_kit_tree g_first;
static treepack_kit_tree g_second;
static treepack_kit_room g_room;
static char g_storage[BUF_ROOM];
static char g_again[BUF_ROOM];
static uint8_t g_work[TREEPACK_KIT_WHOLE_BYTES];
static uint32_t g_rows[TREEPACK_KIT_ROWS];

static const char g_digits[] = "0123456789";
static const treerows_mode g_modes[MODES - 1] = {
    TREEROWS_PLAIN, TREEROWS_EXECUTABLE, TREEROWS_LINK, TREEROWS_REPOSITORY};

static void require(bool holds) {
    if (!holds) abort();
}

static void reencode_record(core_str_t text, const treerows_base *base, const treerows_base *result) {
    treepack_head head;
    core_buf_t buffer;
    treerows_view result_view = {*result, NULL};
    treerows_view base_view;
    require(treepack_head_read(text, &head) == TREEPACK_FINE);
    require(core_buf_init(&buffer, g_again, sizeof g_again));
    if (head.form == TREEPACK_WHOLE) {
        require(treepack_write_whole(&buffer, &result_view) == TREEPACK_FINE);
    } else {
        require(base != NULL);
        base_view = (treerows_view){*base, NULL};
        require(treepack_write_difference(&buffer, &base_view, &result_view) == TREEPACK_FINE);
    }
    require(core_buf_len(&buffer) == text.len);
    require(text.len == 0 || memcmp(core_buf_cstr(&buffer), text.ptr, text.len) == 0);
}

static void check_record(const uint8_t *data, size_t size, const treerows_base *base) {
    core_str_t text = {(const char *)data, size};
    treerows_base result;
    treepack_fault fault;
    treepack_kit_room_begin(&g_room);
    fault = treepack_apply(text, base, &g_room.room, &result);
    if (fault != TREEPACK_FINE) {
        require(treepack_kit_zero_base(&result));
        return;
    }
    reencode_record(text, base, &result);
}

static void mutate_record(core_str_t input, uint8_t *target, size_t target_size, const treerows_base *base) {
    const unsigned char *bytes = (const unsigned char *)input.ptr;
    for (size_t offset = 0; offset + STEP <= input.len; offset += STEP) {
        size_t place = (((size_t)bytes[offset] << 8u) | bytes[offset + 1u]) % target_size;
        target[place] = bytes[offset + 2u];
    }
    check_record(target, target_size, base);
}

static void build_tree(const uint8_t *data, size_t size, size_t start, treepack_kit_tree *tree) {
    char path[6] = {'f', '0', '/', 'n', '0', '\0'};
    treepack_kit_begin(tree);
    for (size_t index = 0; index < KIT_PATHS_COUNT; index++) {
        uint8_t byte = start + index < size ? data[start + index] : 0;
        uint8_t mode = byte % MODES;
        uint8_t text;
        uint64_t file_size;
        treerows_row row;
        if (mode == 0) continue;
        path[1] = g_digits[index / NAMES];
        path[4] = g_digits[index % NAMES];
        text = ((byte / MODES) % TEXTS) + 1u;
        file_size = mode == TREEROWS_REPOSITORY ? 0u : text;
        row = treepack_kit_row(g_modes[mode - 1u], file_size, text);
        require(treepack_kit_put(tree, path, &row));
    }
}

static bool has_none(void *context, const uint8_t content[TREEROWS_DIGEST_BYTES]) {
    (void)context;
    (void)content;
    return false;
}

static void check_missing_order(const treerows_base *tree) {
    treepack_store store = {NULL, has_none};
    treepack_list list = {g_rows, TREEPACK_KIT_ROWS, 0};
    require(treepack_missing(tree, &store, &list));
    require(list.count <= tree->count);
    for (uint32_t index = 1; index < list.count; index++) {
        require(tree->rows[list.rows[index - 1]].size <= tree->rows[list.rows[index]].size);
    }
}

static void check_pair_and_missing(const uint8_t *data, size_t size) {
    core_buf_t buffer;
    treerows_view first_view;
    treerows_view second_view;
    treerows_base result;
    build_tree(data, size, 0, &g_first);
    build_tree(data, size, KIT_PATHS_COUNT, &g_second);
    first_view = treepack_kit_view(&g_first);
    second_view = treepack_kit_view(&g_second);
    treepack_kit_room_begin(&g_room);
    require(core_buf_init(&buffer, g_storage, sizeof g_storage));
    require(treepack_write_difference(&buffer, &first_view, &second_view) == TREEPACK_FINE);
    require(treepack_apply(core_buf_str(&buffer), &g_first.base, &g_room.room, &result) == TREEPACK_FINE);
    require(treepack_kit_same(&result, &g_second.base));
    check_missing_order(&g_second.base);
}

void treepack_fuzz_run(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    treepack_kit_old(&g_old);
    check_record(data, size, NULL);
    check_record(data, size, &g_old.base);
    treepack_kit_fill_whole(g_work);
    mutate_record(input, g_work, TREEPACK_KIT_WHOLE_BYTES, NULL);
    treepack_kit_fill_step(g_work);
    mutate_record(input, g_work, TREEPACK_KIT_STEP_BYTES, &g_old.base);
    check_pair_and_missing(data, size);
}
