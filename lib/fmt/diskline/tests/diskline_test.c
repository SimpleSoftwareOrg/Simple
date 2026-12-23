#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/diskline/diskline.h"

static char test_room[DISKLINE_MAX * 2 + 16];
static char test_second_room[DISKLINE_MAX + 1];
static char test_pair[DISKLINE_MAX * 2 + 16];
static char test_long_chunk[DISKLINE_MAX * 2 + 360];
static diskline test_written;
static diskline test_parsed;
static diskline test_zero;
static core_buf_t test_buf;

static const char example_free[] =
    "dk1 F 0 0 53687091200 107374182400 10737418240 /srv/r0 .\n";
static const char example_size[] =
    "dk1 S 1 0 00c0ffee00c0ffee 4096 0 1 1700000000123456 12 0 0 build-output .\n";
static const char example_hidden[] =
    "dk1 S 1 0 00c0ffee00c0ffee 4096 0 1 1700000000123456 12 1 0 - .\n";
static const char example_found[] =
    "dk1 N 1 00c0ffee00c0ffee 0 1 %20made%0Aup .\n";
static const char example_gone[] =
    "dk1 G 1 00c0ffee00c0ffee .\n";
static const char example_end[] =
    "dk1 E 2 17 1 .\n";

static const char *const refused_lines[] = {
    "dk2 E 1 1 .\n",
    "dk1 X 1 1 .\n",
    "dk1  E 1 1 .\n",
    "dk1\tE 1 1 .\n",
    "dk1 E 0 01 1 .\n",
    "dk1 E 0 +1 1 .\n",
    "dk1 F 0 0 0 18446744073709551616 0 /srv/r0 .\n",
    "dk1 E 0 4294967296 1 .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 4294967296 0 0 alpha .\n",
    "dk1 S 0 0 0000000000000001 10 11 1 1 1 0 0 alpha .\n",
    "dk1 F 0 0 11 10 0 /srv/r0 .\n",
    "dk1 F 0 2 1 0 0 /srv/r0 .\n",
    "dk1 F 0 2 0 1 0 /srv/r0 .\n",
    "dk1 G 0 0000000000000000 .\n",
    "dk1 G 0 000000000000001 .\n",
    "dk1 G 0 00000000000000001 .\n",
    "dk1 G 0 00C0FFEE00C0FFEE .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 a%2f .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 %41 .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 a%2 .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 % .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 %00 .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 %2F .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 %2Da .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 . .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 .. .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 1 0 alpha .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 1 0 %2D .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 - .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 -1 1 0 0 alpha .\n",
    "dk1 S 0 0 0000000000000001 10 0 1 1 1 0 0 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa .\n",
    "dk1 N 8 0000000000000001 0 0 alpha .\n",
    "dk1 N 0 0000000000000000 0 0 alpha .\n",
    "dk1 N 0 0000000000000001 1 0 alpha .\n",
    "dk1 N 0 0000000000000001 1 1 - .\n",
    "dk1 N 0 0000000000000001 0 0 - .\n",
    "dk1 N 0 0000000000000001 2 0 - .\n",
    "dk1 N 0 0000000000000001 0 2 alpha .\n",
    "dk1 N 0 0000000000000001 0 0 .. .\n",
    "dk1 N 0 0 0000000000000001 0 0 alpha .\n",
    "dk1 N 0 0000000000000001 0 0 .\n",
    "dk1 E 8 17 1 .\n",
    "dk1 E 2 17 .\n",
    "dk1 E 2 17 1 2 .\n",
    "dk1 E 2 17 1\n",
    "dk1 E 2 17 1 .",
    "dk1 E 2 17 1 .\n ",
};

static bool diskline_test_same(const diskline *left, const diskline *right) {
    return memcmp(left, right, sizeof *left) == 0;
}

static bool diskline_test_roundtrip(ctest_t *test, const diskline *value) {
    core_str_t written;
    if (!core_buf_init(&test_buf, test_room, sizeof test_room)) {
        return false;
    }
    if (!diskline_write(&test_buf, value)) {
        return false;
    }
    written = core_buf_str(&test_buf);
    memset(&test_parsed, 0x5A, sizeof test_parsed);
    CHECK(test, diskline_read(written, &test_parsed));
    CHECK(test, diskline_test_same(value, &test_parsed));
    return true;
}

static void diskline_test_set_name(diskline *item, const char *text) {
    size_t length = strlen(text);
    item->name_len = (uint8_t)(length & UINT8_MAX);
    memcpy(item->name, text, length);
}

static void diskline_test_set_path(diskline *item, const char *text) {
    size_t length = strlen(text);
    item->path_len = (uint8_t)(length & UINT8_MAX);
    memcpy(item->path, text, length);
}

static void diskline_test_make_longest(diskline *item) {
    memset(item, 0, sizeof *item);
    item->kind = DISKLINE_SIZE;
    item->root = DISKLINE_ROOT_MAX;
    item->state = DISKLINE_STATE_DEPTH;
    item->number = UINT64_MAX;
    item->bytes = UINT64_MAX;
    item->rebuild = UINT64_MAX;
    item->entries = UINT64_MAX;
    item->newest_us = INT64_MAX;
    item->took_ms = UINT32_MAX;
    item->hidden = 0;
    item->cut = 1;
    item->name_len = DISKLINE_NAME_MAX;
    memset(item->name, 0x01, DISKLINE_NAME_MAX);
}

static void diskline_test_examples_match(ctest_t *test) {
    diskline item;
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_FREE;
    item.free_bytes = 53687091200ULL;
    item.size_bytes = 107374182400ULL;
    item.floor_bytes = 10737418240ULL;
    diskline_test_set_path(&item, "/srv/r0");
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), example_free);

    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_SIZE;
    item.root = 1;
    item.number = 0x00c0ffee00c0ffeeULL;
    item.bytes = 4096;
    item.entries = 1;
    item.newest_us = 1700000000123456;
    item.took_ms = 12;
    diskline_test_set_name(&item, "build-output");
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), example_size);
}

static void diskline_test_more_examples(ctest_t *test) {
    diskline item;
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_SIZE;
    item.root = 1;
    item.number = 0x00c0ffee00c0ffeeULL;
    item.bytes = 4096;
    item.entries = 1;
    item.newest_us = 1700000000123456;
    item.took_ms = 12;
    item.hidden = 1;
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), example_hidden);

    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_GONE;
    item.root = 1;
    item.number = 0x00c0ffee00c0ffeeULL;
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), example_gone);

    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_END;
    item.root = 2;
    item.folders = 17;
    item.done = 1;
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), example_end);
}

static void diskline_test_found_folder(ctest_t *test) {
    diskline item;
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_FOUND;
    item.root = 1;
    item.number = 0x00c0ffee00c0ffeeULL;
    item.cut = 1;
    diskline_test_set_name(&item, " made\nup");
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), example_found);

    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_FOUND;
    item.number = 1;
    item.hidden = 1;
    CHECK(test, diskline_test_roundtrip(test, &item));

    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_FOUND;
    item.root = DISKLINE_ROOT_MAX;
    item.number = UINT64_MAX;
    item.name_len = DISKLINE_NAME_MAX;
    memset(item.name, 0xFF, DISKLINE_NAME_MAX);
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_U64(test, core_buf_len(&test_buf), DISKLINE_LONGEST_FOUND);
}

static void diskline_test_bounds_free_and_end(ctest_t *test) {
    diskline item;
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_FREE;
    item.size_bytes = 1;
    diskline_test_set_path(&item, "/srv/r0");
    CHECK(test, diskline_test_roundtrip(test, &item));

    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_FREE;
    item.root = DISKLINE_ROOT_MAX;
    item.state = DISKLINE_STATE_UNREAD;
    item.floor_bytes = UINT64_MAX;
    diskline_test_set_path(&item, "/srv/r7");
    CHECK(test, diskline_test_roundtrip(test, &item));

    item.state = DISKLINE_STATE_WHOLE;
    item.free_bytes = UINT64_MAX;
    item.size_bytes = UINT64_MAX;
    CHECK(test, diskline_test_roundtrip(test, &item));

    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_END;
    CHECK(test, diskline_test_roundtrip(test, &item));
    item.root = DISKLINE_ROOT_MAX;
    item.folders = UINT32_MAX;
    item.done = 1;
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_U64(test, core_buf_len(&test_buf), DISKLINE_LONGEST_END);
}

static void diskline_test_bounds_size_and_gone(ctest_t *test) {
    diskline item;
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_SIZE;
    item.number = 1;
    item.name_len = 1;
    item.name[0] = '-';
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK(test, core_str_find(core_buf_str(&test_buf), core_str_from_cstr("%2D .\n")) != CORE_NPOS);

    diskline_test_make_longest(&item);
    CHECK(test, diskline_test_roundtrip(test, &item));
    CHECK_EQ_U64(test, core_buf_len(&test_buf), DISKLINE_MAX);

    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_GONE;
    item.number = 1;
    CHECK(test, diskline_test_roundtrip(test, &item));
    item.root = DISKLINE_ROOT_MAX;
    item.number = UINT64_MAX;
    CHECK(test, diskline_test_roundtrip(test, &item));
}

static void diskline_test_refused_table(ctest_t *test) {
    size_t count = sizeof refused_lines / sizeof refused_lines[0];
    memset(&test_zero, 0, sizeof test_zero);
    for (size_t index = 0; index < count; index++) {
        core_str_t input = core_str_from_cstr(refused_lines[index]);
        memset(&test_parsed, 0xA5, sizeof test_parsed);
        CHECK(test, !diskline_read(input, &test_parsed));
        CHECK(test, diskline_test_same(&test_parsed, &test_zero));
    }
}

static void diskline_test_check_single_cuts(ctest_t *test, core_str_t line) {
    for (size_t cut = 0; cut <= line.len; cut++) {
        core_str_t left = {line.ptr, cut};
        core_str_t right = {line.ptr + cut, line.len - cut};
        if (cut < line.len) {
            CHECK(test, !diskline_read(left, &test_parsed));
        }
        if (cut > 0) {
            CHECK(test, !diskline_read(right, &test_parsed));
        }
    }
}

static void diskline_test_single_cuts(ctest_t *test) {
    const char *const items[] = {
        example_free,
        example_size,
        example_hidden,
        example_found,
        example_gone,
        example_end,
    };
    for (size_t index = 0; index < sizeof items / sizeof items[0]; index++) {
        diskline_test_check_single_cuts(test, core_str_from_cstr(items[index]));
    }
    diskline_test_make_longest(&test_written);
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    CHECK(test, diskline_write(&test_buf, &test_written));
    diskline_test_check_single_cuts(test, core_buf_str(&test_buf));
}

static size_t diskline_test_scan_chunk(ctest_t *test, core_str_t chunk, core_str_t first, core_str_t second) {
    core_str_t rest = chunk;
    core_str_t piece = {NULL, 0};
    size_t accepted = 0;
    while (diskline_next(&rest, &piece)) {
        if (diskline_read(piece, &test_parsed)) {
            CHECK(test, core_str_eq(piece, first) || core_str_eq(piece, second));
            accepted++;
        }
    }
    return accepted;
}

static void diskline_test_pair_cuts(ctest_t *test) {
    core_str_t first = core_str_from_cstr(example_free);
    core_str_t second = core_str_from_cstr(example_size);
    size_t total = first.len + second.len;
    memcpy(test_pair, first.ptr, first.len);
    memcpy(test_pair + first.len, second.ptr, second.len);
    for (size_t cut = 0; cut <= total; cut++) {
        bool between = cut == 0u || cut == first.len || cut == total;
        size_t accepted = diskline_test_scan_chunk(test, (core_str_t){test_pair, cut}, first, second);
        accepted += diskline_test_scan_chunk(test, (core_str_t){test_pair + cut, total - cut}, first, second);
        CHECK_EQ_U64(test, accepted, between ? 2u : 1u);
    }
}

static void diskline_test_long_line_skipped(ctest_t *test) {
    core_str_t first = core_str_from_cstr(example_gone);
    core_str_t second = core_str_from_cstr(example_end);
    size_t pos = 0;
    memcpy(test_long_chunk + pos, first.ptr, first.len);
    pos += first.len;
    memset(test_long_chunk + pos, 'x', 300);
    pos += 300;
    test_long_chunk[pos++] = '\n';
    memcpy(test_long_chunk + pos, second.ptr, second.len);
    pos += second.len;
    core_str_t rest = {test_long_chunk, pos};
    core_str_t piece = {NULL, 0};
    CHECK(test, diskline_next(&rest, &piece));
    CHECK(test, diskline_read(piece, &test_parsed));
    CHECK_EQ_I64(test, test_parsed.kind, DISKLINE_GONE);
    CHECK(test, diskline_next(&rest, &piece));
    CHECK_EQ_U64(test, piece.len, 301u);
    CHECK(test, !diskline_read(piece, &test_parsed));
    CHECK(test, diskline_next(&rest, &piece));
    CHECK(test, diskline_read(piece, &test_parsed));
    CHECK_EQ_I64(test, test_parsed.kind, DISKLINE_END);
    CHECK(test, !diskline_next(&rest, &piece));
}

static void diskline_test_writer_refuses(ctest_t *test, const diskline *bad) {
    size_t saved = core_buf_len(&test_buf);
    CHECK(test, !diskline_write(&test_buf, bad));
    CHECK_EQ_U64(test, core_buf_len(&test_buf), saved);
    CHECK(test, !core_buf_overflow(&test_buf));
}

static void diskline_test_writer_refuses_a_ninth_place(ctest_t *test) {
    diskline item;
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_END;
    item.root = DISKLINE_ROOT_MAX + 1;
    diskline_test_writer_refuses(test, &item);
}

static void diskline_test_writer_invalid_values(ctest_t *test) {
    diskline item;
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_END;
    item.folders = 5;
    CHECK(test, diskline_write(&test_buf, &item));
    item.done = 2;
    diskline_test_writer_refuses(test, &item);
    item.done = 0;
    item.kind = DISKLINE_NONE;
    diskline_test_writer_refuses(test, &item);
    item.kind = DISKLINE_FREE;
    diskline_test_set_path(&item, "/srv/r0");
    item.root = 8;
    item.size_bytes = 10;
    diskline_test_writer_refuses(test, &item);
    item.root = 0;
    item.state = DISKLINE_STATE_TIME;
    diskline_test_writer_refuses(test, &item);
    item.state = DISKLINE_STATE_WHOLE;
    item.free_bytes = 11;
    diskline_test_writer_refuses(test, &item);
    item.state = DISKLINE_STATE_UNREAD;
    item.free_bytes = 0;
    item.size_bytes = 1;
    diskline_test_writer_refuses(test, &item);
}

static void diskline_test_writer_invalid_size(ctest_t *test) {
    diskline item;
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_SIZE;
    diskline_test_set_name(&item, "ok");
    diskline_test_writer_refuses(test, &item);
    item.number = 1;
    item.bytes = 5;
    item.rebuild = 6;
    diskline_test_writer_refuses(test, &item);
    item.rebuild = 0;
    item.newest_us = -1;
    diskline_test_writer_refuses(test, &item);
    item.newest_us = 0;
    diskline_test_set_name(&item, ".");
    diskline_test_writer_refuses(test, &item);
    diskline_test_set_name(&item, "..");
    diskline_test_writer_refuses(test, &item);
    diskline_test_set_name(&item, "a/b");
    diskline_test_writer_refuses(test, &item);
    item.hidden = 1;
    diskline_test_set_name(&item, "x");
    diskline_test_writer_refuses(test, &item);
}

static void diskline_test_writer_room_short(ctest_t *test) {
    diskline item;
    size_t needed = strlen(example_end);
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_END;
    item.root = 2;
    item.folders = 17;
    item.done = 1;
    CHECK(test, core_buf_init(&test_buf, test_second_room, needed));
    diskline_test_writer_refuses(test, &item);
    CHECK(test, core_buf_init(&test_buf, test_second_room, needed + 1u));
    CHECK(test, diskline_write(&test_buf, &item));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), example_end);
}

static void diskline_test_writer_numbers(ctest_t *test) {
    diskline item;
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_GONE;
    item.root = 8;
    item.number = 1;
    diskline_test_writer_refuses(test, &item);
    item.root = 0;
    item.number = 0;
    diskline_test_writer_refuses(test, &item);
    item.kind = DISKLINE_FOUND;
    diskline_test_set_name(&item, "ok");
    diskline_test_writer_refuses(test, &item);
}

static void diskline_test_writer_names(ctest_t *test) {
    diskline item;
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    memset(&item, 0, sizeof item);
    item.kind = DISKLINE_SIZE;
    item.number = 1;
    item.hidden = 1;
    item.cut = 1;
    diskline_test_writer_refuses(test, &item);
    item.hidden = 0;
    item.cut = 0;
    item.name_len = DISKLINE_NAME_MAX + 1u;
    diskline_test_writer_refuses(test, &item);
    item.name_len = 0;
    diskline_test_writer_refuses(test, &item);
    item.name_len = 2;
    item.name[0] = 'a';
    item.name[1] = 0;
    diskline_test_writer_refuses(test, &item);
}

CTEST_SUITE(
    "diskline",
    {"examples_match", diskline_test_examples_match},
    {"more_examples", diskline_test_more_examples},
    {"found_folder", diskline_test_found_folder},
    {"bounds_free_and_end", diskline_test_bounds_free_and_end},
    {"bounds_size_and_gone", diskline_test_bounds_size_and_gone},
    {"refused_table", diskline_test_refused_table},
    {"single_cuts", diskline_test_single_cuts},
    {"pair_cuts", diskline_test_pair_cuts},
    {"long_line_skipped", diskline_test_long_line_skipped},
    {"writer_refuses_a_ninth_place", diskline_test_writer_refuses_a_ninth_place},
    {"writer_invalid_values", diskline_test_writer_invalid_values},
    {"writer_invalid_size", diskline_test_writer_invalid_size},
    {"writer_room_short", diskline_test_writer_room_short},
    {"writer_numbers", diskline_test_writer_numbers},
    {"writer_names", diskline_test_writer_names})
