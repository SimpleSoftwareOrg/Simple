#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_copybook.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"

enum { TORN = 60 };

static copybook_source g_source;
static walk_model_answer g_full;
static walk_model_answer g_part;
static rawfile g_file;
static rawfile_guard g_guard;
static rawfile_opened g_opened;

static rawfile_rc open_from(rawfile_place place, bool read_only, walk_model_answer *answer) {
    rawfile_open_args args = fixture_args(&g_guard, NULL);
    g_guard.poisoned = false;
    args.begin = place;
    args.read_only = read_only;
    args.visit = walk_model_visit;
    args.context = answer;
    memset(answer, 0, sizeof *answer);
    answer->image = &g_source.image;
    return rawfile_open(&g_file, &args, &g_opened);
}

static uint32_t seen_before(uint64_t offset) {
    uint32_t count = 0;
    while (count < g_full.count && g_full.seen[count].offset < offset) count++;
    return count;
}

static bool meets_the_rest(uint32_t groups, bool read_only) {
    uint32_t skipped = seen_before(copybook_end(&g_source, groups));
    if (open_from(g_source.places[groups - 1u], read_only, &g_part) != RAWFILE_OK) return false;
    if (g_part.wrong_bytes != 0 || g_part.count != g_full.count - skipped) return false;
    if (memcmp(g_part.seen, g_full.seen + skipped, g_part.count * sizeof g_part.seen[0]) != 0) return false;
    if (g_opened.records != g_part.count || g_opened.groups != g_source.count - groups) return false;
    return g_opened.end == g_source.image.size && rawfile_synced_end(&g_file) == g_source.image.size;
}

static void t_a_walk_from_every_group_meets_the_same_records_as_a_full_walk(ctest_t *test) {
    CHECK(test, copybook_mixed(&g_source) && copybook_put(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, open_from((rawfile_place){0, 0, 0}, true, &g_full), RAWFILE_OK);
    CHECK_EQ_U64(test, g_full.count, 22);
    for (uint32_t groups = 1; groups <= g_source.count; groups++) {
        CHECK(test, meets_the_rest(groups, true));
        CHECK(test, meets_the_rest(groups, false));
    }
    CHECK(test, copybook_file_is(&g_source, g_source.image.size));
}

static void t_a_file_goes_on_with_the_next_number_from_every_place(ctest_t *test) {
    for (uint32_t groups = 1; groups <= 5; groups++) {
        CHECK(test, copybook_small(&g_source, 5) && copybook_put(&g_source, g_source.image.size));
        CHECK_EQ_U64(test, open_from(g_source.places[groups - 1u], false, &g_part), RAWFILE_OK);
        CHECK_EQ_U64(test, fixture_commit(&g_file, 6, 1), RAWFILE_OK);
        CHECK(test, walk_model_group(&g_source.image, 1, FIXTURE_LEN));
        CHECK(test, copybook_file_is(&g_source, g_source.image.size));
    }
}

static bool refused(rawfile_place place) {
    bool closed = true;
    for (uint32_t index = 0; index < 2; index++) {
        closed = closed && open_from(place, index == 0, &g_part) == RAWFILE_PLACE && !rawfile_is_open(&g_file);
        closed = closed && g_part.count == 0 && g_opened.groups == 0 && !g_guard.poisoned;
    }
    return closed && copybook_file_is(&g_source, g_source.image.size) && !fixture_exists(copybook_side_name());
}

static void t_a_wrong_place_is_refused(ctest_t *test) {
    rawfile_place right;
    uint32_t wrong = 0;
    CHECK(test, copybook_mixed(&g_source) && copybook_put(&g_source, g_source.image.size));
    right = g_source.places[2];
    wrong += refused((rawfile_place){right.offset, right.group + 1u, right.crc});
    wrong += refused((rawfile_place){right.offset, right.group - 1u, right.crc});
    wrong += refused((rawfile_place){right.offset, 0, right.crc});
    CHECK_EQ_U64(test, wrong, 3);
    wrong += refused((rawfile_place){right.offset, right.group, right.crc ^ 1u});
    wrong += refused((rawfile_place){right.offset, right.group, 0});
    CHECK_EQ_U64(test, wrong, 5);
    wrong += refused((rawfile_place){0, right.group, right.crc});
    wrong += refused((rawfile_place){0, 0, right.crc});
    wrong += refused((rawfile_place){0, right.group, 0});
    CHECK_EQ_U64(test, wrong, 8);
    wrong += refused((rawfile_place){g_source.places[1].offset, right.group, right.crc});
    wrong += refused((rawfile_place){g_source.image.size, right.group, right.crc});
    wrong += refused((rawfile_place){g_source.image.size - RAWFILE_COMMIT_BYTES + 8u, right.group, right.crc});
    wrong += refused((rawfile_place){UINT64_MAX, right.group, right.crc});
    CHECK_EQ_U64(test, wrong, 12);
    CHECK_EQ_U64(test, open_from(right, false, &g_part), RAWFILE_OK);
}

static void t_an_offset_inside_a_group_is_refused(ctest_t *test) {
    rawfile_place right;
    rawfile_record record;
    uint32_t start;
    uint32_t right_ones = 0;
    CHECK(test, copybook_small(&g_source, 3) && copybook_put(&g_source, g_source.image.size));
    right = g_source.places[1];
    for (uint32_t offset = 1; offset < g_source.image.size; offset++) {
        if (offset != right.offset) right_ones += !refused((rawfile_place){offset, right.group, right.crc});
    }
    CHECK_EQ_U64(test, right_ones, 0);
    start = copybook_end(&g_source, 1);
    CHECK(test, rawfile_parse(g_source.image.bytes + start, FIXTURE_EVENT_BYTES, start, &record));
    CHECK(test, refused((rawfile_place){start, right.group, record.crc}));
}

static void put_number(unsigned char *bytes, uint64_t value) {
    for (uint32_t index = 0; index < 8; index++) bytes[index] = (value >> (8u * index)) & 0xFFu;
}

static uint32_t crc_of(const unsigned char *record) {
    return rawfile_crc32c(record + 4, RAWFILE_COMMIT_BYTES - 4);
}

static void t_a_commit_of_another_file_is_no_place(ctest_t *test) {
    unsigned char *commit;
    rawfile_place place;
    CHECK(test, copybook_small(&g_source, 3));
    place = g_source.places[2];
    commit = g_source.image.bytes + place.offset;
    put_number(commit + 32, g_source.image.value + 1u);
    CHECK(test, rawfile_seal(commit, RAWFILE_COMMIT_BYTES));
    place.crc = crc_of(commit);
    CHECK(test, copybook_put(&g_source, g_source.image.size));
    CHECK(test, refused(place));
}

static void t_a_damaged_commit_is_no_place(ctest_t *test) {
    rawfile_place place;
    uint32_t wrong = 0;
    CHECK(test, copybook_small(&g_source, 3));
    place = g_source.places[1];
    for (uint32_t index = 0; index < RAWFILE_COMMIT_BYTES; index++) {
        g_source.image.bytes[place.offset + index] ^= 1u;
        CHECK(test, copybook_put(&g_source, g_source.image.size));
        wrong += refused(place);
        g_source.image.bytes[place.offset + index] ^= 1u;
    }
    CHECK_EQ_U64(test, wrong, RAWFILE_COMMIT_BYTES);
    CHECK(test, copybook_put(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, open_from(place, false, &g_part), RAWFILE_OK);
}

static void t_a_record_with_the_bytes_of_a_commit_is_no_place(ctest_t *test) {
    unsigned char *commit;
    rawfile_place place;
    CHECK(test, copybook_small(&g_source, 3));
    place = g_source.places[2];
    commit = g_source.image.bytes + place.offset;
    commit[10] = RAWFILE_OPEN;
    commit[12] = 24;
    CHECK(test, rawfile_seal(commit, RAWFILE_COMMIT_BYTES));
    place.crc = crc_of(commit);
    CHECK(test, copybook_put(&g_source, g_source.image.size));
    CHECK(test, refused(place));
}

static void t_a_place_in_a_missing_file_creates_nothing(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 1) && fixture_start());
    CHECK_EQ_U64(test, open_from(g_source.places[0], false, &g_part), RAWFILE_PLACE);
    CHECK_EQ_U64(test, open_from(g_source.places[0], true, &g_part), RAWFILE_MISSING);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
    CHECK(test, !fixture_exists(fixture_name()));
    CHECK_EQ_U64(test, open_from((rawfile_place){0, 0, 0}, false, &g_part), RAWFILE_OK);
}

static void t_a_bad_header_is_damage_also_with_a_place(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 2) && copybook_put(&g_source, g_source.image.size));
    CHECK(test, fixture_flip(33));
    CHECK_EQ_U64(test, open_from(g_source.places[1], false, &g_part), RAWFILE_CORRUPT);
}

static void t_the_older_part_is_not_looked_at(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 4) && copybook_put(&g_source, g_source.image.size));
    CHECK(test, fixture_flip(RAWFILE_HEADER_BYTES + 50));
    CHECK_EQ_U64(test, open_from(g_source.places[0], false, &g_part), RAWFILE_OK);
    CHECK_EQ_U64(test, open_from((rawfile_place){0, 0, 0}, false, &g_part), RAWFILE_CORRUPT);
    CHECK(test, copybook_put(&g_source, g_source.image.size));
    CHECK(test, fixture_flip(copybook_end(&g_source, 1) + 50));
    CHECK_EQ_U64(test, open_from(g_source.places[0], false, &g_part), RAWFILE_CORRUPT);
}

static void t_a_place_does_not_know_the_records_of_its_group(ctest_t *test) {
    rawfile_place old;
    uint64_t records = 0;
    CHECK(test, copybook_small(&g_source, 3) && copybook_put(&g_source, g_source.image.size));
    old = g_source.places[2];
    CHECK_EQ_U64(test, open_from(g_source.places[1], false, &g_part), RAWFILE_OK);
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, 2), &records), RAWFILE_OK);
    CHECK_EQ_U64(test, open_from(old, false, &g_part), RAWFILE_PLACE);
    CHECK_EQ_U64(test, open_from(g_source.places[1], false, &g_part), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 99, 1), RAWFILE_OK);
    CHECK(test, !copybook_file_is(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, open_from(old, false, &g_part), RAWFILE_OK);
}

static void t_a_torn_tail_behind_a_place_is_saved_and_cut(ctest_t *test) {
    uint32_t end;
    CHECK(test, copybook_small(&g_source, 4));
    end = copybook_end(&g_source, 3);
    for (uint32_t groups = 1; groups <= 3; groups++) {
        CHECK(test, copybook_put(&g_source, end + TORN));
        CHECK(test, side_snapshot(fixture_port(), fixture_name()));
        CHECK_EQ_U64(test, open_from(g_source.places[groups - 1u], false, &g_part), RAWFILE_OK);
        CHECK_EQ_U64(test, g_opened.torn_bytes, TORN);
        CHECK(test, g_opened.saved && copybook_file_is(&g_source, end));
        CHECK(test, side_keeps_every_byte(fixture_port(), fixture_name(), copybook_side_name()));
    }
}

CTEST_SUITE("rawfile_begin",
            {"a_walk_from_every_group_meets_the_same_records_as_a_full_walk",
             t_a_walk_from_every_group_meets_the_same_records_as_a_full_walk},
            {"a_file_goes_on_with_the_next_number_from_every_place",
             t_a_file_goes_on_with_the_next_number_from_every_place},
            {"a_wrong_place_is_refused", t_a_wrong_place_is_refused},
            {"an_offset_inside_a_group_is_refused", t_an_offset_inside_a_group_is_refused},
            {"a_commit_of_another_file_is_no_place", t_a_commit_of_another_file_is_no_place},
            {"a_damaged_commit_is_no_place", t_a_damaged_commit_is_no_place},
            {"a_record_with_the_bytes_of_a_commit_is_no_place", t_a_record_with_the_bytes_of_a_commit_is_no_place},
            {"a_place_in_a_missing_file_creates_nothing", t_a_place_in_a_missing_file_creates_nothing},
            {"a_bad_header_is_damage_also_with_a_place", t_a_bad_header_is_damage_also_with_a_place},
            {"the_older_part_is_not_looked_at", t_the_older_part_is_not_looked_at},
            {"a_place_does_not_know_the_records_of_its_group", t_a_place_does_not_know_the_records_of_its_group},
            {"a_torn_tail_behind_a_place_is_saved_and_cut", t_a_torn_tail_behind_a_place_is_saved_and_cut})
