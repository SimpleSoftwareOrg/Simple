#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_copybook.h"

enum { TAIL_GROUPS = 3 };

static copybook_source g_source;
static walk_model_answer g_walked;
static walk_model_answer g_read;
static rawfile g_file;
static rawfile_guard g_guard;
static rawfile_reader g_reader;
static rawfile_opened g_opened;

static rawfile_open_args args_into(walk_model_answer *answer) {
    rawfile_open_args args = fixture_args(&g_guard, NULL);
    g_guard.poisoned = false;
    args.read_only = true;
    args.visit = walk_model_visit;
    args.context = answer;
    memset(answer, 0, sizeof *answer);
    answer->image = &g_source.image;
    return args;
}

static rawfile_rc reader_from(rawfile_place place) {
    rawfile_open_args args = args_into(&g_read);
    args.begin = place;
    return rawfile_reader_open(&g_reader, &g_file, &args);
}

static rawfile_rc walk_whole(void) {
    static rawfile walked;
    rawfile_open_args args = args_into(&g_walked);
    return rawfile_open(&walked, &args, &g_opened);
}

static rawfile_rc read_to(uint64_t end) {
    bool found = true;
    rawfile_rc result = RAWFILE_OK;
    while (result == RAWFILE_OK && found) result = rawfile_reader_next(&g_reader, end, &found);
    return result;
}

static bool same_records(void) {
    if (g_read.wrong_bytes != 0 || g_read.count != g_walked.count) return false;
    return memcmp(g_read.seen, g_walked.seen, g_read.count * sizeof g_read.seen[0]) == 0;
}

static bool same_place(const rawfile_place *left, const rawfile_place *right) {
    return left->offset == right->offset && left->group == right->group && left->crc == right->crc;
}

static void t_each_call_reads_one_group_and_names_its_place(ctest_t *test) {
    CHECK(test, copybook_mixed(&g_source) && copybook_put(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, walk_whole(), RAWFILE_OK);
    CHECK_EQ_U64(test, reader_from((rawfile_place){0, 0, 0}), RAWFILE_OK);
    for (uint32_t group = 0; group < g_source.count; group++) {
        bool found = false;
        CHECK_EQ_U64(test, rawfile_reader_next(&g_reader, g_source.image.size, &found), RAWFILE_OK);
        CHECK(test, found && same_place(&g_reader.place, &g_source.places[group]));
        CHECK_EQ_U64(test, rawfile_synced_end(&g_file), copybook_end(&g_source, group + 1u));
    }
    CHECK(test, same_records());
    CHECK_EQ_U64(test, read_to(g_source.image.size), RAWFILE_OK);
    CHECK_EQ_U64(test, g_reader.opened.records, g_walked.count);
}

static void t_a_place_of_the_reader_begins_a_walk_and_a_reader(ctest_t *test) {
    CHECK(test, copybook_mixed(&g_source) && copybook_put(&g_source, g_source.image.size));
    for (uint32_t groups = 1; groups <= g_source.count; groups++) {
        rawfile_place place = g_source.places[groups - 1u];
        rawfile_open_args args = args_into(&g_walked);
        static rawfile walked;
        args.begin = place;
        CHECK_EQ_U64(test, rawfile_open(&walked, &args, &g_opened), RAWFILE_OK);
        CHECK_EQ_U64(test, reader_from(place), RAWFILE_OK);
        CHECK(test, same_place(&g_reader.place, &place));
        CHECK(test, read_to(g_source.image.size) == RAWFILE_OK && same_records());
    }
}

static uint32_t groups_before(uint32_t bytes) {
    uint32_t groups = 0;
    while (groups < g_source.count && copybook_end(&g_source, groups + 1u) <= bytes) groups++;
    return groups;
}

static bool only_whole_groups(uint32_t end) {
    uint32_t groups = groups_before(end);
    if (!copybook_put(&g_source, g_source.image.size) || reader_from((rawfile_place){0, 0, 0}) != RAWFILE_OK) return false;
    if (read_to(end) != RAWFILE_OK || g_reader.opened.groups != groups) return false;
    if (g_reader.start != copybook_end(&g_source, groups) || !rawfile_is_open(&g_file)) return false;
    return read_to(g_source.image.size) == RAWFILE_OK && g_reader.opened.groups == g_source.count && same_records();
}

static void t_an_end_at_any_byte_gives_the_whole_groups_before_it(ctest_t *test) {
    uint32_t wrong = 0;
    CHECK(test, copybook_small(&g_source, 5) && copybook_put(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, walk_whole(), RAWFILE_OK);
    for (uint32_t end = RAWFILE_HEADER_BYTES; end <= g_source.image.size; end++) wrong += !only_whole_groups(end);
    CHECK_EQ_U64(test, wrong, 0);
}

static bool grows_with_the_file(uint32_t torn) {
    if (!copybook_put(&g_source, RAWFILE_HEADER_BYTES) || reader_from((rawfile_place){0, 0, 0}) != RAWFILE_OK) return false;
    for (uint32_t size = RAWFILE_HEADER_BYTES; size < g_source.image.size; size += torn) {
        if (!copybook_put(&g_source, size) || read_to(size) != RAWFILE_OK) return false;
    }
    if (!copybook_put(&g_source, g_source.image.size)) return false;
    return read_to(g_source.image.size) == RAWFILE_OK && g_reader.opened.groups == g_source.count && same_records();
}

static void t_a_file_that_grows_by_any_step_is_read_whole(ctest_t *test) {
    uint32_t wrong = 0;
    CHECK(test, copybook_small(&g_source, 5) && copybook_put(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, walk_whole(), RAWFILE_OK);
    for (uint32_t step = 1; step <= TAIL_GROUPS * COPYBOOK_SMALL_BYTES; step++) wrong += !grows_with_the_file(step);
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_a_shorter_file_is_said_and_the_reader_goes_on_later(ctest_t *test) {
    bool found = true;
    CHECK(test, copybook_small(&g_source, 5) && copybook_put(&g_source, copybook_end(&g_source, 2)));
    CHECK_EQ_U64(test, reader_from((rawfile_place){0, 0, 0}), RAWFILE_OK);
    CHECK_EQ_U64(test, read_to(copybook_end(&g_source, 2)), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_reader_next(&g_reader, g_source.image.size, &found), RAWFILE_IO);
    CHECK(test, !found && rawfile_is_open(&g_file) && g_reader.opened.groups == 2);
    CHECK(test, copybook_put(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, read_to(g_source.image.size), RAWFILE_OK);
    CHECK_EQ_U64(test, g_reader.opened.groups, 5);
    CHECK_EQ_U64(test, rawfile_reader_next(&g_reader, copybook_end(&g_source, 4), &found), RAWFILE_PLACE);
}

static void t_wrong_calls_are_refused(ctest_t *test) {
    rawfile_open_args args = args_into(&g_read);
    bool found = true;
    CHECK(test, copybook_small(&g_source, 2) && copybook_put(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, rawfile_reader_open(NULL, &g_file, &args), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_reader_open(&g_reader, NULL, &args), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_reader_open(&g_reader, &g_file, NULL), RAWFILE_ARG);
    args.read_only = false;
    CHECK_EQ_U64(test, rawfile_reader_open(&g_reader, &g_file, &args), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_reader_next(&g_reader, g_source.image.size, &found), RAWFILE_CLOSED);
    CHECK_EQ_U64(test, rawfile_reader_next(NULL, 0, &found), RAWFILE_ARG);
    CHECK_EQ_U64(test, reader_from((rawfile_place){g_source.places[0].offset, 2, g_source.places[0].crc}), RAWFILE_PLACE);
    CHECK_EQ_U64(test, rawfile_reader_next(&g_reader, g_source.image.size, &found), RAWFILE_CLOSED);
    CHECK_EQ_U64(test, reader_from((rawfile_place){0, 0, 0}), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_reader_next(&g_reader, g_source.image.size, NULL), RAWFILE_ARG);
}

CTEST_SUITE("rawfile_reader",
            {"each_call_reads_one_group_and_names_its_place", t_each_call_reads_one_group_and_names_its_place},
            {"a_place_of_the_reader_begins_a_walk_and_a_reader", t_a_place_of_the_reader_begins_a_walk_and_a_reader},
            {"an_end_at_any_byte_gives_the_whole_groups_before_it", t_an_end_at_any_byte_gives_the_whole_groups_before_it},
            {"a_file_that_grows_by_any_step_is_read_whole", t_a_file_that_grows_by_any_step_is_read_whole},
            {"a_shorter_file_is_said_and_the_reader_goes_on_later", t_a_shorter_file_is_said_and_the_reader_goes_on_later},
            {"wrong_calls_are_refused", t_wrong_calls_are_refused})
