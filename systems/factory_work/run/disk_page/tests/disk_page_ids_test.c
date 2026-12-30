#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/factory_work/run/disk_page/disk_page.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"

static const uint64_t DPI_ONE_GIB = UINT64_C(1073741824);
static const int64_t DPI_EPOCH_US = INT64_C(1700000000000000);

enum { DPI_JSON_ROOM = 32768, DPI_ARENA_ROOM = 131072 };

static disk_book dpi_book;
static char dpi_json_room[DPI_JSON_ROOM];
static char dpi_first_page[DPI_JSON_ROOM];
static char dpi_say_room[DISK_WORDS_BYTES + 64];
static char dpi_first_say[DISK_WORDS_BYTES + 64];
static char dpi_words_room[DISK_PAGE_WORDS];
static unsigned char dpi_arena_room[DPI_ARENA_ROOM];
static core_buf_t dpi_json_buf;
static core_buf_t dpi_words_buf;
static core_buf_t dpi_say_buf;
static core_arena_t dpi_arena;

static const char *const dpi_lists[] = {"places", "largest", "rows"};

static void dpi_add_place(uint8_t root) {
    run_disk_free place = {.free = 100u * DPI_ONE_GIB, .size = 200u * DPI_ONE_GIB, .root = root, .path_bytes = 7u};
    char path[] = "/work/a";
    ev_head head = {.time_us = DPI_EPOCH_US, .len = RUN_DISK_FREE_BYTES + 7u};
    path[6] = (char)('a' + root);
    disk_book_take_free(&dpi_book, &head, &place, (ev_bytes){.bytes = (const unsigned char *)path, .len = 7u});
}

static void dpi_add_folder(const run_disk_size *event, const char *name) {
    run_disk_size copy = *event;
    copy.name_bytes = strlen(name) & UINT16_MAX;
    ev_head head = {.time_us = DPI_EPOCH_US, .len = RUN_DISK_SIZE_BYTES + copy.name_bytes};
    disk_book_take_size(&dpi_book, &head, &copy, (ev_bytes){.bytes = (const unsigned char *)name, .len = copy.name_bytes});
}

static const json_value_t *dpi_render(ctest_t *test) {
    disk_words_view view = {.book = &dpi_book, .now_us = DPI_EPOCH_US, .last_read_us = DPI_EPOCH_US, .watch = 1u};
    json_writer_t writer;
    const json_value_t *root = NULL;
    size_t err_off = 0;
    (void)core_buf_init(&dpi_json_buf, dpi_json_room, sizeof dpi_json_room);
    (void)core_buf_init(&dpi_words_buf, dpi_words_room, sizeof dpi_words_room);
    (void)core_buf_init(&dpi_say_buf, dpi_say_room, sizeof dpi_say_room);
    (void)core_arena_init(&dpi_arena, dpi_arena_room, sizeof dpi_arena_room);
    CHECK(test, json_w_init(&writer, &dpi_json_buf));
    disk_page_put(&writer, &view, &dpi_words_buf);
    CHECK(test, json_w_done(&writer));
    CHECK_EQ_I64(test, json_parse(&dpi_arena, core_buf_str(&dpi_json_buf), NULL, (json_output_t){&root, &err_off}), JSON_OK);
    disk_words_say(&dpi_say_buf, &view);
    return root;
}

static core_str_t dpi_id(ctest_t *test, const json_value_t *root, const char *list, size_t item) {
    const json_value_t *row = json_at(json_obj_get(root, core_str_from_cstr(list)), item);
    core_str_t text = {0};
    CHECK(test, row != NULL && json_get_str(json_obj_get(row, core_str_from_cstr("id")), &text));
    return text;
}

static size_t dpi_list_len(const json_value_t *root, const char *list) {
    return json_len(json_obj_get(root, core_str_from_cstr(list)));
}

static void dpi_check_ids(ctest_t *test, const char *list, const char *const *wants, size_t count) {
    const json_value_t *root = dpi_render(test);
    CHECK_EQ_U64(test, dpi_list_len(root, list), count);
    for (size_t item = 0u; item < count; item++) {
        core_str_t got = dpi_id(test, root, list, item);
        CHECK_EQ_MEM(test, got.ptr, got.len, wants[item], strlen(wants[item]));
    }
}

static void dpi_fill_table(void) {
    disk_book_init(&dpi_book);
    for (uint8_t root = 0u; root < DISK_BOOK_ROOTS; root++) dpi_add_place(root);
    for (uint32_t item = 0u; item < DISK_BOOK_ROWS; item++) {
        run_disk_size row = {.number = 1000u - item, .bytes = DPI_ONE_GIB, .root = (item % DISK_BOOK_ROOTS) & UINT8_MAX,
                             .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED, .hidden = item % 2u};
        if (item >= 20u) row = (run_disk_size){.number = 1000u - item, .state = RUN_DISK_STATE_FOUND, .hidden = item % 2u};
        dpi_add_folder(&row, row.hidden != 0u ? "" : "folder");
    }
}

static void dpi_every_item_has_an_id_of_its_own(ctest_t *test) {
    const json_value_t *root;
    dpi_fill_table();
    root = dpi_render(test);
    CHECK_EQ_U64(test, dpi_list_len(root, "places"), DISK_BOOK_ROOTS);
    CHECK_EQ_U64(test, dpi_list_len(root, "largest"), 14u);
    CHECK_EQ_U64(test, dpi_list_len(root, "rows"), 7u);
    for (size_t list = 0u; list < sizeof dpi_lists / sizeof dpi_lists[0]; list++) {
        size_t count = dpi_list_len(root, dpi_lists[list]);
        for (size_t item = 0u; item < count; item++) {
            core_str_t text = dpi_id(test, root, dpi_lists[list], item);
            CHECK(test, text.len > 0u);
            for (size_t before = 0u; before < item; before++) {
                CHECK(test, !core_str_eq(text, dpi_id(test, root, dpi_lists[list], before)));
            }
        }
    }
}

static void dpi_the_ids_are_these(ctest_t *test) {
    static const char *const places[] = {"p0", "p3"};
    static const char *const largest[] = {"f18446744073709551615", "f5", "h0", "h4", "f7", "h3", "h5", "more"};
    static const char *const rows[] = {"f18446744073709551615", "h0"};
    run_disk_size sized = {.number = 9u, .bytes = DPI_ONE_GIB, .root = 0, .hidden = 1u, .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED};
    run_disk_size found = {.number = 7u, .root = 3u, .state = RUN_DISK_STATE_FOUND};
    disk_book_init(&dpi_book);
    dpi_add_place(0u);
    dpi_add_place(3u);
    dpi_add_folder(&sized, "");
    dpi_add_folder(&(run_disk_size){.number = UINT64_MAX, .bytes = 2u * DPI_ONE_GIB, .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED}, "big");
    dpi_add_folder(&found, "found");
    dpi_add_folder(&(run_disk_size){.number = 3u, .root = 3u, .state = RUN_DISK_STATE_FOUND, .hidden = 1u}, "");
    dpi_add_folder(&(run_disk_size){.number = 2u, .bytes = DPI_ONE_GIB, .root = 3u, .hidden = 1u}, "");
    dpi_add_folder(&(run_disk_size){.number = 1u, .root = 3u, .state = RUN_DISK_STATE_FOUND, .hidden = 1u}, "");
    dpi_add_folder(&(run_disk_size){.number = 4u, .root = 3u, .state = RUN_DISK_STATE_FOUND, .hidden = 1u}, "");
    dpi_add_folder(&(run_disk_size){.number = 5u, .bytes = DPI_ONE_GIB, .root = 3u}, "named");
    dpi_check_ids(test, "places", places, 2u);
    dpi_check_ids(test, "largest", largest, 8u);
    dpi_check_ids(test, "rows", rows, 2u);
}

static void dpi_the_id_goes_with_its_folder(ctest_t *test) {
    static const char *const before[] = {"f11", "h1", "f12"};
    static const char *const after[] = {"f12", "h1", "f11"};
    run_disk_size first = {.number = 11u, .bytes = 3u * DPI_ONE_GIB};
    run_disk_size second = {.number = 22u, .bytes = 2u * DPI_ONE_GIB, .hidden = 1u};
    run_disk_size third = {.number = 12u, .bytes = DPI_ONE_GIB};
    disk_book_init(&dpi_book);
    dpi_add_place(0u);
    dpi_add_folder(&first, "first");
    dpi_add_folder(&second, "");
    dpi_add_folder(&third, "third");
    dpi_check_ids(test, "largest", before, 3u);
    third.bytes = 4u * DPI_ONE_GIB;
    first.bytes = DPI_ONE_GIB;
    dpi_add_folder(&third, "third");
    dpi_add_folder(&first, "first");
    dpi_check_ids(test, "largest", after, 3u);
}

static void dpi_fill_with_hidden(const uint64_t numbers[4]) {
    disk_book_init(&dpi_book);
    for (uint8_t root = 0u; root < 4u; root++) dpi_add_place(root);
    dpi_add_folder(&(run_disk_size){.number = 500u, .bytes = DPI_ONE_GIB, .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED}, "named");
    dpi_add_folder(&(run_disk_size){.number = 600u, .state = RUN_DISK_STATE_FOUND}, "found");
    for (uint8_t item = 0u; item < 4u; item++) {
        run_disk_size row = {.number = numbers[item], .bytes = DPI_ONE_GIB, .root = item, .hidden = 1u,
                             .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED};
        if (item >= 2u) row = (run_disk_size){.number = numbers[item], .root = item, .state = RUN_DISK_STATE_FOUND, .hidden = 1u};
        dpi_add_folder(&row, "");
    }
}

static void dpi_a_hidden_number_changes_nothing(ctest_t *test) {
    static const uint64_t cases[][4] = {
        {501u, 502u, 601u, 602u}, {502u, 501u, 602u, 601u}, {1u, 2u, 3u, 4u}, {4u, 3u, 2u, 1u},
        {700u, 2u, 1u, 800u}, {UINT64_MAX, 1u, 599u, UINT64_MAX - 1u},
    };
    dpi_fill_with_hidden(cases[0]);
    (void)dpi_render(test);
    memcpy(dpi_first_page, dpi_json_room, sizeof dpi_first_page);
    memcpy(dpi_first_say, dpi_say_room, sizeof dpi_first_say);
    for (size_t idx = 1u; idx < sizeof cases / sizeof cases[0]; idx++) {
        dpi_fill_with_hidden(cases[idx]);
        (void)dpi_render(test);
        CHECK_EQ_STR(test, core_buf_cstr(&dpi_json_buf), dpi_first_page);
        CHECK_EQ_STR(test, core_buf_cstr(&dpi_say_buf), dpi_first_say);
    }
}

CTEST_SUITE("disk_page_ids",
            {"every_item_has_an_id_of_its_own", dpi_every_item_has_an_id_of_its_own},
            {"the_ids_are_these", dpi_the_ids_are_these},
            {"the_id_goes_with_its_folder", dpi_the_id_goes_with_its_folder},
            {"a_hidden_number_changes_nothing", dpi_a_hidden_number_changes_nothing})
