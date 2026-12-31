#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_copybook.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"

enum {
    GROUP = COPYBOOK_SMALL_BYTES,
    NUMBER_AT = 24,
    SIDE_LIMIT = RAWFILE_CUT_LIMIT_GROUPS * (FIXTURE_GROUP_MAX + RAWFILE_CUT_HEAD_BYTES + RAWFILE_COMMIT_BYTES),
    WIDE_CAP = SIDE_LIMIT + 1024 * 1024,
    WIDE_STORE = WIDE_CAP + 65536,
    WIDE_FILES = 4
};

static copybook_source g_source;
static rawfile g_file;
static rawfile_guard g_guard;
static side_walk g_side;
static _Alignas(16) unsigned char g_wide_store[WIDE_STORE];
static unsigned char g_zeros[SIDE_LIMIT];
static simfs_t g_wide;
static _Alignas(16) unsigned char g_window[RAWFILE_MIN_WINDOW_BYTES];

static bool open_whole(void) {
    rawfile_opened opened;
    if (!copybook_put(&g_source, g_source.image.size) || !side_snapshot(fixture_port(), fixture_name())) return false;
    return copybook_open(&g_file, &g_guard, &opened) == RAWFILE_OK;
}

static bool records_are_the_groups(uint32_t kept) {
    if (!side_read(fixture_port(), copybook_side_name(), &g_side) || g_side.skipped != 0) return false;
    if (g_side.count != g_source.count - kept) return false;
    for (uint32_t index = 0; index < g_side.count; index++) {
        uint32_t start = copybook_end(&g_source, kept + index);
        if (g_side.records[index].offset != start) return false;
        if (side_copies(&g_side, start, copybook_end(&g_source, kept + index + 1u) - start) != 1) return false;
        if (g_side.records[index].header_crc != side_crc32c(g_source.image.bytes, RAWFILE_HEADER_BYTES)) return false;
        if (g_side.records[index].group_max != FIXTURE_GROUP_MAX) return false;
    }
    return true;
}

static bool puts_aside_behind(uint32_t kept) {
    uint64_t records = 0;
    uint32_t end = copybook_end(&g_source, kept);
    if (!open_whole() || copybook_aside(&g_file, end, &records) != RAWFILE_OK) return false;
    if (records != g_source.count - kept || !rawfile_is_open(&g_file) || rawfile_synced_end(&g_file) != end) return false;
    if (!copybook_file_is(&g_source, end) || fixture_exists(copybook_mark_name())) return false;
    return records == 0 ? !fixture_exists(copybook_side_name()) : records_are_the_groups(kept);
}

static void t_every_group_behind_the_offset_has_its_own_record(ctest_t *test) {
    CHECK(test, copybook_mixed(&g_source));
    for (uint32_t kept = 0; kept <= g_source.count; kept++) CHECK(test, puts_aside_behind(kept));
}

static void t_the_file_goes_on_with_the_number_of_the_first_group_put_aside(ctest_t *test) {
    rawfile_opened opened;
    CHECK(test, copybook_mixed(&g_source));
    for (uint32_t kept = 0; kept < g_source.count; kept++) {
        CHECK(test, puts_aside_behind(kept));
        CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, kept, g_source.count), RAWFILE_OK);
        CHECK(test, copybook_file_is(&g_source, g_source.image.size));
        CHECK_EQ_U64(test, copybook_open(&g_file, &g_guard, &opened), RAWFILE_OK);
        CHECK_EQ_U64(test, opened.groups, g_source.count);
    }
}

static void t_an_offset_that_ends_no_group_is_refused(ctest_t *test) {
    uint64_t records = 0;
    uint32_t cut = 0;
    CHECK(test, copybook_small(&g_source, 3) && open_whole());
    for (uint32_t offset = 0; offset <= g_source.image.size + 64u; offset++) {
        bool ends = offset % GROUP == RAWFILE_HEADER_BYTES % GROUP && offset <= g_source.image.size;
        if (!ends) cut += copybook_aside(&g_file, offset, &records) != RAWFILE_PLACE || records != 0;
    }
    cut += copybook_aside(&g_file, UINT64_MAX, &records) != RAWFILE_PLACE;
    CHECK_EQ_U64(test, cut, 0);
    CHECK(test, rawfile_is_open(&g_file) && copybook_file_is(&g_source, g_source.image.size));
    CHECK(test, !fixture_exists(copybook_side_name()));
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, 1), &records), RAWFILE_OK);
    CHECK_EQ_U64(test, records, 2);
}

static ports_kfs_t wide_port(void) {
    return simfs_port(&g_wide);
}

static uint64_t wide_size(core_str_t name) {
    ports_kfs_t port = wide_port();
    size_t size = 0;
    ports_kfs_err_t err = port.ops->read_all(port.ctx, name, (ports_room_t){NULL, 0}, &size);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG ? size : UINT64_MAX;
}

static bool open_wide(uint32_t side_bytes) {
    ports_kfs_t port = wide_port();
    rawfile_open_args args = fixture_args(&g_guard, NULL);
    rawfile_opened opened;
    if (!simfs_init(&g_wide, (simfs_storage){g_wide_store, sizeof g_wide_store}, WIDE_FILES, WIDE_CAP)) return false;
    if (port.ops->replace(port.ctx, fixture_name(), (ports_bytes_t){g_source.image.bytes, g_source.image.size}, 0600) != PORTS_KFS_OK) return false;
    if (port.ops->replace(port.ctx, copybook_side_name(), (ports_bytes_t){g_zeros, side_bytes}, 0600) != PORTS_KFS_OK) return false;
    g_guard.poisoned = false;
    args.files = port;
    return rawfile_open(&g_file, &args, &opened) == RAWFILE_OK;
}

static void t_the_side_file_is_full(ctest_t *test) {
    uint32_t room = SIDE_LIMIT - 3 * (RAWFILE_CUT_HEAD_BYTES + GROUP);
    uint64_t records = 0;
    CHECK(test, copybook_small(&g_source, 4) && open_wide(room + 1));
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, 1), &records), RAWFILE_UNSAVED);
    CHECK_EQ_U64(test, records, 0);
    CHECK_EQ_U64(test, wide_size(fixture_name()), g_source.image.size);
    CHECK_EQ_U64(test, wide_size(copybook_side_name()), room + 1);
    CHECK(test, rawfile_is_open(&g_file) && !g_guard.poisoned);
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, 2), &records), RAWFILE_OK);
    CHECK_EQ_U64(test, records, 2);
    CHECK(test, open_wide(room));
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, 1), &records), RAWFILE_OK);
    CHECK_EQ_U64(test, records, 3);
    CHECK_EQ_U64(test, wide_size(fixture_name()), copybook_end(&g_source, 1));
    CHECK_EQ_U64(test, wide_size(copybook_side_name()), SIDE_LIMIT);
}

static bool still_whole(void) {
    if (!fixture_fault(SIMFS_FAULT_NONE, 0) || !rawfile_is_open(&g_file) || g_guard.poisoned) return false;
    return copybook_file_is(&g_source, g_source.image.size);
}

static bool unsaved_with(simfs_fault_kind_t kind, uint64_t arg, uint64_t whole) {
    uint64_t records = 0;
    if (!open_whole() || !fixture_fault(kind, arg)) return false;
    if (copybook_aside(&g_file, copybook_end(&g_source, 1), &records) != RAWFILE_UNSAVED || records != whole) return false;
    if (!still_whole()) return false;
    if (copybook_aside(&g_file, copybook_end(&g_source, 1), &records) != RAWFILE_OK || records != 2) return false;
    return side_keeps_every_byte(fixture_port(), fixture_name(), copybook_side_name());
}

static void t_groups_that_cannot_be_saved_are_not_cut(ctest_t *test) {
    uint32_t right = 0;
    uint32_t bytes = RAWFILE_CUT_HEAD_BYTES + GROUP;
    CHECK(test, copybook_small(&g_source, 3));
    for (uint32_t sync = 1; sync <= 3; sync++) right += unsaved_with(SIMFS_FAULT_FSYNC_IO, sync, 0);
    for (uint32_t sync = 4; sync <= 5; sync++) right += unsaved_with(SIMFS_FAULT_FSYNC_IO, sync, 1);
    CHECK_EQ_U64(test, right, 5);
    right += unsaved_with(SIMFS_FAULT_NO_SPACE, g_source.image.size, 0);
    right += unsaved_with(SIMFS_FAULT_NO_SPACE, g_source.image.size + bytes - 1u, 0);
    right += unsaved_with(SIMFS_FAULT_NO_SPACE, g_source.image.size + 2u * bytes - 1u, 1);
    CHECK_EQ_U64(test, right, 8);
}

static void t_a_failed_cut_poisons_the_file(ctest_t *test) {
    rawfile_opened opened;
    uint64_t records = 0;
    CHECK(test, copybook_small(&g_source, 3) && open_whole());
    CHECK(test, fixture_fault(SIMFS_FAULT_FSYNC_IO, 6));
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, 1), &records), RAWFILE_IO);
    CHECK_EQ_U64(test, records, 2);
    CHECK(test, g_guard.poisoned && !rawfile_is_open(&g_file));
    CHECK(test, copybook_file_is(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, copybook_open(&g_file, &g_guard, &opened), RAWFILE_POISONED);
}

static rawfile_rc aside_with(rawfile *file, unsigned char *buffer, uint32_t buffer_bytes) {
    rawfile_aside aside = {buffer, buffer_bytes, 0};
    return rawfile_set_aside(file, copybook_end(&g_source, 1), &aside);
}

static bool aside_in_visit(void *context, const rawfile_record *record) {
    (void)record;
    *(rawfile_rc *)context = aside_with(&g_file, fixture_group_area(), FIXTURE_BUFFER_BYTES);
    return true;
}

static void t_a_small_buffer_is_refused_before_it_is_used(ctest_t *test) {
    unsigned char *buffer = fixture_buffer();
    uint32_t touched = 0;
    CHECK(test, copybook_small(&g_source, 1) && open_whole());
    memset(buffer, 0x5A, RAWFILE_HEADER_BYTES);
    CHECK_EQ_U64(test, aside_with(&g_file, buffer, 8), RAWFILE_ARG);
    CHECK(test, copybook_small(&g_source, 2) && open_whole());
    memset(buffer, 0x5A, RAWFILE_HEADER_BYTES);
    CHECK_EQ_U64(test, aside_with(&g_file, buffer, 8), RAWFILE_ARG);
    for (uint32_t index = 0; index < RAWFILE_HEADER_BYTES; index++) touched += buffer[index] != 0x5A;
    CHECK_EQ_U64(test, touched, 0);
}

static void t_set_aside_needs_an_open_file_and_a_buffer_for_a_group(ctest_t *test) {
    const uint32_t least = FIXTURE_GROUP_MAX + RAWFILE_COMMIT_BYTES;
    rawfile_open_args args = fixture_args(&g_guard, NULL);
    rawfile_opened opened;
    rawfile_rc inside = RAWFILE_OK;
    CHECK(test, copybook_small(&g_source, 2) && open_whole());
    CHECK_EQ_U64(test, rawfile_set_aside(&g_file, 64, NULL), RAWFILE_ARG);
    CHECK_EQ_U64(test, aside_with(NULL, fixture_buffer(), least), RAWFILE_ARG);
    CHECK_EQ_U64(test, aside_with(&g_file, NULL, least), RAWFILE_ARG);
    CHECK_EQ_U64(test, aside_with(&g_file, fixture_buffer() + 4, least), RAWFILE_ARG);
    CHECK_EQ_U64(test, aside_with(&g_file, fixture_buffer(), least - 1), RAWFILE_ARG);
    CHECK(test, copybook_file_is(&g_source, g_source.image.size));
    CHECK_EQ_U64(test, aside_with(&g_file, fixture_buffer(), least), RAWFILE_OK);
    args.visit = aside_in_visit;
    args.context = &inside;
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, inside, RAWFILE_CLOSED);
    rawfile_close(&g_file);
    CHECK_EQ_U64(test, aside_with(&g_file, fixture_buffer(), least), RAWFILE_CLOSED);
}

static rawfile_rc aside_after_flip(uint32_t offset, uint32_t kept) {
    uint64_t records = 0;
    if (!open_whole() || !fixture_flip(offset)) return RAWFILE_OK;
    return copybook_aside(&g_file, copybook_end(&g_source, kept), &records);
}

static void t_damage_behind_the_offset_is_told_and_nothing_is_cut(ctest_t *test) {
    CHECK(test, copybook_small(&g_source, 4));
    CHECK_EQ_U64(test, aside_after_flip(copybook_end(&g_source, 2) + 50u, 1), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, fixture_size(), g_source.image.size);
    CHECK_EQ_U64(test, aside_after_flip(copybook_end(&g_source, 1) + 50u, 1), RAWFILE_PLACE);
    CHECK_EQ_U64(test, aside_after_flip((uint32_t)g_source.places[1].offset + 16u, 1), RAWFILE_PLACE);
    CHECK_EQ_U64(test, aside_after_flip(40, 1), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, fixture_size(), g_source.image.size);
    CHECK(test, !fixture_exists(copybook_side_name()));
}

static bool number_groups_from(uint32_t first) {
    for (uint32_t index = 0; index < g_source.count; index++) {
        unsigned char *commit = g_source.image.bytes + g_source.places[index].offset;
        commit[NUMBER_AT] = (unsigned char)(first + index);
        if (!rawfile_seal(commit, RAWFILE_COMMIT_BYTES)) return false;
    }
    return fixture_replace_raw(g_source.image.bytes, g_source.image.size);
}

static void t_groups_with_other_numbers_than_the_file_are_not_cut(ctest_t *test) {
    uint64_t records = 0;
    CHECK(test, copybook_small(&g_source, 3) && open_whole());
    CHECK(test, number_groups_from(2));
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, 1), &records), RAWFILE_CORRUPT);
    CHECK(test, number_groups_from(0));
    CHECK_EQ_U64(test, copybook_aside(&g_file, RAWFILE_HEADER_BYTES, &records), RAWFILE_PLACE);
    CHECK(test, copybook_file_is(&g_source, g_source.image.size));
    CHECK(test, !fixture_exists(copybook_side_name()));
}

static void t_a_failed_read_cuts_nothing(ctest_t *test) {
    uint64_t records = 0;
    CHECK(test, copybook_small(&g_source, 3) && open_whole());
    CHECK(test, fixture_fault(SIMFS_FAULT_DIE, 1) && !fixture_append_raw(g_zeros, 8));
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, 1), &records), RAWFILE_IO);
    CHECK(test, simfs_revive(fixture_fs()) && !g_guard.poisoned);
    CHECK(test, copybook_file_is(&g_source, g_source.image.size));
}

static bool reads_from(rawfile_cursor *cursor, uint64_t offset, const uint64_t *numbers, uint32_t count) {
    rawfile_record record;
    if (!rawfile_cursor_init(cursor, g_window, sizeof g_window, offset)) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (rawfile_next(&g_file, cursor, &record) != RAWFILE_OK || record.head.seq != numbers[index]) return false;
    }
    return true;
}

static void t_a_cursor_begun_anew_reads_what_the_file_holds_now(ctest_t *test) {
    static const uint64_t old[2] = {1, 2};
    static const uint64_t now[2] = {1, 99};
    rawfile_cursor cursor;
    rawfile_record record;
    uint64_t records = 0;
    uint32_t end;
    CHECK(test, copybook_small(&g_source, 4) && open_whole());
    end = copybook_end(&g_source, 1);
    CHECK(test, reads_from(&cursor, RAWFILE_HEADER_BYTES, old, 2));
    CHECK_EQ_U64(test, copybook_aside(&g_file, end, &records), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 99, 1), RAWFILE_OK);
    CHECK(test, reads_from(&cursor, end, now + 1, 1));
    CHECK_EQ_U64(test, rawfile_next(&g_file, &cursor, &record), RAWFILE_END);
    CHECK(test, reads_from(&cursor, RAWFILE_HEADER_BYTES, now, 2));
    CHECK_EQ_U64(test, rawfile_next(&g_file, &cursor, &record), RAWFILE_END);
}

CTEST_SUITE("rawfile_aside",
            {"every_group_behind_the_offset_has_its_own_record", t_every_group_behind_the_offset_has_its_own_record},
            {"the_file_goes_on_with_the_number_of_the_first_group_put_aside",
             t_the_file_goes_on_with_the_number_of_the_first_group_put_aside},
            {"an_offset_that_ends_no_group_is_refused", t_an_offset_that_ends_no_group_is_refused},
            {"the_side_file_is_full", t_the_side_file_is_full},
            {"groups_that_cannot_be_saved_are_not_cut", t_groups_that_cannot_be_saved_are_not_cut},
            {"a_failed_cut_poisons_the_file", t_a_failed_cut_poisons_the_file},
            {"set_aside_needs_an_open_file_and_a_buffer_for_a_group",
             t_set_aside_needs_an_open_file_and_a_buffer_for_a_group},
            {"a_small_buffer_is_refused_before_it_is_used", t_a_small_buffer_is_refused_before_it_is_used},
            {"damage_behind_the_offset_is_told_and_nothing_is_cut",
             t_damage_behind_the_offset_is_told_and_nothing_is_cut},
            {"groups_with_other_numbers_than_the_file_are_not_cut",
             t_groups_with_other_numbers_than_the_file_are_not_cut},
            {"a_failed_read_cuts_nothing", t_a_failed_read_cuts_nothing},
            {"a_cursor_begun_anew_reads_what_the_file_holds_now",
             t_a_cursor_begun_anew_reads_what_the_file_holds_now})
