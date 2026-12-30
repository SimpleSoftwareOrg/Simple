#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/factory_work/run/disk_page/disk_page.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"

static const uint64_t DPT_ONE_MIB = UINT64_C(1048576);
static const uint64_t DPT_ONE_GIB = UINT64_C(1073741824);
static const int64_t DPT_SEC_US = INT64_C(1000000);
static const int64_t DPT_MIN_US = INT64_C(60000000);
static const int64_t DPT_HOUR_US = INT64_C(3600000000);
static const int64_t DPT_DAY_US = INT64_C(86400000000);
static const int64_t DPT_EPOCH_US = INT64_C(1700000000000000);

static disk_book dpt_book;
static char dpt_json_room[32768];
static char dpt_words_room[DISK_PAGE_WORDS];
static char dpt_say_room[DISK_WORDS_BYTES + 64];
static unsigned char dpt_arena_room[131072];
static core_buf_t dpt_json_buf;
static core_buf_t dpt_words_buf;
static core_buf_t dpt_say_buf;
static core_arena_t dpt_arena;

static void dpt_reset(size_t words_cap) {
    memset(dpt_json_room, 0x5A, sizeof dpt_json_room);
    (void)core_buf_init(&dpt_json_buf, dpt_json_room, sizeof dpt_json_room);
    (void)core_buf_init(&dpt_words_buf, dpt_words_room, words_cap);
    (void)core_buf_init(&dpt_say_buf, dpt_say_room, sizeof dpt_say_room);
    (void)core_arena_init(&dpt_arena, dpt_arena_room, sizeof dpt_arena_room);
}

static void dpt_add_place(const run_disk_free *event, const char *path, int64_t when_us) {
    run_disk_free copy = *event;
    copy.path_bytes = strlen(path) & UINT16_MAX;
    ev_head head = {.time_us = when_us, .len = RUN_DISK_FREE_BYTES + copy.path_bytes};
    ev_bytes tail = {.bytes = (const unsigned char *)path, .len = copy.path_bytes};
    disk_book_take_free(&dpt_book, &head, &copy, tail);
}

static void dpt_add_folder(const run_disk_size *event, const char *name, int64_t when_us) {
    run_disk_size copy = *event;
    copy.name_bytes = strlen(name) & UINT16_MAX;
    ev_head head = {.time_us = when_us, .len = RUN_DISK_SIZE_BYTES + copy.name_bytes};
    ev_bytes tail = {.bytes = (const unsigned char *)name, .len = copy.name_bytes};
    disk_book_take_size(&dpt_book, &head, &copy, tail);
}

static size_t dpt_member_len(const json_value_t *root, const char *key) {
    return json_len(json_obj_get(root, core_str_from_cstr(key)));
}

static bool dpt_says(const json_value_t *root, const char *key) {
    core_str_t said = {0};
    return json_get_str(json_obj_get(root, core_str_from_cstr(key)), &said) && said.len > 0u;
}

static void dpt_check_parts(ctest_t *test, const disk_words_view *view, const json_value_t *root) {
    disk_page_parts has = disk_page_has(view);
    CHECK(test, has.watched == dpt_says(root, "garbage"));
    CHECK(test, has.places == (dpt_member_len(root, "places") > 0u));
    CHECK(test, has.note == dpt_says(root, "note"));
    CHECK(test, has.folders == (dpt_member_len(root, "largest") > 0u && !has.note));
    CHECK(test, has.garbage == (dpt_member_len(root, "rows") > 0u));
}

static const json_value_t *dpt_render_parse(ctest_t *test, const disk_words_view *view) {
    json_writer_t writer;
    const json_value_t *root = NULL;
    size_t err_off = 0;
    dpt_reset(sizeof dpt_words_room);
    CHECK(test, json_w_init(&writer, &dpt_json_buf));
    disk_page_put(&writer, view, &dpt_words_buf);
    CHECK(test, json_w_done(&writer));
    CHECK_EQ_I64(test, json_parse(&dpt_arena, core_buf_str(&dpt_json_buf), NULL, (json_output_t){&root, &err_off}), JSON_OK);
    CHECK(test, root != NULL);
    dpt_check_parts(test, view, root);
    return root;
}

static core_str_t dpt_get_str(ctest_t *test, const json_value_t *obj, const char *key) {
    const json_value_t *val = json_obj_get(obj, core_str_from_cstr(key));
    core_str_t out = {0};
    CHECK(test, val != NULL && json_get_str(val, &out));
    return out;
}

static void dpt_check_member_str(ctest_t *test, const json_value_t *obj, const char *key, const char *want) {
    core_str_t got = dpt_get_str(test, obj, key);
    CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static void dpt_fill_whole_places(void) {
    run_disk_free pzero = {.free = 124u * DPT_ONE_GIB, .size = 200u * DPT_ONE_GIB, .floor = 50u * DPT_ONE_GIB, .root = 0};
    run_disk_free pone = {.free = 45u * DPT_ONE_GIB, .size = 200u * DPT_ONE_GIB, .floor = 50u * DPT_ONE_GIB, .root = 1};
    run_disk_free ptwo = {.free = 60u * DPT_ONE_GIB, .size = 100u * DPT_ONE_GIB, .floor = 0, .root = 2};
    run_disk_free pthree = {.free = 400u * DPT_ONE_GIB, .size = 500u * DPT_ONE_GIB, .floor = 300u * DPT_ONE_GIB, .root = 3};
    dpt_add_place(&pzero, "/work/factory", DPT_EPOCH_US - 2 * DPT_MIN_US);
    dpt_add_place(&pone, "/work/runs", DPT_EPOCH_US - 30 * DPT_MIN_US);
    pone.free = 40u * DPT_ONE_GIB;
    pone.level = RUN_DISK_BELOW;
    dpt_add_place(&pone, "/work/runs", DPT_EPOCH_US - 60 * DPT_SEC_US);
    dpt_add_place(&ptwo, "/work/caches", DPT_EPOCH_US - 2 * DPT_MIN_US);
    dpt_add_place(&pthree, "/srv/made-up/pool", DPT_EPOCH_US - 3 * DPT_HOUR_US);
}

static void dpt_fill_whole_folders(void) {
    run_disk_size mirror = {.number = 10, .bytes = 10u * DPT_ONE_GIB, .root = 0, .label = DISK_LABEL_KEEP, .reason = DISK_REASON_FACTORY_NEEDS};
    run_disk_size partial = {.number = 11, .bytes = 50u * DPT_ONE_MIB, .root = 0, .state = RUN_DISK_STATE_TIME};
    run_disk_size trash = {.number = 20, .bytes = 12u * DPT_ONE_GIB, .run_id = 123, .root = 1,
                           .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED};
    run_disk_size found = {.number = 21, .root = 1, .state = RUN_DISK_STATE_FOUND};
    run_disk_size secret = {.number = 30, .bytes = 2u * DPT_ONE_GIB, .root = 2, .hidden = 1};
    run_disk_size growing = {.number = 31, .bytes = 512u * DPT_ONE_MIB, .run_id = 125, .root = 2,
                             .label = DISK_LABEL_KEEP, .reason = DISK_REASON_AT_WORK};
    run_disk_size scratch = {.number = 40, .bytes = 5u * DPT_ONE_GIB, .root = 3,
                             .label = DISK_LABEL_REBUILD, .reason = DISK_REASON_REBUILDABLE};
    dpt_add_folder(&mirror, "mirror", DPT_EPOCH_US - 3 * DPT_MIN_US);
    dpt_add_folder(&partial, "cache", DPT_EPOCH_US - 5 * DPT_MIN_US);
    dpt_add_folder(&trash, "123", DPT_EPOCH_US - 4 * DPT_MIN_US);
    dpt_add_folder(&found, "124", DPT_EPOCH_US - 4 * DPT_MIN_US);
    dpt_add_folder(&secret, "", DPT_EPOCH_US - 10 * DPT_MIN_US);
    dpt_add_folder(&growing, "125", DPT_EPOCH_US - 140 * DPT_MIN_US);
    growing.bytes = DPT_ONE_GIB;
    dpt_add_folder(&growing, "125", DPT_EPOCH_US - 20 * DPT_MIN_US);
    dpt_add_folder(&scratch, "scratch", DPT_EPOCH_US - 2 * DPT_DAY_US);
}

static const char dpt_whole_want[] =
    "{\"state\":\"The disk watch is on, the last folder was read 3 min ago\","
    "\"places\":["
    "{\"id\":\"p1\",\"t\":\"Low space, below the limit: the runs: 40.0 GiB free of 200.0 GiB (60 s ago), limit 50.0 GiB\","
    "\"u\":\"2 folders listed, 12.0 GiB, 1 not measured yet, at most 148.0 GiB of what is used on this disk is not in this list\"},"
    "{\"id\":\"p0\",\"t\":\"The factory's work folder: 124.0 GiB free of 200.0 GiB (2 min ago), limit 50.0 GiB\","
    "\"u\":\"2 folders listed, at least 10.0 GiB, at most 65.9 GiB of what is used on this disk is not in this list\"},"
    "{\"id\":\"p2\",\"t\":\"The caches of the runs: 60.0 GiB free of 100.0 GiB (2 min ago), no limit\","
    "\"u\":\"2 folders listed, 3.0 GiB, 37.0 GiB of what is used on this disk is not in this list\"},"
    "{\"id\":\"p3\",\"t\":\"Place 3 (pool): 400.0 GiB free of 500.0 GiB (3 h ago), limit 300.0 GiB\","
    "\"u\":\"1 folder listed, 5.0 GiB, 95.0 GiB of what is used on this disk is not in this list\"}"
    "],\"note\":\"\","
    "\"largest\":["
    "{\"id\":\"f20\",\"s\":\"12.0 GiB\",\"n\":\"run 123\",\"w\":\"The runs, can go, read 4 min ago\"},"
    "{\"id\":\"f10\",\"s\":\"10.0 GiB\",\"n\":\"mirror\",\"w\":\"The factory's work folder, read 3 min ago\"},"
    "{\"id\":\"f40\",\"s\":\"5.0 GiB\",\"n\":\"scratch\",\"w\":\"Place 3 (pool), can be rebuilt, read 2 days ago\"},"
    "{\"id\":\"h4\",\"s\":\"2.0 GiB\",\"n\":\"A private folder\",\"w\":\"The caches of the runs, read 10 min ago\"},"
    "{\"id\":\"f31\",\"s\":\"1.0 GiB\",\"n\":\"125\",\"w\":\"The caches of the runs, read 20 min ago, grows 0.2 GiB/h\"},"
    "{\"id\":\"f11\",\"s\":\"At least 50 MiB\",\"n\":\"cache\",\"w\":\"The factory's work folder, read 5 min ago\"},"
    "{\"id\":\"f21\",\"s\":\"Size not read yet\",\"n\":\"run 124\",\"w\":\"The runs\"}"
    "],"
    "\"garbage\":\"Can go, by fixed rules: 1 folder, 12.0 GiB. Nothing is deleted from here.\","
    "\"rows\":[{\"id\":\"f20\",\"s\":\"12.0 GiB\",\"n\":\"run 123\",\"w\":\"The runs, the run was discarded\"}]}";

static void dpt_the_whole_page(ctest_t *test) {
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .last_read_us = DPT_EPOCH_US - 3 * DPT_MIN_US, .watch = 1};
    const json_value_t *root;
    disk_book_init(&dpt_book);
    dpt_fill_whole_places();
    dpt_fill_whole_folders();
    root = dpt_render_parse(test, &view);
    CHECK(test, json_type(root) == JSON_OBJECT);
    CHECK_EQ_STR(test, core_buf_cstr(&dpt_json_buf), dpt_whole_want);
}

static void dpt_check_rows_in_say(ctest_t *test, core_str_t said, const json_value_t *list) {
    for (size_t idx = 0u; idx < json_len(list); idx++) {
        const json_value_t *row = json_at(list, idx);
        core_str_t size_val = dpt_get_str(test, row, "s");
        core_str_t name_val = dpt_get_str(test, row, "n");
        if (core_str_eq(name_val, core_str_from_cstr("A private folder"))) name_val = core_str_from_cstr("a private folder");
        if (core_str_eq(size_val, core_str_from_cstr("Size not read yet"))) continue;
        CHECK(test, core_str_find(said, size_val) != CORE_NPOS);
        CHECK(test, core_str_find(said, name_val) != CORE_NPOS);
    }
}

static void dpt_the_page_says_what_the_action_says(ctest_t *test) {
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .last_read_us = DPT_EPOCH_US - 3 * DPT_MIN_US, .watch = 1};
    const json_value_t *root;
    const json_value_t *places;
    core_str_t said;
    disk_book_init(&dpt_book);
    dpt_fill_whole_places();
    dpt_fill_whole_folders();
    root = dpt_render_parse(test, &view);
    disk_words_say(&dpt_say_buf, &view);
    said = core_buf_str(&dpt_say_buf);
    CHECK(test, core_str_find(said, dpt_get_str(test, root, "state")) != CORE_NPOS);
    places = json_obj_get(root, core_str_from_cstr("places"));
    CHECK_EQ_U64(test, json_len(places), 4u);
    for (size_t idx = 0u; idx < json_len(places); idx++) {
        const json_value_t *place = json_at(places, idx);
        CHECK(test, core_str_find(said, dpt_get_str(test, place, "t")) != CORE_NPOS);
        CHECK(test, core_str_find(said, dpt_get_str(test, place, "u")) != CORE_NPOS);
    }
    dpt_check_rows_in_say(test, said, json_obj_get(root, core_str_from_cstr("largest")));
    dpt_check_rows_in_say(test, said, json_obj_get(root, core_str_from_cstr("rows")));
}

static void dpt_check_empty_body(ctest_t *test, const json_value_t *root, const char *want_state) {
    dpt_check_member_str(test, root, "state", want_state);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("places"))), 0u);
    dpt_check_member_str(test, root, "note", "");
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("largest"))), 0u);
    dpt_check_member_str(test, root, "garbage", "");
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("rows"))), 0u);
}

static void dpt_watch_off_says_only_why(ctest_t *test) {
    static const uint8_t codes[] = {0u, 2u, 3u, 4u};
    static const char *const wants[] = {
        "The disk watch is off",
        "The disk watch is off: the program factory-disk is missing",
        "The disk watch is off: the path of the work folder is too long",
        "The disk watch is off",
    };
    disk_book_init(&dpt_book);
    dpt_fill_whole_places();
    dpt_fill_whole_folders();
    for (size_t idx = 0u; idx < sizeof codes / sizeof codes[0]; idx++) {
        disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .watch = codes[idx]};
        dpt_check_empty_body(test, dpt_render_parse(test, &view), wants[idx]);
    }
}

static void dpt_no_state_says_not_watched(ctest_t *test) {
    disk_words_view view = {.book = NULL, .now_us = DPT_EPOCH_US, .watch = 1u};
    dpt_check_empty_body(test, dpt_render_parse(test, NULL), "The disk is not watched by this factory");
    dpt_check_empty_body(test, dpt_render_parse(test, &view), "The disk is not watched by this factory");
}

static void dpt_check_unread_case(ctest_t *test, uint32_t total, size_t want_len, const char *want_more) {
    run_disk_free place = {.free = 10u * DPT_ONE_GIB, .size = 20u * DPT_ONE_GIB, .root = 0};
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .watch = 1u};
    const json_value_t *root;
    const json_value_t *largest;
    disk_book_init(&dpt_book);
    dpt_add_place(&place, "/work/factory", DPT_EPOCH_US);
    for (uint32_t idx = 0u; idx < total; idx++) {
        run_disk_size row = {.number = 100u + idx, .root = 0, .state = RUN_DISK_STATE_FOUND};
        dpt_add_folder(&row, "item", DPT_EPOCH_US);
    }
    root = dpt_render_parse(test, &view);
    largest = json_obj_get(root, core_str_from_cstr("largest"));
    CHECK_EQ_U64(test, json_len(largest), want_len);
    for (size_t idx = 0u; idx < json_len(largest) && idx < 3u; idx++) {
        dpt_check_member_str(test, json_at(largest, idx), "s", "Size not read yet");
        dpt_check_member_str(test, json_at(largest, idx), "n", "item");
        dpt_check_member_str(test, json_at(largest, idx), "w", "The factory's work folder");
    }
    if (want_more == NULL) return;
    dpt_check_member_str(test, json_at(largest, 3u), "s", "");
    dpt_check_member_str(test, json_at(largest, 3u), "n", "");
    dpt_check_member_str(test, json_at(largest, 3u), "w", want_more);
}

static void dpt_not_read_is_never_zero(ctest_t *test) {
    dpt_check_unread_case(test, 1u, 1u, NULL);
    dpt_check_unread_case(test, 3u, 3u, NULL);
    dpt_check_unread_case(test, 4u, 4u, "And 1 more, size not read yet");
    dpt_check_unread_case(test, 9u, 4u, "And 6 more, size not read yet");
}

static void dpt_no_size_at_all_is_said(ctest_t *test) {
    run_disk_free place = {.free = 10u * DPT_ONE_GIB, .size = 20u * DPT_ONE_GIB, .root = 0};
    run_disk_size found = {.number = 10u, .root = 0, .state = RUN_DISK_STATE_FOUND};
    run_disk_size sized = {.number = 11u, .bytes = DPT_ONE_GIB, .root = 0};
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .watch = 1u};
    disk_book_init(&dpt_book);
    dpt_add_place(&place, "/work/factory", DPT_EPOCH_US);
    dpt_check_member_str(test, dpt_render_parse(test, &view), "note", "");
    dpt_add_folder(&found, "alpha", DPT_EPOCH_US);
    dpt_check_member_str(test, dpt_render_parse(test, &view), "note",
                         "No folder has a size yet. They are read one at a time, and wait while the disk is busy.");
    dpt_add_folder(&sized, "beta", DPT_EPOCH_US);
    dpt_check_member_str(test, dpt_render_parse(test, &view), "note", "");
}

static void dpt_garbage_beyond_six_is_summed(ctest_t *test) {
    run_disk_free place = {.free = 10u * DPT_ONE_GIB, .size = 20u * DPT_ONE_GIB, .root = 0};
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .watch = 1u};
    const json_value_t *root;
    const json_value_t *rows;
    disk_book_init(&dpt_book);
    dpt_add_place(&place, "/work/factory", DPT_EPOCH_US);
    for (uint32_t idx = 0u; idx < 8u; idx++) {
        run_disk_size row = {.number = 10u + idx, .bytes = DPT_ONE_GIB, .root = 0,
                             .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED};
        dpt_add_folder(&row, "trash", DPT_EPOCH_US);
    }
    root = dpt_render_parse(test, &view);
    dpt_check_member_str(test, root, "garbage", "Can go, by fixed rules: 8 folders, 8.0 GiB. Nothing is deleted from here.");
    rows = json_obj_get(root, core_str_from_cstr("rows"));
    CHECK_EQ_U64(test, json_len(rows), 7u);
    dpt_check_member_str(test, json_at(rows, 0u), "s", "1.0 GiB");
    dpt_check_member_str(test, json_at(rows, 5u), "s", "1.0 GiB");
    CHECK(test, json_obj_get(json_at(rows, 6u), core_str_from_cstr("s")) == NULL);
    CHECK(test, json_obj_get(json_at(rows, 6u), core_str_from_cstr("n")) == NULL);
    dpt_check_member_str(test, json_at(rows, 6u), "w", "And 2 more, 2.0 GiB together");
}

static void dpt_zeros_and_the_normal_case_are_not_said(ctest_t *test) {
    run_disk_free place = {.free = 1000u * DPT_ONE_GIB, .size = 1800u * DPT_ONE_GIB, .floor = 999u * DPT_ONE_GIB, .root = 0};
    run_disk_size row = {.number = 10u, .bytes = 800u * DPT_ONE_GIB - DPT_ONE_MIB, .root = 0, .label = DISK_LABEL_KEEP};
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .last_read_us = DPT_EPOCH_US, .watch = 1u};
    const json_value_t *root;
    disk_book_init(&dpt_book);
    dpt_add_place(&place, "/work/factory", DPT_EPOCH_US);
    dpt_add_folder(&row, "alpha", DPT_EPOCH_US - 2 * DPT_HOUR_US);
    row.bytes += DPT_ONE_MIB;
    dpt_add_folder(&row, "alpha", DPT_EPOCH_US);
    root = dpt_render_parse(test, &view);
    dpt_check_member_str(test, root, "state", "The disk watch is on, the last folder was read just now");
    dpt_check_member_str(test, json_at(json_obj_get(root, core_str_from_cstr("places")), 0), "t",
                         "The factory's work folder: 1000 GiB free of 1800 GiB, limit 999.0 GiB");
    dpt_check_member_str(test, json_at(json_obj_get(root, core_str_from_cstr("places")), 0), "u", "1 folder listed, 800.0 GiB");
    dpt_check_member_str(test, json_at(json_obj_get(root, core_str_from_cstr("largest")), 0), "w", "The factory's work folder");
    dpt_check_member_str(test, root, "garbage", "No folder can go, by fixed rules");
}

static void dpt_the_button_in_trouble_has_27_bytes(ctest_t *test) {
    static const uint8_t levels[] = {RUN_DISK_WARNING, RUN_DISK_BELOW};
    static const uint8_t tones[] = {DISK_PAGE_TONE_WARNING, DISK_PAGE_TONE_ERROR};
    static const char *const wants[] = {"Getting low: 16383 PiB free", "Low space: 16383 PiB free"};
    char room[DISK_PAGE_BUTTON_BYTES + 4];
    core_buf_t button;
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .watch = 1u};
    for (size_t idx = 0u; idx < sizeof levels / sizeof levels[0]; idx++) {
        disk_book_init(&dpt_book);
        dpt_add_place(&(run_disk_free){.free = UINT64_MAX, .size = UINT64_MAX, .root = 0u, .level = levels[idx]}, "/work/a",
                      DPT_EPOCH_US);
        (void)core_buf_init(&button, room, sizeof room);
        CHECK_EQ_U64(test, disk_page_free(&button, &view), tones[idx]);
        CHECK(test, core_buf_len(&button) <= DISK_PAGE_BUTTON_BYTES);
        CHECK_EQ_STR(test, core_buf_cstr(&button), wants[idx]);
    }
}

static void dpt_place_at(uint8_t root, uint8_t level, uint8_t state) {
    static const char *const paths[] = {"/srv/a", "/srv/b", "/srv/c", "/srv/pool"};
    uint64_t measured = state == RUN_DISK_STATE_UNREADABLE ? 0u : 100u * DPT_ONE_GIB;
    dpt_add_place(&(run_disk_free){.free = measured / 2u, .size = measured, .root = root, .level = level, .state = state},
                  paths[root], DPT_EPOCH_US);
}

static bool dpt_item_has(const json_value_t *root, const char *list, size_t index, const char *want) {
    const char *key = strcmp(list, "places") == 0 ? "t" : "n";
    const json_value_t *item = json_at(json_obj_get(root, core_str_from_cstr(list)), index);
    core_str_t text = {0};
    if (!json_get_str(json_obj_get(item, core_str_from_cstr(key)), &text)) return false;
    return text.len >= strlen(want) && memcmp(text.ptr, want, strlen(want)) == 0;
}

static void dpt_places_in_trouble_come_first(ctest_t *test) {
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .watch = 1};
    const json_value_t *root;
    disk_book_init(&dpt_book);
    dpt_place_at(0u, RUN_DISK_ENOUGH, RUN_DISK_STATE_WHOLE);
    dpt_place_at(1u, RUN_DISK_WARNING, RUN_DISK_STATE_WHOLE);
    dpt_place_at(2u, RUN_DISK_BELOW, RUN_DISK_STATE_WHOLE);
    dpt_place_at(3u, RUN_DISK_BELOW, RUN_DISK_STATE_UNREADABLE);
    root = dpt_render_parse(test, &view);
    CHECK(test, dpt_item_has(root, "places", 0u, "Low space, below the limit: the caches of the runs: 50.0 GiB free"));
    CHECK(test, dpt_item_has(root, "places", 1u, "Space is getting low: the runs: 50.0 GiB free"));
    CHECK(test, dpt_item_has(root, "places", 2u, "The factory's work folder: 50.0 GiB free"));
    CHECK(test, dpt_item_has(root, "places", 3u, "Place 3 (pool): cannot be read"));
}

static void dpt_named(uint64_t number, uint8_t root, uint64_t gib, const char *name) {
    dpt_add_folder(&(run_disk_size){.number = number, .bytes = gib * DPT_ONE_GIB, .root = root, .hidden = name[0] == '\0'}, name, DPT_EPOCH_US);
}

static void dpt_run_folders_say_run_and_long_names_end_in_dots(ctest_t *test) {
    disk_words_view view = {.book = &dpt_book, .now_us = DPT_EPOCH_US, .watch = 1};
    static const char *const wants[] = {"run 12", "007", "12a", "12", "A private folder", "aaaaaaaaaaaaaaaaaaaaaaaa...",
                                        "mirror.aside-20261201T000000Z", "two words-bbbbbbbbbbbbbbbbbbbbbbbb"};
    const json_value_t *root;
    disk_book_init(&dpt_book);
    dpt_place_at(0u, RUN_DISK_ENOUGH, RUN_DISK_STATE_WHOLE);
    dpt_place_at(1u, RUN_DISK_ENOUGH, RUN_DISK_STATE_WHOLE);
    dpt_named(1u, 1u, 9u, "12");
    dpt_named(2u, 1u, 8u, "007");
    dpt_named(3u, 1u, 7u, "12a");
    dpt_named(4u, 0u, 6u, "12");
    dpt_named(5u, 1u, 5u, "");
    dpt_named(6u, 0u, 4u, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    dpt_named(7u, 0u, 3u, "mirror.aside-20261201T000000Z");
    dpt_named(8u, 0u, 2u, "two words-bbbbbbbbbbbbbbbbbbbbbbbb");
    root = dpt_render_parse(test, &view);
    for (size_t index = 0u; index < sizeof wants / sizeof wants[0]; index++) {
        CHECK(test, dpt_item_has(root, "largest", index, wants[index]));
    }
    CHECK(test, !dpt_item_has(root, "largest", 5u, "aaaaaaaaaaaaaaaaaaaaaaaaa"));
}

CTEST_SUITE("disk_page",
            {"zeros_and_the_normal_case_are_not_said", dpt_zeros_and_the_normal_case_are_not_said},
            {"the_whole_page", dpt_the_whole_page},
            {"the_page_says_what_the_action_says", dpt_the_page_says_what_the_action_says},
            {"watch_off_says_only_why", dpt_watch_off_says_only_why},
            {"no_state_says_not_watched", dpt_no_state_says_not_watched},
            {"not_read_is_never_zero", dpt_not_read_is_never_zero},
            {"no_size_at_all_is_said", dpt_no_size_at_all_is_said},
            {"garbage_beyond_six_is_summed", dpt_garbage_beyond_six_is_summed},
            {"the_button_in_trouble_has_27_bytes", dpt_the_button_in_trouble_has_27_bytes},
            {"places_in_trouble_come_first", dpt_places_in_trouble_come_first},
            {"run_folders_say_run_and_long_names_end_in_dots", dpt_run_folders_say_run_and_long_names_end_in_dots})
