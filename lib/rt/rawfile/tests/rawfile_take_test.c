#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_copybook.h"

enum { NUMBER_AT = 24, VALUE_AT = 32, RECORDS_AT = 20, BYTES_AT = 16, GROUP = COPYBOOK_SMALL_BYTES };

static copybook_source g_source;
static copybook_source g_other;
static rawfile g_file;
static rawfile_guard g_guard;
static unsigned char g_bytes[4096];
static _Alignas(8) unsigned char g_wide[2 * FIXTURE_GROUP_MAX];

static bool copy_in_pieces(uint32_t piece) {
    if (!copybook_begin(&g_source, &g_file, &g_guard)) return false;
    for (uint32_t from = 0; from < g_source.count; from += piece) {
        uint32_t until = from + piece < g_source.count ? from + piece : g_source.count;
        if (copybook_take(&g_file, &g_source, from, until) != RAWFILE_OK) return false;
        if (!copybook_file_is(&g_source, copybook_end(&g_source, until))) return false;
        if (rawfile_synced_end(&g_file) != copybook_end(&g_source, until)) return false;
    }
    return rawfile_is_open(&g_file);
}

static void t_a_copy_taken_group_by_group_has_the_same_bytes(ctest_t *test) {
    rawfile_opened opened;
    CHECK(test, copybook_mixed(&g_source));
    for (uint32_t piece = 1; piece <= g_source.count; piece++) {
        CHECK(test, copy_in_pieces(piece));
        CHECK_EQ_U64(test, copybook_open(&g_file, &g_guard, &opened), RAWFILE_OK);
        CHECK_EQ_U64(test, opened.groups, g_source.count);
        CHECK_EQ_U64(test, opened.torn_bytes, 0);
    }
}

static void t_a_group_is_written_with_two_syncs(ctest_t *test) {
    uint64_t steps;
    uint64_t syncs;
    CHECK(test, copybook_small(&g_source, 5) && copybook_begin(&g_source, &g_file, &g_guard));
    steps = simfs_steps(fixture_fs());
    syncs = simfs_fsyncs(fixture_fs());
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 0, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_fsyncs(fixture_fs()) - syncs, 2);
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 1, 5), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_fsyncs(fixture_fs()) - syncs, 10);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()) - steps, 20);
}

static void t_a_copy_goes_on_with_the_next_number(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 3) && copy_in_pieces(2));
    CHECK_EQ_U64(test, fixture_commit(&g_file, 4, 1), RAWFILE_OK);
    CHECK(test, walk_model_group(&g_source.image, 1, FIXTURE_LEN));
    CHECK(test, copybook_file_is(&g_source, g_source.image.size));
}

static bool holds(uint32_t groups) {
    uint32_t end = copybook_end(&g_source, groups);
    return rawfile_is_open(&g_file) && rawfile_synced_end(&g_file) == end && copybook_file_is(&g_source, end);
}

static bool make_other(uint32_t groups) {
    if (!copybook_small(&g_other, groups)) return false;
    for (uint32_t index = 0; index < groups; index++) {
        unsigned char *commit = g_other.image.bytes + g_other.places[index].offset;
        commit[VALUE_AT] ^= 1u;
        if (!rawfile_seal(commit, RAWFILE_COMMIT_BYTES)) return false;
    }
    return copybook_places(&g_other);
}

static void t_a_group_of_another_file_is_refused(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 3) && make_other(3));
    CHECK(test, copybook_begin(&g_source, &g_file, &g_guard));
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_other, 0, 1), RAWFILE_REFUSED);
    CHECK(test, holds(0));
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 0, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_other, 1, 2), RAWFILE_REFUSED);
    memcpy(g_bytes, g_source.image.bytes + copybook_end(&g_source, 1), GROUP);
    memcpy(g_bytes + GROUP, g_other.image.bytes + copybook_end(&g_other, 2), GROUP);
    CHECK_EQ_U64(test, copybook_take_bytes(&g_file, g_bytes, 2 * GROUP), RAWFILE_REFUSED);
    CHECK(test, holds(1));
}

static void t_a_group_out_of_order_is_refused(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 5) && copybook_begin(&g_source, &g_file, &g_guard));
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 1, 2), RAWFILE_REFUSED);
    CHECK(test, holds(0));
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 0, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 1, 2), RAWFILE_REFUSED);
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 1, 3), RAWFILE_REFUSED);
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 3, 5), RAWFILE_REFUSED);
    memcpy(g_bytes, g_source.image.bytes + copybook_end(&g_source, 2), GROUP);
    memcpy(g_bytes + GROUP, g_source.image.bytes + copybook_end(&g_source, 4), GROUP);
    CHECK_EQ_U64(test, copybook_take_bytes(&g_file, g_bytes, 2 * GROUP), RAWFILE_REFUSED);
    memcpy(g_bytes + GROUP, g_bytes, GROUP);
    CHECK_EQ_U64(test, copybook_take_bytes(&g_file, g_bytes, 2 * GROUP), RAWFILE_REFUSED);
    CHECK(test, holds(2));
}

static void t_a_piece_that_ends_inside_a_group_is_refused_whole(ctest_t *test) {
    const unsigned char *start = g_source.image.bytes + RAWFILE_HEADER_BYTES;
    uint32_t taken = 0;
    CHECK(test, copybook_small(&g_source, 2) && copybook_begin(&g_source, &g_file, &g_guard));
    for (uint32_t count = 1; count < 2 * GROUP; count++) {
        if (count != GROUP) taken += copybook_take_bytes(&g_file, start, count) != RAWFILE_DAMAGED;
    }
    CHECK_EQ_U64(test, taken, 0);
    CHECK(test, holds(0));
    CHECK_EQ_U64(test, copybook_take_bytes(&g_file, start + FIXTURE_EVENT_BYTES, RAWFILE_COMMIT_BYTES), RAWFILE_DAMAGED);
    CHECK(test, holds(0));
}

static void t_a_changed_byte_is_refused(ctest_t *test) {
    uint32_t taken = 0;
    CHECK(test, copybook_small(&g_source, 2) && copybook_begin(&g_source, &g_file, &g_guard));
    memcpy(g_bytes, g_source.image.bytes + RAWFILE_HEADER_BYTES, 2 * GROUP);
    for (uint32_t index = 0; index < 2 * GROUP; index++) {
        g_bytes[index] ^= 0x10u;
        taken += copybook_take_bytes(&g_file, g_bytes, 2 * GROUP) != RAWFILE_DAMAGED;
        g_bytes[index] ^= 0x10u;
    }
    CHECK_EQ_U64(test, taken, 0);
    CHECK(test, holds(0));
    CHECK_EQ_U64(test, copybook_take_bytes(&g_file, g_bytes, 2 * GROUP), RAWFILE_OK);
}

static rawfile_rc take_with_commit(uint32_t place, uint32_t value) {
    unsigned char *commit = g_bytes + FIXTURE_EVENT_BYTES;
    memcpy(g_bytes, g_source.image.bytes + RAWFILE_HEADER_BYTES, GROUP);
    commit[place] = (unsigned char)value;
    if (!rawfile_seal(commit, RAWFILE_COMMIT_BYTES)) return RAWFILE_OK;
    return copybook_take_bytes(&g_file, g_bytes, GROUP);
}

static void t_a_commit_that_does_not_close_its_group_is_refused(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 1) && copybook_begin(&g_source, &g_file, &g_guard));
    CHECK_EQ_U64(test, take_with_commit(BYTES_AT, FIXTURE_EVENT_BYTES + 8), RAWFILE_DAMAGED);
    CHECK_EQ_U64(test, take_with_commit(BYTES_AT, 0), RAWFILE_DAMAGED);
    CHECK_EQ_U64(test, take_with_commit(RECORDS_AT, 2), RAWFILE_DAMAGED);
    CHECK_EQ_U64(test, take_with_commit(RECORDS_AT, 0), RAWFILE_DAMAGED);
    CHECK_EQ_U64(test, take_with_commit(NUMBER_AT, 0), RAWFILE_REFUSED);
    CHECK(test, holds(0));
    CHECK_EQ_U64(test, take_with_commit(NUMBER_AT, 1), RAWFILE_OK);
    CHECK(test, holds(1));
}

static uint32_t put_wide_group(uint32_t second_len) {
    static rawfile big;
    static unsigned char header[RAWFILE_HEADER_BYTES];
    rawfile_open_args args = fixture_args(&g_guard, NULL);
    rawfile_opened opened;
    uint32_t used = fixture_put_sized(g_wide, sizeof g_wide, 1, 32000);
    used += fixture_put_sized(g_wide + used, (uint32_t)sizeof g_wide - used, 2, second_len);
    args.group_max = FIXTURE_BIG_GROUP_MAX;
    g_guard.poisoned = false;
    if (!fixture_start() || rawfile_open(&big, &args, &opened) != RAWFILE_OK) return 0;
    if (rawfile_commit(&big, g_wide, used, sizeof g_wide) != RAWFILE_OK) return 0;
    if (!fixture_read(0, header, sizeof header)) return 0;
    if (!fixture_start() || !copybook_small(&g_source, 1)) return 0;
    memcpy(g_wide + used + VALUE_AT, g_source.image.bytes + NUMBER_AT, 8);
    if (!rawfile_seal(g_wide + used, RAWFILE_COMMIT_BYTES)) return 0;
    return used + RAWFILE_COMMIT_BYTES;
}

static void t_a_group_above_the_limit_of_the_file_is_refused(ctest_t *test) {
    uint32_t most = FIXTURE_GROUP_MAX - rawfile_event_bytes(RAWFILE_EVENT, 32000) - RAWFILE_EVENT_HEAD_AT - EV_HEAD_BYTES;
    uint32_t count = put_wide_group(most + 8);
    CHECK_EQ_U64(test, count, FIXTURE_GROUP_MAX + 8 + RAWFILE_COMMIT_BYTES);
    CHECK(test, copybook_begin(&g_source, &g_file, &g_guard));
    CHECK_EQ_U64(test, rawfile_take(&g_file, g_wide, count), RAWFILE_DAMAGED);
    CHECK(test, holds(0));
    count = put_wide_group(most);
    CHECK_EQ_U64(test, count, FIXTURE_GROUP_MAX + RAWFILE_COMMIT_BYTES);
    CHECK(test, copybook_begin(&g_source, &g_file, &g_guard));
    CHECK_EQ_U64(test, rawfile_take(&g_file, g_wide, count), RAWFILE_OK);
}

static bool take_in_visit(void *context, const rawfile_record *record) {
    *(rawfile_rc *)context = rawfile_take(&g_file, g_wide, record->size);
    return true;
}

static void t_take_needs_an_open_file_and_aligned_bytes(ctest_t *test) {
    rawfile_open_args args = fixture_args(&g_guard, NULL);
    rawfile_opened opened;
    rawfile_rc inside = RAWFILE_OK;
    CHECK(test, copybook_small(&g_source, 1) && copy_in_pieces(1));
    CHECK_EQ_U64(test, rawfile_take(NULL, g_wide, 0), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_take(&g_file, NULL, 0), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_take(&g_file, g_wide + 4, 112), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_take(&g_file, g_wide, 0), RAWFILE_OK);
    CHECK(test, holds(1));
    rawfile_close(&g_file);
    CHECK_EQ_U64(test, rawfile_take(&g_file, g_wide, 0), RAWFILE_CLOSED);
    args.visit = take_in_visit;
    args.context = &inside;
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, inside, RAWFILE_CLOSED);
    args.read_only = true;
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_take(&g_file, g_wide, 0), RAWFILE_CLOSED);
}

static bool goes_on_from(uint32_t kept) {
    rawfile_opened opened;
    if (!fixture_fault(SIMFS_FAULT_NONE, 0) || !copybook_file_is(&g_source, copybook_end(&g_source, kept))) return false;
    if (copybook_open(&g_file, &g_guard, &opened) != RAWFILE_OK || opened.groups != kept) return false;
    if (copybook_take(&g_file, &g_source, kept, 3) != RAWFILE_OK) return false;
    return copybook_file_is(&g_source, g_source.image.size);
}

static bool fails_back(simfs_fault_kind_t kind, uint64_t arg, uint32_t kept) {
    rawfile_rc expected = kind == SIMFS_FAULT_NO_SPACE ? RAWFILE_NO_SPACE : RAWFILE_IO;
    if (!copybook_begin(&g_source, &g_file, &g_guard) || !fixture_fault(kind, arg)) return false;
    if (copybook_take(&g_file, &g_source, 0, 3) != expected || rawfile_is_open(&g_file) || g_guard.poisoned) return false;
    return goes_on_from(kept);
}

static void t_a_failed_write_keeps_the_groups_before_it(ctest_t *test) {
    uint32_t right = 0;
    CHECK(test, copybook_small(&g_source, 3));
    for (uint32_t sync = 0; sync < 6; sync++) right += fails_back(SIMFS_FAULT_FSYNC_IO, sync + 1u, sync / 2u);
    CHECK_EQ_U64(test, right, 6);
    for (uint32_t kept = 0; kept < 3; kept++) {
        uint64_t end = copybook_end(&g_source, kept);
        right += fails_back(SIMFS_FAULT_NO_SPACE, end + FIXTURE_EVENT_BYTES - 1u, kept);
        right += fails_back(SIMFS_FAULT_NO_SPACE, end + GROUP - 1u, kept);
    }
    CHECK_EQ_U64(test, right, 12);
}

static void t_a_failed_way_back_poisons_the_file(ctest_t *test) {
    rawfile_opened opened;
    CHECK(test, copybook_small(&g_source, 2) && copybook_begin(&g_source, &g_file, &g_guard));
    CHECK(test, fixture_fault(SIMFS_FAULT_TORN_APPEND, 40) && fixture_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 0, 2), RAWFILE_IO);
    CHECK(test, g_guard.poisoned && !rawfile_is_open(&g_file));
    CHECK(test, fixture_exists(copybook_mark_name()));
    CHECK_EQ_U64(test, copybook_open(&g_file, &g_guard, &opened), RAWFILE_POISONED);
}

static rawfile_rc begin_named(core_str_t name, const unsigned char *header, uint32_t count) {
    return rawfile_begin_copy(fixture_port(), name, header, count);
}

static void t_a_copy_begins_with_the_header_of_the_other(ctest_t *test) {
    uint16_t mode = 0;
    CHECK(test, copybook_small(&g_source, 1) && fixture_start());
    CHECK_EQ_U64(test, begin_named(fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 4);
    CHECK(test, copybook_file_is(&g_source, RAWFILE_HEADER_BYTES));
    CHECK(test, simfs_mode(fixture_fs(), fixture_name(), &mode));
    CHECK_EQ_U64(test, mode, 0600);
    CHECK_EQ_U64(test, begin_named(fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 4);
}

static void t_begin_copy_refuses_what_is_no_header(ctest_t *test) {
    ports_kfs_t none = {NULL, NULL};
    uint32_t begun = 0;
    CHECK(test, copybook_small(&g_source, 1) && fixture_start());
    CHECK_EQ_U64(test, rawfile_begin_copy(none, fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, begin_named(core_str_from_cstr(""), g_source.image.bytes, RAWFILE_HEADER_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, begin_named(core_str_from_cstr("a/b"), g_source.image.bytes, RAWFILE_HEADER_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, begin_named(fixture_name(), NULL, RAWFILE_HEADER_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, begin_named(fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES - 1), RAWFILE_ARG);
    CHECK_EQ_U64(test, begin_named(fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES + 1), RAWFILE_ARG);
    for (uint32_t index = 0; index < RAWFILE_HEADER_BYTES; index++) {
        g_source.image.bytes[index] ^= 1u;
        begun += begin_named(fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES) != RAWFILE_DAMAGED;
        g_source.image.bytes[index] ^= 1u;
    }
    CHECK_EQ_U64(test, begun, 0);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
}

static void t_a_header_that_cannot_be_written_is_told(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 1) && fixture_start());
    CHECK(test, fixture_fault(SIMFS_FAULT_NO_SPACE, RAWFILE_HEADER_BYTES - 1));
    CHECK_EQ_U64(test, begin_named(fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES), RAWFILE_NO_SPACE);
    CHECK(test, fixture_fault(SIMFS_FAULT_NONE, 0) && fixture_fault(SIMFS_FAULT_DIE, 1));
    CHECK_EQ_U64(test, begin_named(fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES), RAWFILE_IO);
    CHECK_EQ_U64(test, begin_named(fixture_name(), g_source.image.bytes, RAWFILE_HEADER_BYTES), RAWFILE_IO);
    CHECK(test, simfs_revive(fixture_fs()) && !fixture_exists(fixture_name()));
}

CTEST_SUITE("rawfile_take",
            {"a_copy_taken_group_by_group_has_the_same_bytes", t_a_copy_taken_group_by_group_has_the_same_bytes},
            {"a_group_is_written_with_two_syncs", t_a_group_is_written_with_two_syncs},
            {"a_copy_goes_on_with_the_next_number", t_a_copy_goes_on_with_the_next_number},
            {"a_group_of_another_file_is_refused", t_a_group_of_another_file_is_refused},
            {"a_group_out_of_order_is_refused", t_a_group_out_of_order_is_refused},
            {"a_piece_that_ends_inside_a_group_is_refused_whole", t_a_piece_that_ends_inside_a_group_is_refused_whole},
            {"a_changed_byte_is_refused", t_a_changed_byte_is_refused},
            {"a_commit_that_does_not_close_its_group_is_refused", t_a_commit_that_does_not_close_its_group_is_refused},
            {"a_group_above_the_limit_of_the_file_is_refused", t_a_group_above_the_limit_of_the_file_is_refused},
            {"take_needs_an_open_file_and_aligned_bytes", t_take_needs_an_open_file_and_aligned_bytes},
            {"a_failed_write_keeps_the_groups_before_it", t_a_failed_write_keeps_the_groups_before_it},
            {"a_failed_way_back_poisons_the_file", t_a_failed_way_back_poisons_the_file},
            {"a_copy_begins_with_the_header_of_the_other", t_a_copy_begins_with_the_header_of_the_other},
            {"begin_copy_refuses_what_is_no_header", t_begin_copy_refuses_what_is_no_header},
            {"a_header_that_cannot_be_written_is_told", t_a_header_that_cannot_be_written_is_told})
