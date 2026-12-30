#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/worktree/catalog/worktree_read.h"
#include "lib/rt/evcat/evcat.h"

enum { PATH_BYTES = 3, TEXT_BYTES = 4, FOUND_BYTES = 90 };

static unsigned char payload[sizeof(worktree_edited) + PATH_BYTES + TEXT_BYTES];
static worktree_edited piece;

static bool holds(ctest_t *test) {
    uint32_t bytes = (uint32_t)sizeof piece + PATH_BYTES + piece.text_bytes;
    memcpy(payload, &piece, sizeof piece);
    memcpy(payload + sizeof piece, "a/btext", PATH_BYTES + TEXT_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&worktree_edited_entry, payload, bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&worktree_edited_entry, payload, bytes), EVCAT_VALID);
    return worktree_record_holds(&worktree_edited_entry, payload, bytes);
}

static void take_out(uint16_t number, uint8_t last) {
    piece = (worktree_edited){.workspace = 1, .edit = 1, .added = FOUND_BYTES, .size = FOUND_BYTES, .path_bytes = PATH_BYTES, .piece = number,
                              .last = last, .mode = WORKTREE_MODE_PLAIN, .made_by = WORKTREE_MADE_BY_WORD, .taken_out = 1};
    piece.digest[0] = last;
}

static void change_old_file(void) {
    piece.mode_before = WORKTREE_MODE_PLAIN;
    piece.before[0] = 2;
    piece.removed = TEXT_BYTES;
}

static void expect_no_digest(ctest_t *test, uint16_t number, uint8_t last) {
    take_out(number, last);
    CHECK(test, holds(test));
    piece.after[0] = 1;
    CHECK(test, !holds(test));
    take_out(number, last);
    piece.after[WORKTREE_DIGEST_BYTES - 1] = 1;
    CHECK(test, !holds(test));
    take_out(number, last);
    change_old_file();
    CHECK(test, holds(test));
    piece.after[0] = piece.before[0];
    CHECK(test, !holds(test));
    take_out(number, last);
    piece.digest[0] = last == 0;
    CHECK(test, !holds(test));
}

static void t_a_file_that_was_taken_out_leaves_no_digest(ctest_t *test) {
    expect_no_digest(test, 1, 0);
    expect_no_digest(test, 2, 0);
    expect_no_digest(test, 3, 1);
}

static void t_only_a_file_with_bytes_can_be_taken_out(ctest_t *test) {
    static const uint8_t modes[] = {WORKTREE_MODE_GONE, WORKTREE_MODE_PLAIN, WORKTREE_MODE_EXECUTABLE, WORKTREE_MODE_LINK, WORKTREE_MODE_REPOSITORY};
    for (size_t index = 0; index < sizeof modes / sizeof modes[0]; index++) {
        bool has_bytes = modes[index] != WORKTREE_MODE_GONE && modes[index] != WORKTREE_MODE_REPOSITORY;
        take_out(1, 0);
        change_old_file();
        piece.mode = modes[index];
        piece.added = 0;
        piece.size = 0;
        CHECK_EQ_I64(test, holds(test), has_bytes);
    }
}

static void t_a_new_file_that_was_taken_out_keeps_its_lengths(ctest_t *test) {
    for (uint8_t made_by = WORKTREE_MADE_BY_WORD; made_by <= WORKTREE_MADE_BY_TAKE_OVER; made_by++) {
        take_out(1, 0);
        piece.made_by = made_by;
        CHECK(test, holds(test));
    }
}

static void keep_content(uint8_t made_by) {
    piece = (worktree_edited){.workspace = 1, .edit = 1, .size = FOUND_BYTES, .before = {1}, .after = {1}, .path_bytes = PATH_BYTES, .piece = 1,
                              .mode = WORKTREE_MODE_PLAIN, .mode_before = WORKTREE_MODE_PLAIN, .made_by = made_by};
}

static void put_in(void) {
    piece.added = TEXT_BYTES;
    piece.text_bytes = TEXT_BYTES;
}

static void t_equal_digests_have_no_bytes(ctest_t *test) {
    for (uint8_t made_by = WORKTREE_MADE_BY_WORD; made_by <= WORKTREE_MADE_BY_TAKE_OVER; made_by++) {
        keep_content(made_by);
        CHECK(test, holds(test));
        piece.removed = TEXT_BYTES;
        CHECK(test, !holds(test));
        put_in();
        CHECK(test, !holds(test));
        piece.after[0] = 2;
        CHECK(test, holds(test));
        keep_content(made_by);
        put_in();
        CHECK(test, !holds(test));
    }
}

static void t_only_a_move_has_no_place_for_equal_digests(ctest_t *test) {
    for (uint8_t made_by = WORKTREE_MADE_BY_WORD; made_by <= WORKTREE_MADE_BY_TAKE_OVER; made_by++) {
        keep_content(made_by);
        piece.place = 2;
        CHECK_EQ_I64(test, holds(test), made_by != WORKTREE_MADE_BY_MOVE);
    }
}

static void t_the_last_piece_of_a_script_may_change_nothing(ctest_t *test) {
    for (uint8_t made_by = WORKTREE_MADE_BY_WORD; made_by <= WORKTREE_MADE_BY_TAKE_OVER; made_by++) {
        keep_content(made_by);
        piece.last = 1;
        piece.digest[0] = 1;
        CHECK_EQ_I64(test, holds(test), made_by == WORKTREE_MADE_BY_WORD || made_by == WORKTREE_MADE_BY_SCRIPT);
    }
}

CTEST_SUITE("worktree_pieces",
            {"a_file_that_was_taken_out_leaves_no_digest", t_a_file_that_was_taken_out_leaves_no_digest},
            {"only_a_file_with_bytes_can_be_taken_out", t_only_a_file_with_bytes_can_be_taken_out},
            {"a_new_file_that_was_taken_out_keeps_its_lengths", t_a_new_file_that_was_taken_out_keeps_its_lengths},
            {"equal_digests_have_no_bytes", t_equal_digests_have_no_bytes},
            {"only_a_move_has_no_place_for_equal_digests", t_only_a_move_has_no_place_for_equal_digests},
            {"the_last_piece_of_a_script_may_change_nothing", t_the_last_piece_of_a_script_may_change_nothing})
