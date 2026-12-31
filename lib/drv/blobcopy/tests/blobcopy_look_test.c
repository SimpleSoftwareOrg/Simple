#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobcopy/tests/blobcopy_kit.h"

static blobcopy_file missing_files[BLOBCOPY_OPEN];
static unsigned char sample_digest[3][LISTFRAME_DIGEST_BYTES];

static void t_a_group_is_not_complete_without_its_file(ctest_t *test) {
    char hex[65];
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){10000u, 1u}, sample_digest[0]));
    blobcopy_kit_hex(hex, sample_digest[0]);
    CHECK(test, strcmp(hex, "cc66b6c35e81dff25614e94163e124a469ff11ee29a7892248ab62a288aaf187") == 0);
    (void)blobcopy_kit_add_plain(BLOBCOPY_KIT_LIST_ONE);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[0], 10000u, IO_STORED_OK);
    (void)blobcopy_kit_add_plain(BLOBCOPY_KIT_LIST_ONE);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_complete(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE), 192u);
    blobcopy_kit_rounds(2u);
    CHECK_EQ_U64(test, blobcopy_complete(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE), 192u);
    blobcopy_kit_round();
    CHECK_EQ_U64(test, blobcopy_complete(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE), 448u);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){10000u, 1u}, sample_digest[0]));
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, 3u);
    CHECK_EQ_U64(test, blobcopy_kit_world.bad_frames, 0u);
}

static void t_before_the_first_look_is_over_nothing_is_said_to_be_complete(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){10000u, 1u}, sample_digest[0]));
    (void)blobcopy_kit_add_plain(BLOBCOPY_KIT_LIST_ONE);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[0], 10000u, IO_STORED_OK);
    (void)blobcopy_kit_add_plain(BLOBCOPY_KIT_LIST_ONE);
    blobcopy_kit_walk_no_over(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 0u);
    CHECK_EQ_U64(test, copy->lists[0].passed, 448u);
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_ONE);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 448u);
}

static void check_missing_entry(ctest_t *test, const blobcopy_file *got, uint32_t event_idx, uint32_t digest_idx) {
    const blobcopy_kit_record *rec = &blobcopy_kit_world.events[event_idx];
    CHECK(test, memcmp(got->digest, sample_digest[digest_idx], LISTFRAME_DIGEST_BYTES) == 0);
    CHECK_EQ_U64(test, got->place, rec->place);
    CHECK_EQ_U64(test, got->number, rec->number);
    CHECK_EQ_U64(test, got->cluster, rec->cluster);
    CHECK_EQ_U64(test, got->writer, rec->writer);
    CHECK_EQ_U64(test, got->system, rec->system);
    CHECK_EQ_U64(test, got->kind, rec->kind);
}

static void make_three_missing_story(void) {
    blobcopy_kit_reset();
    (void)blobcopy_source(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE);
    (void)blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){1000u, 1u}, sample_digest[0]);
    (void)blobcopy_kit_file(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){1000u, 2u}, sample_digest[1]);
    (void)blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){1000u, 3u}, sample_digest[2]);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[0], 1000u, IO_STORED_OK);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[1], 1000u, IO_STORED_OK);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[2], 1000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
}

static void t_the_set_of_missing_files_is_whole_after_a_start(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    make_three_missing_story();
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 2u);
    check_missing_entry(test, &missing_files[0], 0u, 0u);
    check_missing_entry(test, &missing_files[1], 2u, 2u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 2u);
    CHECK(test, blobcopy_kit_restart(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_ROOM_BYTES));
    (void)blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 2u);
    check_missing_entry(test, &missing_files[0], 0u, 0u);
    check_missing_entry(test, &missing_files[1], 2u, 2u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 4u);
    blobcopy_kit_rounds(1000u);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 4u);
    CHECK_EQ_U64(test, blobcopy_kit_world.frames_sent, 0u);
}

static void t_a_file_that_is_back_is_no_longer_missing(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    make_three_missing_story();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){1000u, 1u}, sample_digest[0]));
    blobcopy_kit_rounds(1024u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 1u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 320u);
}

static void make_digest(unsigned char out[LISTFRAME_DIGEST_BYTES], uint32_t value) {
    memset(out, 0, LISTFRAME_DIGEST_BYTES);
    out[0] = (value & UINT8_MAX);
    out[1] = (value >> 8u) & UINT8_MAX;
    out[2] = (value >> 16u) & UINT8_MAX;
    out[3] = 1u;
}

static void t_before_the_first_look_is_over_no_missing_file_is_given(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    make_digest(sample_digest[0], 1u);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[0], 100u, IO_STORED_OK);
    blobcopy_kit_walk_no_over(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 1u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 0u);
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_ONE);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 1u);
    check_missing_entry(test, &missing_files[0], 0u, 0u);
}

static void t_more_missing_files_than_places_are_counted(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    blobcopy_kit_reset();
    (void)blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE);
    for (uint32_t index = 0; index < 1027u; index++) {
        blobcopy_kit_record *rec;
        make_digest(digest, index);
        rec = blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, digest, 100u, IO_STORED_OK);
        CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, rec), BLOBCOPY_OK);
        blobcopy_passed(copy, BLOBCOPY_KIT_LIST_ONE, rec->place + BLOBCOPY_KIT_PLACE_STEP);
    }
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_ONE);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 1027u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
}

static void t_a_full_table_waits(ctest_t *test) {
    unsigned char first_digest[LISTFRAME_DIGEST_BYTES];
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    blobcopy_kit_record *rec = NULL;
    blobcopy_kit_reset();
    blobcopy_kit_world.cut = true;
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){1000u, 11u}, first_digest));
    for (uint32_t index = 0; index < 1025u; index++) {
        blobcopy_rc expected = index == 1024u ? BLOBCOPY_LATER : BLOBCOPY_OK;
        if (index == 0u) memcpy(digest, first_digest, LISTFRAME_DIGEST_BYTES);
        else make_digest(digest, index + 10u);
        rec = blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, digest, 1000u, IO_STORED_OK);
        CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, rec), expected);
    }
    blobcopy_kit_rounds(1u);
    blobcopy_kit_world.cut = false;
    blobcopy_kit_rounds(600u);
    CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, rec), BLOBCOPY_OK);
}

static void t_an_event_that_is_too_short_is_refused(ctest_t *test) {
    unsigned char buf[64] = {0};
    blobcopy_event ev_blob = {buf, 64u, 1u, 55u, BLOBCOPY_KIT_LIST_ONE, 1u, 1u, BLOBCOPY_KIT_IO_SYS, BLOBCOPY_KIT_BLOB_KIND};
    blobcopy_event ev_alt = {buf, 64u, 1u, 31u, BLOBCOPY_KIT_LIST_ONE, 1u, 1u, BLOBCOPY_KIT_ALT_SYS, BLOBCOPY_KIT_ALT_KIND};
    blobcopy_event ev_bad = {buf, 64u, 1u, 56u, 9u, 1u, 1u, BLOBCOPY_KIT_IO_SYS, BLOBCOPY_KIT_BLOB_KIND};
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK_EQ_U64(test, blobcopy_look(copy, &ev_blob), BLOBCOPY_SHORT);
    CHECK_EQ_U64(test, blobcopy_look(copy, &ev_alt), BLOBCOPY_SHORT);
    CHECK_EQ_U64(test, blobcopy_look(copy, &ev_bad), BLOBCOPY_ARGUMENT);
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_ONE);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 0u);
}

static void t_zeros_name_no_file(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_record *rec;
    blobcopy_kit_reset();
    rec = blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, NULL, 1000u, 1u);
    CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, rec), BLOBCOPY_OK);
    blobcopy_passed(copy, BLOBCOPY_KIT_LIST_ONE, rec->place + BLOBCOPY_KIT_PLACE_STEP);
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_ONE);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 192u);
}

static void t_a_tail_put_aside_is_forgotten(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    (void)blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE);
    make_digest(sample_digest[0], 1u);
    make_digest(sample_digest[1], 2u);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[0], 100u, IO_STORED_OK);
    (void)blobcopy_kit_add_plain(BLOBCOPY_KIT_LIST_ONE);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[1], 100u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_cut(copy, BLOBCOPY_KIT_LIST_ONE, 320u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 1u);
    blobcopy_cut(copy, BLOBCOPY_KIT_LIST_ONE, 64u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 0u);
}

static void t_a_new_writer_misses_only_what_it_has_not(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    make_digest(sample_digest[0], 21u);
    make_digest(sample_digest[1], 22u);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){500u, 21u}, sample_digest[0]));
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){500u, 22u}, sample_digest[1]));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[0], 500u, IO_STORED_OK);
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[1], 500u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){500u, 21u}, sample_digest[0]));
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 1u);
    CHECK_EQ_U64(test, blobcopy_kit_world.told[0].place, 192u);
}

static void add_absent_file(uint32_t list) {
    make_digest(sample_digest[0], 1u);
    (void)blobcopy_kit_add_blob(list, sample_digest[0], 100u, IO_STORED_OK);
}

static void add_absent_files(uint32_t list, uint32_t first, uint32_t end) {
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    for (uint32_t index = first; index < end; index++) {
        make_digest(digest, index);
        (void)blobcopy_kit_add_blob(list, digest, 100u, IO_STORED_OK);
    }
}

static void both_lists_are_written_here(ctest_t *test, blobcopy *copy) {
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_TWO, BLOBCOPY_HERE));
}

static void kill_documents(ctest_t *test) {
    const simfs_fault_t die = {SIMFS_FAULT_DIE, 1u};
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    CHECK(test, simfs_fault(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[BLOBCOPY_KIT_DOCS], &die));
    CHECK(test, !blobcopy_kit_file(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){10u, 1u}, digest));
}

static void check_one_missing_at_first(ctest_t *test) {
    const blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 1u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
}

static void t_a_file_that_found_no_place_holds_its_own_list_back(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    both_lists_are_written_here(test, copy);
    add_absent_files(BLOBCOPY_KIT_LIST_TWO, 0u, 1024u);
    add_absent_files(BLOBCOPY_KIT_LIST_ONE, 1024u, 1025u);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 1u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 131136u);
}

static void t_the_first_of_two_files_without_a_place_holds_its_list_back(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    both_lists_are_written_here(test, copy);
    add_absent_files(BLOBCOPY_KIT_LIST_TWO, 0u, 1024u);
    add_absent_files(BLOBCOPY_KIT_LIST_ONE, 1024u, 1026u);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 2u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 131136u);
    blobcopy_cut(copy, BLOBCOPY_KIT_LIST_ONE, 131264u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 131136u);
}

static void t_two_lists_with_one_file_at_the_same_place_both_need_it(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    both_lists_are_written_here(test, copy);
    add_absent_file(BLOBCOPY_KIT_LIST_ONE);
    add_absent_file(BLOBCOPY_KIT_LIST_TWO);
    blobcopy_kit_world.events[1].place = blobcopy_kit_world.events[0].place;
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_TWO), 64u);
}

static void t_a_disk_error_in_a_look_is_not_a_file(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    add_absent_file(BLOBCOPY_KIT_LIST_ONE);
    kill_documents(test);
    CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, &blobcopy_kit_world.events[0]), BLOBCOPY_DISK);
    CHECK(test, simfs_revive(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[BLOBCOPY_KIT_DOCS]));
    CHECK_EQ_U64(test, blobcopy_kit_feed(BLOBCOPY_KIT_COPY, &blobcopy_kit_world.events[0]), BLOBCOPY_OK);
    blobcopy_passed(copy, BLOBCOPY_KIT_LIST_ONE, 192u);
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_ONE);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 64u);
}

static void t_a_disk_error_brings_no_missing_file_back(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    add_absent_file(BLOBCOPY_KIT_LIST_ONE);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    kill_documents(test);
    blobcopy_kit_rounds(1024u);
    check_one_missing_at_first(test);
}

static void t_a_new_writer_with_a_disk_error_misses_its_file(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    add_absent_file(BLOBCOPY_KIT_LIST_ONE);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    kill_documents(test);
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    check_one_missing_at_first(test);
}

static void t_a_cut_of_one_list_leaves_the_files_of_the_other(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_TWO, BLOBCOPY_HERE));
    add_absent_file(BLOBCOPY_KIT_LIST_TWO);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_cut(copy, BLOBCOPY_KIT_LIST_ONE, 0u);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_TWO, missing_files, BLOBCOPY_OPEN), 1u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_TWO), 64u);
}

static void t_a_new_source_tells_a_missing_file_again(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    add_absent_file(BLOBCOPY_KIT_LIST_ONE);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 1u);
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_NOBODY));
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    CHECK_EQ_U64(test, blobcopy_kit_told_count(BLOBCOPY_KIT_COPY, BLOBCOPY_SAYS_MISSING), 2u);
}

static void kit_noop_tell(void *context, blobcopy_says what, const blobcopy_file *file) {
    (void)context;
    (void)what;
    (void)file;
}

static bool kit_noop_send(void *context, uint32_t machine, const unsigned char *frame, uint32_t length) {
    (void)context;
    (void)machine;
    (void)frame;
    (void)length;
    return true;
}

static const blobcopy_ops noop_ops = {.send = kit_noop_send, .tell = kit_noop_tell};

static blobcopy_config base_config(blobcopy_row rows[3], ports_kfs_t folders[2], uint32_t lists[2]) {
    blobcopy_kit_side *side = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY];
    blobcopy_kit_rows(rows);
    folders[0] = simfs_port(&side->disks[BLOBCOPY_KIT_DOCS]);
    folders[1] = simfs_port(&side->disks[BLOBCOPY_KIT_PROGS]);
    return (blobcopy_config){
        side, &noop_ops, rows, folders, lists,
        simfs_port(&side->disks[BLOBCOPY_KIT_PARTS]), side->room, 3u, 2u, 2u, BLOBCOPY_WINDOW_BYTES
    };
}

static void check_init_nulls(ctest_t *test, blobcopy *copy, const blobcopy_config *cfg) {
    blobcopy_ops no_send = {NULL, cfg->ops->tell, NULL};
    blobcopy_ops no_tell = {cfg->ops->send, NULL, NULL};
    blobcopy_config bad;
    bad = *cfg; bad.ops = NULL; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.ops = &no_send; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.ops = &no_tell; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.rows = NULL; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.folders = NULL; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.lists = NULL; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.room = NULL; CHECK(test, !blobcopy_init(copy, &bad));
}

static void check_init_bounds(ctest_t *test, blobcopy *copy, const blobcopy_config *cfg) {
    blobcopy_config bad;
    bad = *cfg; bad.list_count = 0u; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.list_count = BLOBCOPY_LISTS + 1u; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.row_count = 0u; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.row_count = BLOBCOPY_ROWS + 1u; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.folder_count = 0u; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.folder_count = BLOBCOPY_FOLDERS + 1u; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.room_bytes = BLOBCOPY_WINDOW_BYTES - 1u; CHECK(test, !blobcopy_init(copy, &bad));
    bad = *cfg; bad.room_bytes = BLOBCOPY_ROOM_MOST + 1u; CHECK(test, !blobcopy_init(copy, &bad));
}

static void check_init_tables(ctest_t *test, blobcopy *copy, blobcopy_config *cfg, blobcopy_row *rows) {
    uint32_t lists[2] = {1u, 2u};
    cfg->lists = lists;
    lists[0] = 0u; CHECK(test, !blobcopy_init(copy, cfg));
    lists[0] = 2u; CHECK(test, !blobcopy_init(copy, cfg));
    lists[0] = 1u; rows[0].folder = 2u; CHECK(test, !blobcopy_init(copy, cfg));
    rows[0].folder = 0u; rows[0].list = 9u; CHECK(test, !blobcopy_init(copy, cfg));
    rows[0].list = 1u; rows[0].digest_at = LISTFRAME_EVENT_BYTES - 31u; CHECK(test, !blobcopy_init(copy, cfg));
    rows[0].digest_at = 24u; rows[0].bytes_at = LISTFRAME_EVENT_BYTES - 7u; CHECK(test, !blobcopy_init(copy, cfg));
    rows[0].bytes_at = 8u;
    CHECK(test, blobcopy_init(copy, cfg));
}

static void t_init_refuses(ctest_t *test) {
    blobcopy_row rows[3];
    ports_kfs_t folders[2];
    uint32_t lists[2] = {1u, 2u};
    blobcopy_config cfg;
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    cfg = base_config(rows, folders, lists);
    CHECK(test, blobcopy_init(copy, &cfg));
    check_init_nulls(test, copy, &cfg);
    check_init_bounds(test, copy, &cfg);
    check_init_tables(test, copy, &cfg, rows);
}

static void t_an_event_that_names_two_files_needs_both(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_row rows[3];
    ports_kfs_t folders[2];
    uint32_t lists[2] = {1u, 2u};
    blobcopy_config cfg;
    blobcopy_kit_reset();
    cfg = base_config(rows, folders, lists);
    rows[1] = rows[0];
    rows[1].folder = BLOBCOPY_KIT_PROGS;
    CHECK(test, blobcopy_init(copy, &cfg));
    CHECK(test, blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_HERE));
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100u, 1u}, sample_digest[0]));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[0], 100u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, missing_files, BLOBCOPY_OPEN), 2u);
    CHECK_EQ_U64(test, missing_files[0].folder, BLOBCOPY_KIT_DOCS);
    CHECK_EQ_U64(test, missing_files[1].folder, BLOBCOPY_KIT_PROGS);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100u, 1u}, sample_digest[0]));
    blobcopy_kit_rounds(1024u);
    check_one_missing_at_first(test);
}

static void t_an_event_with_two_files_needs_two_free_places(ctest_t *test) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_row rows[3];
    ports_kfs_t folders[2];
    uint32_t lists[2] = {1u, 2u};
    blobcopy_config cfg;
    blobcopy_kit_reset();
    cfg = base_config(rows, folders, lists);
    rows[1] = rows[0];
    rows[1].folder = BLOBCOPY_KIT_PROGS;
    CHECK(test, blobcopy_init(copy, &cfg));
    both_lists_are_written_here(test, copy);
    add_absent_files(BLOBCOPY_KIT_LIST_TWO, 0u, 1023u);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100u, 1u}, sample_digest[0]));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, sample_digest[0], 100u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 131008u);
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100u, 1u}, sample_digest[0]));
    blobcopy_kit_rounds(1024u);
    CHECK_EQ_U64(test, blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE), 131008u);
}

CTEST_SUITE("blobcopy_look",
            {"a_group_is_not_complete_without_its_file", t_a_group_is_not_complete_without_its_file},
            {"before_the_first_look_is_over_nothing_is_said_to_be_complete", t_before_the_first_look_is_over_nothing_is_said_to_be_complete},
            {"before_the_first_look_is_over_no_missing_file_is_given", t_before_the_first_look_is_over_no_missing_file_is_given},
            {"the_set_of_missing_files_is_whole_after_a_start", t_the_set_of_missing_files_is_whole_after_a_start},
            {"a_file_that_is_back_is_no_longer_missing", t_a_file_that_is_back_is_no_longer_missing},
            {"more_missing_files_than_places_are_counted", t_more_missing_files_than_places_are_counted},
            {"a_full_table_waits", t_a_full_table_waits},
            {"an_event_that_is_too_short_is_refused", t_an_event_that_is_too_short_is_refused},
            {"zeros_name_no_file", t_zeros_name_no_file},
            {"a_tail_put_aside_is_forgotten", t_a_tail_put_aside_is_forgotten},
            {"a_new_writer_misses_only_what_it_has_not", t_a_new_writer_misses_only_what_it_has_not},
            {"a_file_that_found_no_place_holds_its_own_list_back", t_a_file_that_found_no_place_holds_its_own_list_back},
            {"the_first_of_two_files_without_a_place_holds_its_list_back", t_the_first_of_two_files_without_a_place_holds_its_list_back},
            {"two_lists_with_one_file_at_the_same_place_both_need_it", t_two_lists_with_one_file_at_the_same_place_both_need_it},
            {"a_disk_error_in_a_look_is_not_a_file", t_a_disk_error_in_a_look_is_not_a_file},
            {"a_disk_error_brings_no_missing_file_back", t_a_disk_error_brings_no_missing_file_back},
            {"a_new_writer_with_a_disk_error_misses_its_file", t_a_new_writer_with_a_disk_error_misses_its_file},
            {"a_cut_of_one_list_leaves_the_files_of_the_other", t_a_cut_of_one_list_leaves_the_files_of_the_other},
            {"an_event_that_names_two_files_needs_both", t_an_event_that_names_two_files_needs_both},
            {"an_event_with_two_files_needs_two_free_places", t_an_event_with_two_files_needs_two_free_places},
            {"a_new_source_tells_a_missing_file_again", t_a_new_source_tells_a_missing_file_again},
            {"init_refuses", t_init_refuses})
