#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/worktree/catalog/worktree_read.h"
#include "lib/rt/evcat/evcat.h"

enum { PATH_ROOM = 400, ROOM = 9000 };

typedef struct path_case {
    const char *path;
    uint32_t length;
    bool good;
} path_case;

typedef struct list_case {
    const char *list;
    uint32_t length;
    uint32_t count;
    bool good;
} list_case;

static unsigned char payload[ROOM];
static char path_of_a[PATH_ROOM];

static const path_case path_cases[] = {
    {"a", 1, true},      {"lib/ds/x", 8, true}, {".git/a..b", 9, true}, {"a\nb", 3, true}, {"", 0, false},    {"/a", 2, false},
    {"a/", 2, false},    {"a//b", 4, false},    {".", 1, false},        {"a/./b", 5, false}, {"..", 2, false}, {"../a", 4, false},
    {"a/..", 4, false},  {"a\0b", 3, false},    {path_of_a, 255, true}, {path_of_a, 256, false},
};

static const list_case list_cases[] = {
    {"", 0, 0, true},          {"", 0, 1, false},          {"a\0", 2, 1, true},      {"a\0b/c\0", 6, 2, true},  {"a\0b/c\0", 6, 1, false},
    {"a\0b/c\0", 6, 3, false}, {"a\0b/c", 5, 2, false},    {"a\0b/c", 5, 1, false},  {"a", 1, 1, false},        {"a", 1, 0, false},
    {"a\nb\0", 4, 1, true},    {"a\0\0", 3, 2, false},     {"\0", 1, 0, false},      {"\0", 1, 1, false},       {"a\0../b\0", 7, 2, false},
    {path_of_a, 256, 1, false},
};

static ev_bytes bytes_of(const char *text, uint32_t length) {
    return (ev_bytes){.bytes = (const unsigned char *)text, .len = length};
}

static void expect_text(ctest_t *test, ev_bytes part, const char *want) {
    CHECK_EQ_U64(test, part.len, strlen(want));
    if (part.len == strlen(want) && part.len > 0) CHECK(test, memcmp(part.bytes, want, part.len) == 0);
}

static uint32_t put_row(void) {
    static const char tail[] = "tools/tabledriver_may_useoldnews";
    const worktree_row_said row = {.workspace = 1, .edit = 1, .row = 1, .path_bytes = 11, .key_bytes = 14, .old_bytes = 3, .new_bytes = 4,
                                   .piece = 1, .kind = WORKTREE_ROW_SWAP, .state = WORKTREE_ROW_SAID};
    memcpy(payload, &row, sizeof row);
    memcpy(payload + sizeof row, tail, sizeof tail - 1);
    return sizeof row + sizeof tail - 1;
}

static void t_a_path_is_relative_and_has_no_empty_part(ctest_t *test) {
    memset(path_of_a, 'a', sizeof path_of_a);
    for (size_t index = 0; index < sizeof path_cases / sizeof path_cases[0]; index++) {
        const path_case *path = &path_cases[index];
        CHECK_EQ_I64(test, worktree_path_holds(bytes_of(path->path, path->length)), path->good);
    }
}

static void t_a_list_holds_exactly_the_paths_it_counts(ctest_t *test) {
    memset(path_of_a, 'a', sizeof path_of_a);
    for (size_t index = 0; index < sizeof list_cases / sizeof list_cases[0]; index++) {
        const list_case *list = &list_cases[index];
        CHECK_EQ_I64(test, worktree_paths_hold(bytes_of(list->list, list->length), list->count), list->good);
    }
}

static void t_the_longest_path_in_a_list_has_255_bytes(ctest_t *test) {
    memset(path_of_a, 'a', sizeof path_of_a);
    path_of_a[255] = '\0';
    CHECK(test, worktree_paths_hold(bytes_of(path_of_a, 256), 1));
    path_of_a[255] = 'a';
    path_of_a[256] = '\0';
    CHECK(test, !worktree_paths_hold(bytes_of(path_of_a, 257), 1));
}

static void t_the_paths_come_one_after_the_other(ctest_t *test) {
    ev_bytes list = bytes_of("lib/a\nb\0lib/c\0rest", 18);
    ev_bytes path;
    CHECK(test, worktree_path_next(&list, &path));
    expect_text(test, path, "lib/a\nb");
    CHECK(test, worktree_path_next(&list, &path));
    expect_text(test, path, "lib/c");
    CHECK(test, !worktree_path_next(&list, &path));
    CHECK_EQ_U64(test, path.len, 0);
    expect_text(test, list, "rest");
}

static void t_a_record_gives_its_texts_back(ctest_t *test) {
    uint32_t bytes = put_row();
    worktree_texts texts;
    CHECK_EQ_I64(test, evcat_layout(&worktree_row_said_entry, payload, bytes), EVCAT_VALID);
    CHECK(test, worktree_texts_read(&worktree_row_said_entry, payload, bytes, &texts));
    expect_text(test, texts.parts[WORKTREE_ROW_PATH], "tools/table");
    expect_text(test, texts.parts[WORKTREE_ROW_KEY], "driver_may_use");
    expect_text(test, texts.parts[WORKTREE_ROW_OLD], "old");
    expect_text(test, texts.parts[WORKTREE_ROW_NEW], "news");
}

static void expect_no_texts(ctest_t *test, const ev_entry *entry, const unsigned char *record, uint32_t bytes) {
    worktree_texts texts;
    memset(&texts, 1, sizeof texts);
    CHECK(test, !worktree_texts_read(entry, record, bytes, &texts));
    for (size_t part = 0; part < WORKTREE_PARTS_MOST; part++) {
        CHECK_EQ_U64(test, texts.parts[part].len, 0);
        CHECK(test, texts.parts[part].bytes == NULL);
    }
}

static void t_a_record_with_a_wrong_length_gives_no_text(ctest_t *test) {
    uint32_t bytes = put_row();
    expect_no_texts(test, &worktree_row_said_entry, payload, bytes - 1);
    expect_no_texts(test, &worktree_row_said_entry, payload, bytes + 1);
    expect_no_texts(test, &worktree_quiet_entry, payload, sizeof(worktree_quiet) + 1);
}

static void t_a_short_record_is_not_read(ctest_t *test) {
    const uint32_t bytes = offsetof(worktree_opened, folders_bytes);
    expect_no_texts(test, &worktree_opened_entry, payload + sizeof payload - bytes, bytes);
}

static void t_texts_beyond_the_longest_are_refused(ctest_t *test) {
    worktree_row_said row = {.path_bytes = 1, .new_bytes = WORKTREE_ROW_TAIL_MOST};
    worktree_texts texts;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &row, sizeof row);
    expect_no_texts(test, &worktree_row_said_entry, payload, sizeof row + WORKTREE_ROW_TAIL_MOST + 1);
    row.path_bytes = 0;
    memcpy(payload, &row, sizeof row);
    CHECK(test, worktree_texts_read(&worktree_row_said_entry, payload, sizeof row + WORKTREE_ROW_TAIL_MOST, &texts));
}

static void t_a_record_without_a_text_has_empty_ones(ctest_t *test) {
    worktree_texts texts;
    memset(payload, 0, sizeof payload);
    CHECK(test, worktree_texts_read(&worktree_moved_entry, payload, sizeof(worktree_moved), &texts));
    CHECK_EQ_U64(test, texts.parts[0].len, 0);
}

CTEST_SUITE("worktree_read",
            {"a_path_is_relative_and_has_no_empty_part", t_a_path_is_relative_and_has_no_empty_part},
            {"a_list_holds_exactly_the_paths_it_counts", t_a_list_holds_exactly_the_paths_it_counts},
            {"the_longest_path_in_a_list_has_255_bytes", t_the_longest_path_in_a_list_has_255_bytes},
            {"the_paths_come_one_after_the_other", t_the_paths_come_one_after_the_other},
            {"a_record_gives_its_texts_back", t_a_record_gives_its_texts_back},
            {"a_record_with_a_wrong_length_gives_no_text", t_a_record_with_a_wrong_length_gives_no_text},
            {"a_short_record_is_not_read", t_a_short_record_is_not_read},
            {"texts_beyond_the_longest_are_refused", t_texts_beyond_the_longest_are_refused},
            {"a_record_without_a_text_has_empty_ones", t_a_record_without_a_text_has_empty_ones})
