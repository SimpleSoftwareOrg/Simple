#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/factory_work/run/disk_page/disk_page.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"

static const uint64_t DPM_ONE_GIB = UINT64_C(1073741824);
static const uint64_t DPM_ONE_TIB = UINT64_C(1099511627776);
static const int64_t DPM_DAY_US = INT64_C(86400000000);
static const int64_t DPM_EPOCH_US = INT64_C(1700000000000000);

static disk_book dpm_book;
static char dpm_json_room[32768];
static char dpm_words_room[DISK_PAGE_WORDS];
static char dpm_btn_room[64];
static unsigned char dpm_arena_room[131072];
static core_buf_t dpm_json_buf;
static core_buf_t dpm_words_buf;
static core_buf_t dpm_btn_buf;
static core_arena_t dpm_arena;

static void dpm_reset(void) {
    memset(dpm_json_room, 0x5A, sizeof dpm_json_room);
    (void)core_buf_init(&dpm_json_buf, dpm_json_room, sizeof dpm_json_room);
    (void)core_buf_init(&dpm_words_buf, dpm_words_room, sizeof dpm_words_room);
    (void)core_buf_init(&dpm_btn_buf, dpm_btn_room, sizeof dpm_btn_room);
    (void)core_arena_init(&dpm_arena, dpm_arena_room, sizeof dpm_arena_room);
}

static void dpm_add_place(const run_disk_free *event, const char *path, int64_t when_us) {
    run_disk_free copy = *event;
    copy.path_bytes = strlen(path) & UINT16_MAX;
    ev_head head = {.time_us = when_us, .len = RUN_DISK_FREE_BYTES + copy.path_bytes};
    ev_bytes tail = {.bytes = (const unsigned char *)path, .len = copy.path_bytes};
    disk_book_take_free(&dpm_book, &head, &copy, tail);
}

static void dpm_add_folder(const run_disk_size *event, const char *name, int64_t when_us) {
    run_disk_size copy = *event;
    copy.name_bytes = strlen(name) & UINT16_MAX;
    ev_head head = {.time_us = when_us, .len = RUN_DISK_SIZE_BYTES + copy.name_bytes};
    ev_bytes tail = {.bytes = (const unsigned char *)name, .len = copy.name_bytes};
    disk_book_take_size(&dpm_book, &head, &copy, tail);
}

static const json_value_t *dpm_render_parse(ctest_t *test, const disk_words_view *view) {
    json_writer_t writer;
    const json_value_t *root = NULL;
    size_t err_off = 0;
    dpm_reset();
    CHECK(test, json_w_init(&writer, &dpm_json_buf));
    disk_page_put(&writer, view, &dpm_words_buf);
    CHECK(test, json_w_done(&writer));
    CHECK_EQ_I64(test, json_parse(&dpm_arena, core_buf_str(&dpm_json_buf), NULL, &root, &err_off), JSON_OK);
    CHECK(test, root != NULL);
    return root;
}

static size_t dpm_sum_row(const json_value_t *row) {
    size_t total = 0;
    core_str_t text = {0};
    for (size_t fld = 0u; fld < json_len(row); fld++) {
        const json_value_t *val = json_at(row, fld);
        if (core_str_eq(json_key_at(row, fld), core_str_from_cstr("id"))) continue;
        if (json_type(val) == JSON_STRING && json_get_str(val, &text)) total += text.len;
    }
    return total;
}

static size_t dpm_sum_strings(const json_value_t *root) {
    size_t total = 0;
    core_str_t text = {0};
    for (size_t outer = 0u; outer < json_len(root); outer++) {
        const json_value_t *member = json_at(root, outer);
        if (json_type(member) == JSON_STRING) {
            total += json_get_str(member, &text) ? text.len : 0u;
            continue;
        }
        if (json_type(member) != JSON_ARRAY) continue;
        for (size_t row_idx = 0u; row_idx < json_len(member); row_idx++) total += dpm_sum_row(json_at(member, row_idx));
    }
    return total;
}

static core_str_t dpm_get_str(ctest_t *test, const json_value_t *obj, const char *key) {
    const json_value_t *val = json_obj_get(obj, core_str_from_cstr(key));
    core_str_t out = {0};
    CHECK(test, val != NULL && json_get_str(val, &out));
    return out;
}

static bool dpm_parse_u64(core_str_t text, size_t *pos, uint64_t *out) {
    uint64_t acc = 0;
    size_t start = *pos;
    while (*pos < text.len && text.ptr[*pos] >= '0' && text.ptr[*pos] <= '9') {
        acc = acc * 10u + (uint64_t)(text.ptr[*pos] - '0');
        (*pos)++;
    }
    if (*pos == start) return false;
    *out = acc;
    return true;
}

static void dpm_fill_longest_places(void) {
    char path[RUN_DISK_PATH_MAX + 1];
    memset(path, 'p', RUN_DISK_PATH_MAX);
    path[0] = '/';
    path[RUN_DISK_PATH_MAX] = '\0';
    for (uint8_t root = 0u; root < DISK_BOOK_ROOTS; root++) {
        run_disk_free free_ev = {.free = UINT64_C(5000000000000000), .size = UINT64_C(9000000000000000),
                                 .floor = UINT64_C(6000000000000000), .root = root, .level = RUN_DISK_BELOW};
        path[1] = (char)('a' + root);
        dpm_add_place(&free_ev, path, 1);
    }
}

static void dpm_fill_256_rows(uint8_t label, uint8_t reason) {
    char name[RUN_DISK_NAME_MAX + 1];
    memset(name, 'x', RUN_DISK_NAME_MAX);
    name[RUN_DISK_NAME_MAX] = '\0';
    disk_book_init(&dpm_book);
    dpm_fill_longest_places();
    for (uint32_t idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        run_disk_size row = {.number = UINT64_C(1000000000000) + idx, .bytes = 10u * DPM_ONE_GIB,
                             .run_id = UINT64_C(18446744073709551000) + idx, .root = 7u,
                             .label = label, .reason = reason, .cut = 1u};
        dpm_add_folder(&row, name, 1);
    }
}

static void dpm_check_garbage_sum(ctest_t *test, const json_value_t *rows) {
    size_t count = json_len(rows);
    size_t shown = count > 0u ? count - 1u : 0u;
    size_t pos = 4u;
    uint64_t more_cnt = 0;
    uint64_t more_gib = 0;
    core_str_t more_text;
    CHECK(test, count >= 1u);
    more_text = dpm_get_str(test, json_at(rows, count - 1u), "w");
    CHECK(test, core_str_starts_with(more_text, core_str_from_cstr("And ")));
    CHECK(test, dpm_parse_u64(more_text, &pos, &more_cnt));
    CHECK_EQ_U64(test, shown + more_cnt, DISK_BOOK_ROWS);
    pos += 7u;
    CHECK(test, dpm_parse_u64(more_text, &pos, &more_gib));
    CHECK_EQ_U64(test, shown * 10u + more_gib, DISK_BOOK_ROWS * 10u);
}

static void dpm_the_fullest_page_fits(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .last_read_us = 1, .watch = 1u, .failures = 255u};
    const json_value_t *root;
    dpm_fill_256_rows(DISK_LABEL_GARBAGE, DISK_REASON_MIRROR_TOO_NEW);
    root = dpm_render_parse(test, &view);
    CHECK(test, dpm_sum_strings(root) <= DISK_PAGE_BYTES);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("places"))), DISK_BOOK_ROOTS);
    dpm_check_garbage_sum(test, json_obj_get(root, core_str_from_cstr("rows")));
    dpm_fill_256_rows(DISK_LABEL_REBUILD, DISK_REASON_REBUILDABLE);
    root = dpm_render_parse(test, &view);
    CHECK(test, dpm_sum_strings(root) <= DISK_PAGE_BYTES);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("places"))), DISK_BOOK_ROOTS);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("largest"))), 10u);
}

static void dpm_fill_exact_places(void) {
    char path[RUN_DISK_PATH_MAX + 1];
    disk_book_init(&dpm_book);
    memset(path, 'p', RUN_DISK_PATH_MAX);
    path[0] = '/';
    path[RUN_DISK_PATH_MAX] = '\0';
    for (uint8_t root = 0u; root < DISK_BOOK_ROOTS; root++) {
        run_disk_free free_ev = {.free = UINT64_C(8000000000000000000), .size = UINT64_C(9000000000000000000),
                                 .floor = UINT64_C(5000000000000000000), .root = root, .level = RUN_DISK_BELOW};
        path[1] = (char)('a' + root);
        dpm_add_place(&free_ev, path, 1);
        free_ev.free = UINT64_C(6000000000000000000);
        dpm_add_place(&free_ev, path, 1 + 10 * DPM_DAY_US);
    }
}

static void dpm_make_rows_unread(uint32_t from) {
    for (uint32_t idx = from; idx < DISK_BOOK_ROWS; idx++) {
        run_disk_size row = {.number = UINT64_C(2000000000000) + idx, .root = 7u, .state = RUN_DISK_STATE_FOUND, .cut = 1u};
        char name[RUN_DISK_NAME_MAX + 1];
        memset(name, 'u', RUN_DISK_NAME_MAX);
        name[RUN_DISK_NAME_MAX] = '\0';
        dpm_add_folder(&row, name, DPM_EPOCH_US);
    }
}

static void dpm_fill_largest_that_grow(uint32_t count) {
    char name[RUN_DISK_NAME_MAX + 1];
    memset(name, 'x', RUN_DISK_NAME_MAX);
    name[RUN_DISK_NAME_MAX] = '\0';
    for (uint32_t idx = 0u; idx < count; idx++) {
        run_disk_size row = {.number = 1u + idx, .bytes = 1u, .root = 7u, .label = DISK_LABEL_REBUILD, .cut = 1u};
        dpm_add_folder(&row, name, 1);
        row.bytes = UINT64_MAX;
        dpm_add_folder(&row, name, 1 + 2 * DPM_DAY_US);
    }
}

static void dpm_the_largest_never_give_way(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .last_read_us = 1, .watch = 1u, .failures = 255u};
    const json_value_t *root;
    const json_value_t *largest;
    dpm_fill_exact_places();
    dpm_fill_largest_that_grow(10u);
    dpm_make_rows_unread(10u);
    root = dpm_render_parse(test, &view);
    largest = json_obj_get(root, core_str_from_cstr("largest"));
    CHECK_EQ_U64(test, json_len(largest), 14u);
    CHECK(test, core_str_find(dpm_get_str(test, json_at(largest, 9u), "w"), core_str_from_cstr(", grows ")) != CORE_NPOS);
    CHECK(test, core_str_eq(dpm_get_str(test, json_at(largest, 13u), "w"), core_str_from_cstr("And 243 more, size not read yet")));
    CHECK(test, dpm_sum_strings(root) <= DISK_PAGE_BYTES);
}

static void dpm_fill_words(char *name, char letter, size_t len) {
    memset(name, letter, len);
    for (size_t idx = 12u; idx < len; idx += 12u) name[idx] = ' ';
    name[len] = '\0';
}

static void dpm_fill_exact_setup(size_t big_len, size_t trash_extra) {
    char name[RUN_DISK_NAME_MAX + 1];
    dpm_fill_exact_places();
    for (uint32_t idx = 0u; idx < 10u; idx++) {
        run_disk_size row = {.number = 10u + idx, .bytes = UINT64_C(5000000000000000),
                             .root = (idx < 8u ? idx : 7u) & UINT8_MAX,
                             .label = DISK_LABEL_REBUILD, .reason = DISK_REASON_REBUILDABLE, .cut = 1u};
        dpm_fill_words(name, 'l', big_len);
        dpm_add_folder(&row, name, 1);
        row.bytes = UINT64_C(10000000000000000);
        dpm_add_folder(&row, name, 1 + 2 * DPM_DAY_US);
    }
    for (uint32_t idx = 0u; idx < 6u; idx++) {
        size_t len = idx == 0u ? trash_extra : RUN_DISK_NAME_MAX;
        run_disk_size row = {.number = 100u + idx, .bytes = DPM_ONE_GIB, .run_id = UINT64_C(18446744073709551000) + idx,
                             .root = 7u, .label = DISK_LABEL_GARBAGE,
                             .reason = DISK_REASON_MIRROR_TOO_NEW, .cut = 1u};
        dpm_fill_words(name, 'g', len);
        dpm_add_folder(&row, name, 1 + 2 * DPM_DAY_US);
    }
}

static void dpm_fill_exact_with_unread(size_t big_len, size_t trash_extra) {
    dpm_fill_exact_setup(big_len, trash_extra);
    for (uint32_t idx = 0u; idx < 3u; idx++) {
        run_disk_size row = {.number = 200u + idx, .root = 7u, .state = RUN_DISK_STATE_FOUND};
        dpm_add_folder(&row, "unread-placeholder-name-padded-to-fit-exact-lims", DPM_EPOCH_US);
    }
}

static size_t dpm_tune_to_exact_limit(ctest_t *test, const disk_words_view *view, size_t *out_trash_len) {
    size_t used = 0;
    size_t gap;
    size_t trash_len = 20u;
    size_t big_len = 30u;
    for (big_len = 20u; big_len <= RUN_DISK_NAME_MAX; big_len++) {
        dpm_fill_exact_with_unread(big_len, trash_len);
        used = dpm_sum_strings(dpm_render_parse(test, view));
        if (used >= DISK_PAGE_BYTES - 27u && used <= DISK_PAGE_BYTES) break;
    }
    gap = DISK_PAGE_BYTES >= used ? DISK_PAGE_BYTES - used : 0u;
    if (trash_len + gap < RUN_DISK_NAME_MAX) trash_len += gap;
    *out_trash_len = trash_len;
    return big_len;
}

static void dpm_check_same_except_last_row(ctest_t *test, const json_value_t *exact_root, const json_value_t *over_root) {
    const json_value_t *exact_rows = json_obj_get(exact_root, core_str_from_cstr("rows"));
    const json_value_t *over_rows = json_obj_get(over_root, core_str_from_cstr("rows"));
    const json_value_t *exact_places = json_obj_get(exact_root, core_str_from_cstr("places"));
    const json_value_t *over_places = json_obj_get(over_root, core_str_from_cstr("places"));
    const json_value_t *exact_big = json_obj_get(exact_root, core_str_from_cstr("largest"));
    const json_value_t *over_big = json_obj_get(over_root, core_str_from_cstr("largest"));
    CHECK(test, core_str_eq(dpm_get_str(test, exact_root, "state"), dpm_get_str(test, over_root, "state")));
    CHECK(test, core_str_eq(dpm_get_str(test, exact_root, "note"), dpm_get_str(test, over_root, "note")));
    CHECK(test, core_str_eq(dpm_get_str(test, exact_root, "garbage"), dpm_get_str(test, over_root, "garbage")));
    CHECK_EQ_U64(test, json_len(exact_places), json_len(over_places));
    CHECK_EQ_U64(test, json_len(exact_big), json_len(over_big));
    CHECK_EQ_U64(test, json_len(exact_rows), 6u);
    CHECK_EQ_U64(test, json_len(over_rows), 6u);
    CHECK(test, json_obj_get(json_at(exact_rows, 5u), core_str_from_cstr("s")) != NULL);
    CHECK(test, json_obj_get(json_at(over_rows, 5u), core_str_from_cstr("s")) == NULL);
    for (size_t idx = 1u; idx < 5u; idx++) {
        CHECK(test, core_str_eq(dpm_get_str(test, json_at(exact_rows, idx), "n"), dpm_get_str(test, json_at(over_rows, idx), "n")));
    }
}

static char dpm_exact_json[32768];
static unsigned char dpm_exact_arena_room[131072];
static core_buf_t dpm_exact_buf;
static core_arena_t dpm_exact_arena;

static const json_value_t *dpm_render_exact(ctest_t *test, const disk_words_view *view) {
    json_writer_t writer;
    const json_value_t *root = NULL;
    size_t err_off = 0;
    (void)core_buf_init(&dpm_exact_buf, dpm_exact_json, sizeof dpm_exact_json);
    (void)core_buf_init(&dpm_words_buf, dpm_words_room, sizeof dpm_words_room);
    (void)core_arena_init(&dpm_exact_arena, dpm_exact_arena_room, sizeof dpm_exact_arena_room);
    CHECK(test, json_w_init(&writer, &dpm_exact_buf));
    disk_page_put(&writer, view, &dpm_words_buf);
    CHECK(test, json_w_done(&writer));
    CHECK_EQ_I64(test, json_parse(&dpm_exact_arena, core_buf_str(&dpm_exact_buf), NULL, &root, &err_off), JSON_OK);
    CHECK(test, root != NULL);
    return root;
}

static void dpm_one_byte_less_drops_a_row(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .last_read_us = 1 + 2 * DPM_DAY_US, .watch = 1u, .failures = 255u};
    const json_value_t *exact_root;
    const json_value_t *over_root;
    size_t trash_len = 30u;
    size_t big_extra = dpm_tune_to_exact_limit(test, &view, &trash_len);
    dpm_fill_exact_with_unread(big_extra, trash_len);
    exact_root = dpm_render_exact(test, &view);
    CHECK_EQ_U64(test, dpm_sum_strings(exact_root), DISK_PAGE_BYTES);
    dpm_fill_exact_with_unread(big_extra, trash_len + 1u);
    over_root = dpm_render_parse(test, &view);
    CHECK(test, dpm_sum_strings(over_root) <= DISK_PAGE_BYTES);
    dpm_check_same_except_last_row(test, exact_root, over_root);
}

static void dpm_the_last_line_keeps_its_room(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .last_read_us = 1 + 2 * DPM_DAY_US, .watch = 1u, .failures = 255u};
    run_disk_size small = {.number = 900u, .bytes = 1u, .root = 7u, .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED};
    const json_value_t *root;
    const json_value_t *rows;
    size_t trash_len = 30u;
    size_t big_len = dpm_tune_to_exact_limit(test, &view, &trash_len);
    dpm_fill_exact_with_unread(big_len, trash_len);
    dpm_add_folder(&small, "small", 1 + 2 * DPM_DAY_US);
    root = dpm_render_parse(test, &view);
    rows = json_obj_get(root, core_str_from_cstr("rows"));
    CHECK(test, dpm_sum_strings(root) <= DISK_PAGE_BYTES);
    CHECK_EQ_U64(test, json_len(rows), 6u);
    CHECK(test, core_str_starts_with(dpm_get_str(test, json_at(rows, 5u), "w"), core_str_from_cstr("And 2 more, ")));
}

static void dpm_a_hidden_folder_has_no_name(ctest_t *test) {
    run_disk_free place = {.free = 10u * DPM_ONE_GIB, .size = 20u * DPM_ONE_GIB, .root = 0};
    run_disk_size row = {.number = UINT64_C(1393756666475818208), .bytes = DPM_ONE_GIB, .run_id = 777,
                         .root = 0, .hidden = 1u, .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED};
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 1u};
    core_str_t json_text;
    disk_book_init(&dpm_book);
    dpm_add_place(&place, "/work/factory", DPM_EPOCH_US);
    dpm_add_folder(&row, "leaked-folder-name", DPM_EPOCH_US);
    (void)dpm_render_parse(test, &view);
    json_text = core_buf_str(&dpm_json_buf);
    CHECK(test, core_str_find(json_text, core_str_from_cstr("A private folder")) != CORE_NPOS);
    CHECK(test, core_str_find(json_text, core_str_from_cstr("leaked-folder-name")) == CORE_NPOS);
    CHECK(test, core_str_find(json_text, core_str_from_cstr("777")) == CORE_NPOS);
    CHECK(test, core_str_find(json_text, core_str_from_cstr("1393756666475818208")) == CORE_NPOS);
}

static void dpm_a_name_cannot_break_the_page(ctest_t *test) {
    static const char nasty[] = "a\"b\\c\nd\x1b" "e\x80" "f\xff" "g";
    run_disk_free place = {.free = 10u * DPM_ONE_GIB, .size = 20u * DPM_ONE_GIB, .root = 0};
    run_disk_size row = {.number = 55u, .bytes = DPM_ONE_GIB, .root = 0};
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 1u};
    const json_value_t *root;
    core_str_t name;
    disk_book_init(&dpm_book);
    dpm_add_place(&place, "/work/factory", DPM_EPOCH_US);
    dpm_add_folder(&row, nasty, DPM_EPOCH_US);
    root = dpm_render_parse(test, &view);
    name = dpm_get_str(test, json_at(json_obj_get(root, core_str_from_cstr("largest")), 0u), "n");
    CHECK_EQ_MEM(test, name.ptr, name.len, "a\"b\\c?d?e?f?g", 13u);
    for (size_t idx = 0u; idx < name.len; idx++) {
        unsigned char byte = (unsigned char)name.ptr[idx];
        CHECK(test, byte >= 0x20u && byte <= 0x7Eu);
    }
}

static void dpm_a_path_is_never_said(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 1u};
    core_str_t json_text;
    disk_book_init(&dpm_book);
    dpm_add_place(&(run_disk_free){.free = 10u * DPM_ONE_GIB, .size = 20u * DPM_ONE_GIB, .root = 3u}, "/srv/secret/pool", DPM_EPOCH_US);
    (void)dpm_render_parse(test, &view);
    json_text = core_buf_str(&dpm_json_buf);
    CHECK(test, core_str_find(json_text, core_str_from_cstr("Place 3 (pool):")) != CORE_NPOS);
    CHECK(test, core_str_find(json_text, core_str_from_cstr("/srv")) == CORE_NPOS);
    CHECK(test, core_str_find(json_text, core_str_from_cstr("secret")) == CORE_NPOS);
}

static void dpm_nothing_is_written_without_room(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 1u};
    json_writer_t writer;
    disk_book_init(&dpm_book);
    dpm_reset();
    (void)core_buf_init(&dpm_words_buf, dpm_words_room, DISK_PAGE_WORDS - 1u);
    CHECK(test, json_w_init(&writer, &dpm_json_buf));
    disk_page_put(&writer, &view, &dpm_words_buf);
    CHECK_EQ_U64(test, core_buf_len(&dpm_json_buf), 0u);
    disk_page_put(NULL, &view, &dpm_words_buf);
    dpm_reset();
    CHECK(test, json_w_init(&writer, &dpm_json_buf));
    disk_page_put(&writer, &view, NULL);
    CHECK_EQ_U64(test, core_buf_len(&dpm_json_buf), 0u);
}

static void dpm_the_button_takes_the_nearest_place(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 1u};
    disk_book_init(&dpm_book);
    dpm_add_place(&(run_disk_free){.free = 100u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 50u * DPM_ONE_GIB, .root = 0u},
                  "/work/a", DPM_EPOCH_US);
    dpm_add_place(&(run_disk_free){.free = 70u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 50u * DPM_ONE_GIB, .root = 1u},
                  "/work/b", DPM_EPOCH_US);
    dpm_add_place(&(run_disk_free){.free = 60u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 40u * DPM_ONE_GIB, .root = 2u},
                  "/work/c", DPM_EPOCH_US);
    dpm_reset();
    CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, &view), DISK_PAGE_TONE_PLAIN);
    CHECK_EQ_STR(test, core_buf_cstr(&dpm_btn_buf), "70 GiB free");
    dpm_add_place(&(run_disk_free){.free = 55u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 50u * DPM_ONE_GIB,
                                   .root = 3u, .level = RUN_DISK_WARNING}, "/work/d", DPM_EPOCH_US);
    dpm_add_place(&(run_disk_free){.free = 54u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 49u * DPM_ONE_GIB,
                                   .root = 4u, .level = RUN_DISK_WARNING}, "/work/e", DPM_EPOCH_US);
    dpm_reset();
    CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, &view), DISK_PAGE_TONE_WARNING);
    CHECK_EQ_STR(test, core_buf_cstr(&dpm_btn_buf), "Getting low: 55 GiB free");
}

static void dpm_the_button_takes_a_place_that_can_be_read(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 1u};
    disk_book_init(&dpm_book);
    dpm_add_place(&(run_disk_free){.free = 51u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 50u * DPM_ONE_GIB,
                                   .root = 0u, .level = RUN_DISK_WARNING}, "/work/a", DPM_EPOCH_US);
    dpm_add_place(&(run_disk_free){.free = 40u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 50u * DPM_ONE_GIB,
                                   .root = 5u, .level = RUN_DISK_BELOW}, "/work/f", DPM_EPOCH_US);
    dpm_add_place(&(run_disk_free){.free = 1u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 50u * DPM_ONE_GIB,
                                   .root = 1u, .level = RUN_DISK_BELOW}, "/work/b", DPM_EPOCH_US);
    dpm_add_place(&(run_disk_free){.floor = 50u * DPM_ONE_GIB, .root = 1u, .state = RUN_DISK_STATE_UNREADABLE, .level = RUN_DISK_BELOW},
                  "/work/b", DPM_EPOCH_US);
    dpm_add_place(&(run_disk_free){.free = 1u * DPM_ONE_GIB, .size = 200u * DPM_ONE_GIB, .floor = 50u * DPM_ONE_GIB,
                                   .root = 7u, .state = RUN_DISK_STATE_GONE, .level = RUN_DISK_BELOW}, "/work/h", DPM_EPOCH_US);
    dpm_reset();
    CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, &view), DISK_PAGE_TONE_ERROR);
    CHECK_EQ_STR(test, core_buf_cstr(&dpm_btn_buf), "Low space: 40 GiB free");
}

static void dpm_the_button_in_trouble_has_27_bytes(ctest_t *test) {
    static const uint8_t levels[] = {RUN_DISK_WARNING, RUN_DISK_BELOW};
    static const uint8_t tones[] = {DISK_PAGE_TONE_WARNING, DISK_PAGE_TONE_ERROR};
    static const char *const wants[] = {"Getting low: 16383 PiB free", "Low space: 16383 PiB free"};
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 1u};
    for (size_t idx = 0u; idx < sizeof levels / sizeof levels[0]; idx++) {
        disk_book_init(&dpm_book);
        dpm_add_place(&(run_disk_free){.free = UINT64_MAX, .size = UINT64_MAX, .root = 0u, .level = levels[idx]}, "/work/a",
                      DPM_EPOCH_US);
        dpm_reset();
        CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, &view), tones[idx]);
        CHECK(test, core_buf_len(&dpm_btn_buf) <= DISK_PAGE_BUTTON_BYTES);
        CHECK_EQ_STR(test, core_buf_cstr(&dpm_btn_buf), wants[idx]);
    }
}

static void dpm_the_figure_has_14_bytes(ctest_t *test) {
    static const uint64_t values[] = {
        0u, DPM_ONE_GIB - 1u, 9999u * DPM_ONE_GIB, 10000u * DPM_ONE_GIB,
        9999u * DPM_ONE_TIB, 10000u * DPM_ONE_TIB, UINT64_MAX,
    };
    static const char *const wants[] = {
        "0 GiB free", "0 GiB free", "9999 GiB free", "9 TiB free",
        "9999 TiB free", "9 PiB free", "16383 PiB free",
    };
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 1u};
    for (size_t idx = 0u; idx < sizeof values / sizeof values[0]; idx++) {
        disk_book_init(&dpm_book);
        dpm_add_place(&(run_disk_free){.free = values[idx], .size = UINT64_MAX, .root = 0u}, "/work/a", DPM_EPOCH_US - DPM_DAY_US);
        dpm_reset();
        CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, &view), DISK_PAGE_TONE_PLAIN);
        CHECK(test, core_buf_len(&dpm_btn_buf) <= 14u);
        CHECK_EQ_STR(test, core_buf_cstr(&dpm_btn_buf), wants[idx]);
    }
}

static void dpm_the_button_is_empty_when_off(ctest_t *test) {
    disk_words_view view = {.book = &dpm_book, .now_us = DPM_EPOCH_US, .watch = 0u};
    disk_book_init(&dpm_book);
    dpm_reset();
    CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, NULL), DISK_PAGE_TONE_NONE);
    CHECK_EQ_U64(test, core_buf_len(&dpm_btn_buf), 0u);
    dpm_reset();
    CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, &(disk_words_view){.book = NULL, .watch = 1u}), DISK_PAGE_TONE_NONE);
    CHECK_EQ_U64(test, core_buf_len(&dpm_btn_buf), 0u);
    dpm_add_place(&(run_disk_free){.free = 10u * DPM_ONE_GIB, .size = 20u * DPM_ONE_GIB, .root = 0u}, "/work/a", DPM_EPOCH_US);
    dpm_reset();
    CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, &view), DISK_PAGE_TONE_NONE);
    CHECK_EQ_U64(test, core_buf_len(&dpm_btn_buf), 0u);
    view.watch = 1u;
    dpm_add_place(&(run_disk_free){.state = RUN_DISK_STATE_GONE, .root = 0u}, "/work/a", DPM_EPOCH_US);
    dpm_reset();
    CHECK_EQ_U64(test, disk_page_free(&dpm_btn_buf, &view), DISK_PAGE_TONE_NONE);
    CHECK_EQ_U64(test, core_buf_len(&dpm_btn_buf), 0u);
}

CTEST_SUITE("disk_page_more",
            {"the_fullest_page_fits", dpm_the_fullest_page_fits},
            {"the_largest_never_give_way", dpm_the_largest_never_give_way},
            {"one_byte_less_drops_a_row", dpm_one_byte_less_drops_a_row},
            {"the_last_line_keeps_its_room", dpm_the_last_line_keeps_its_room},
            {"a_hidden_folder_has_no_name", dpm_a_hidden_folder_has_no_name},
            {"a_name_cannot_break_the_page", dpm_a_name_cannot_break_the_page},
            {"a_path_is_never_said", dpm_a_path_is_never_said},
            {"nothing_is_written_without_room", dpm_nothing_is_written_without_room},
            {"the_button_takes_the_nearest_place", dpm_the_button_takes_the_nearest_place},
            {"the_button_takes_a_place_that_can_be_read", dpm_the_button_takes_a_place_that_can_be_read},
            {"the_figure_has_14_bytes", dpm_the_figure_has_14_bytes},
            {"the_button_in_trouble_has_27_bytes", dpm_the_button_in_trouble_has_27_bytes},
            {"the_button_is_empty_when_off", dpm_the_button_is_empty_when_off})
