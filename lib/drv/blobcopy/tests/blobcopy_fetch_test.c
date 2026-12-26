#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobcopy/tests/blobcopy_kit.h"

static unsigned char fetch_digest[LISTFRAME_DIGEST_BYTES];
static blobcopy_file fetch_missing[4];

static void t_a_file_named_by_another_event_is_copied(ctest_t *test) {
    char hex[65];
    uint16_t mode = 0;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_PROGS, (blobcopy_kit_spec){5000u, 3u}, fetch_digest));
    (void)blobcopy_kit_add_alt(BLOBCOPY_KIT_LIST_ONE, fetch_digest);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_rounds(2u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_PROGS, (blobcopy_kit_spec){5000u, 3u}, fetch_digest));
    blobcopy_kit_hex(hex, fetch_digest);
    CHECK(test, simfs_mode(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[BLOBCOPY_KIT_PROGS], core_str_from_cstr(hex), &mode));
    CHECK_EQ_U64(test, mode, 0700u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 2u);
    CHECK(test, blobcopy_kit_empty_disk(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS));
    CHECK(test, blobcopy_kit_empty_disk(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_PARTS));
}

static void t_a_cut_transfer_goes_on_where_it_was(ctest_t *test) {
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100000u, 2u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 100000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_world.lose_part = 11u;
    blobcopy_kit_rounds(11u);
    blobcopy_kit_world.cut = true;
    blobcopy_kit_world.now_ms += 10000u;
    blobcopy_kit_round();
    blobcopy_kit_world.cut = false;
    blobcopy_kit_world.now_ms += 500u;
    blobcopy_kit_rounds(20u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 27u);
    CHECK_EQ_U64(test, blobcopy_kit_world.part_bytes_sent, 103968u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100000u, 2u}, fetch_digest));
}

static void t_a_changed_byte_is_refused_and_asked_for_again(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){10000u, 1u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 10000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_world.change_part = 2u;
    blobcopy_kit_rounds(8u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 6u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){10000u, 1u}, fetch_digest));
    CHECK_EQ_U64(test, blobcopy_kit_world.told_count, 0u);
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){10000u, 1u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 10000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_world.change_always = true;
    blobcopy_kit_rounds(12u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 9u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_DIFFERS), 1u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    blobcopy_kit_world.now_ms += 10000u;
    blobcopy_kit_rounds(12u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 18u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_DIFFERS), 1u);
    CHECK(test, !blobcopy_kit_has(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, fetch_digest));
}

static void t_a_changed_byte_in_a_file_of_many_windows_is_refused(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100000u, 2u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 100000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_world.change_part = 2u;
    blobcopy_kit_rounds(60u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 52u);
    CHECK_EQ_U64(test, blobcopy_kit_world.told_count, 0u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100000u, 2u}, fetch_digest));
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 192u);
}

static void t_a_file_named_for_two_folders_counts_in_each(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 2u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 5000u, IO_STORED_OK);
    (void)blobcopy_kit_add_alt(BLOBCOPY_KIT_LIST_ONE, fetch_digest);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_rounds(2u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 192u);
    CHECK(test, !blobcopy_kit_has(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_PROGS, fetch_digest));
    blobcopy_kit_rounds(10u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 320u);
    CHECK(test, blobcopy_kit_has(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_PROGS, fetch_digest));
}

static void t_a_doubled_or_late_part_changes_nothing(ctest_t *test) {
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100000u, 2u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 100000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_world.double_all = true;
    blobcopy_kit_rounds(30u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100000u, 2u}, fetch_digest));
    CHECK(test, blobcopy_kit_world.parts_sent <= 52u);
}

static void run_step_rounds(ctest_t *test, uint32_t steps) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    for (uint32_t index = 0; index < steps; index++) {
        blobcopy_kit_world.now_ms += 100u;
        blobcopy_kit_round();
        CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, fetch_missing, 4u), 1u);
    }
}

static void t_a_file_the_writer_has_not_is_said_once(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    memset(fetch_digest, 0x5A, LISTFRAME_DIGEST_BYTES);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 9u}, fetch_digest));
    CHECK(test, blobcopy_kit_remove(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 5000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_round();
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_GONE), 1u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, fetch_missing, 4u), 1u);
    CHECK(test, !blobcopy_kit_has(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, fetch_digest));
    blobcopy_kit_world.cut = true;
    run_step_rounds(test, 1800u);
    blobcopy_kit_world.cut = false;
    run_step_rounds(test, 10u);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 9u}, fetch_digest));
    for (uint32_t index = 0; index < 1650u; index++) {
        blobcopy_kit_world.now_ms += 100u;
        blobcopy_kit_round();
    }
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_GONE), 1u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, fetch_missing, 4u), 0u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 9u}, fetch_digest));
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 192u);
}

static void t_the_empty_file_is_copied(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){0u, 0u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 0u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_round();
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 1u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){0u, 0u}, fetch_digest));
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 192u);
}

static void t_the_largest_file_and_one_byte_more(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_restart(BLOBCOPY_KIT_COPY, 65536u));
    (void)blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, 1u);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){65536u, 6u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 65536u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_rounds(20u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 17u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){65536u, 6u}, fetch_digest));
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_restart(BLOBCOPY_KIT_COPY, 65536u));
    (void)blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, 1u);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){65537u, 6u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 65537u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_round();
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 1u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_TOO_LARGE), 1u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, fetch_missing, 4u), 1u);
    CHECK_EQ_U64(test, fetch_missing[0].state, BLOBCOPY_TOO_LARGE);
}

static void t_a_full_disk_is_said_and_tried_again(ctest_t *test) {
    simfs_fault_t full = {SIMFS_FAULT_NO_SPACE, 1000u};
    simfs_fault_t clear = {SIMFS_FAULT_NONE, 0u};
    simfs_t *docs = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[BLOBCOPY_KIT_DOCS];
    blobcopy_kit_reset();
    CHECK(test, simfs_fault(docs, &full));
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 4u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 5000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_rounds(3u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_DISK), 1u);
    CHECK(test, !blobcopy_kit_has(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, fetch_digest));
    CHECK(test, simfs_fault(docs, &clear));
    blobcopy_kit_world.now_ms += 10000u;
    blobcopy_kit_rounds(3u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 4u}, fetch_digest));
}

static void restore_and_wait_here(ctest_t *test, uint32_t size, uint32_t seed) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_round();
    blobcopy_kit_world.now_ms += BLOBCOPY_GONE_MS;
    blobcopy_kit_rounds(1024u);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){size, seed}, fetch_digest));
    blobcopy_kit_rounds(1024u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_TWO, fetch_missing, 4u), 0u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_TWO), 320u);
}

static void t_remote_gone_leaves_here_list_missing(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_TWO, BLOBCOPY_HERE));
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){5000u, 9u}, fetch_digest));
    CHECK(test, blobcopy_kit_remove(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 5000u, IO_STORED_OK);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_TWO, fetch_digest, 5000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_round();
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_GONE), 1u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 1u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_TWO, fetch_missing, 4u), 1u);
    CHECK_EQ_U64(test, fetch_missing[0].state, BLOBCOPY_MISSING);
    restore_and_wait_here(test, 5000u, 9u);
}

static void t_remote_too_large_leaves_here_list_missing(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_restart(BLOBCOPY_KIT_COPY, 65536u));
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, 1u));
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_TWO, BLOBCOPY_HERE));
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){65537u, 6u}, fetch_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fetch_digest, 65537u, IO_STORED_OK);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_TWO, fetch_digest, 65537u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_round();
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_TOO_LARGE), 1u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 1u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_TWO, fetch_missing, 4u), 1u);
    CHECK_EQ_U64(test, fetch_missing[0].state, BLOBCOPY_MISSING);
    restore_and_wait_here(test, 65537u, 6u);
}

CTEST_SUITE("blobcopy_fetch",
            {"a_file_named_by_another_event_is_copied", t_a_file_named_by_another_event_is_copied},
            {"a_cut_transfer_goes_on_where_it_was", t_a_cut_transfer_goes_on_where_it_was},
            {"a_changed_byte_is_refused_and_asked_for_again", t_a_changed_byte_is_refused_and_asked_for_again},
            {"a_changed_byte_in_a_file_of_many_windows_is_refused", t_a_changed_byte_in_a_file_of_many_windows_is_refused},
            {"a_file_named_for_two_folders_counts_in_each", t_a_file_named_for_two_folders_counts_in_each},
            {"a_doubled_or_late_part_changes_nothing", t_a_doubled_or_late_part_changes_nothing},
            {"a_file_the_writer_has_not_is_said_once", t_a_file_the_writer_has_not_is_said_once},
            {"the_empty_file_is_copied", t_the_empty_file_is_copied},
            {"the_largest_file_and_one_byte_more", t_the_largest_file_and_one_byte_more},
            {"a_full_disk_is_said_and_tried_again", t_a_full_disk_is_said_and_tried_again},
            {"remote_gone_leaves_here_list_missing", t_remote_gone_leaves_here_list_missing},
            {"remote_too_large_leaves_here_list_missing", t_remote_too_large_leaves_here_list_missing})
