#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/personseal/tests/personseal_kit.h"

enum {
    PIECE = 16384,
    SEALED_PIECE = PIECE + 28,
    LONG_MOST = 2 * PIECE + 1,
    LONG_SEALED = LONG_MOST + 3 * 28,
    GUARD_BYTES = 8,
    GUARD = 0xC3,
    PATTERN = 251
};

static uint8_t long_text[LONG_MOST];
static uint8_t long_sealed[LONG_SEALED + GUARD_BYTES];
static uint8_t long_opened[LONG_MOST + GUARD_BYTES];
static uint8_t long_nonce[PERSONSEAL_NONCE_BYTES];

static core_str_t text_of(size_t length) {
    for (size_t place = 0; place < sizeof long_text; place++) long_text[place] = place % PATTERN;
    return personseal_kit_view(long_text, length);
}

static personseal_rc sealed_with(personseal_pieces *pieces, const personseal_label *label) {
    personseal_rc result = PERSONSEAL_OK;
    while (personseal_pieces_next(pieces)) {
        long_nonce[0]++;
        result = personseal_seal((personseal_key){personseal_kit_key, long_nonce}, label, pieces->piece, &pieces->part);
    }
    return result;
}

static personseal_rc opened_with(personseal_pieces *pieces, const personseal_label *label) {
    personseal_rc result = PERSONSEAL_OK;
    while (personseal_pieces_next(pieces)) result = personseal_open(personseal_kit_key, label, pieces->piece, &pieces->part);
    return result;
}

static core_str_t sealed_long(ctest_t *test, const personseal_label *label, size_t length) {
    personseal_pieces pieces;
    personseal_room sealed = {long_sealed, personseal_sealed_bytes(length), 1};
    memset(long_sealed, GUARD, sizeof long_sealed);
    memset(long_nonce, 0, sizeof long_nonce);
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, text_of(length), &sealed), PERSONSEAL_OK);
    CHECK_EQ_U64(test, sealed.length, 0);
    CHECK_EQ_I64(test, sealed_with(&pieces, label), PERSONSEAL_OK);
    for (size_t place = 0; place < GUARD_BYTES; place++) CHECK_EQ_U64(test, long_sealed[sealed.capacity + place], GUARD);
    return personseal_kit_view(long_sealed, sealed.length);
}

static personseal_rc opened_long(ctest_t *test, const personseal_label *label, core_str_t blob, personseal_room *text) {
    personseal_pieces pieces;
    *text = (personseal_room){long_opened, personseal_opened_bytes(blob.len), 1};
    memset(long_opened, GUARD, sizeof long_opened);
    CHECK_EQ_I64(test, personseal_pieces_open(&pieces, blob, text), PERSONSEAL_OK);
    CHECK_EQ_U64(test, text->length, 0);
    personseal_rc result = opened_with(&pieces, label);
    CHECK(test, !personseal_pieces_next(&pieces));
    for (size_t place = 0; place < GUARD_BYTES; place++) CHECK_EQ_U64(test, long_opened[text->capacity + place], GUARD);
    return result;
}

static size_t bytes_left(size_t length) {
    size_t left = 0;
    for (size_t place = 0; place < length; place++) left += long_opened[place] != 0 ? 1u : 0u;
    return left;
}

static void t_comes_back(ctest_t *test) {
    static const size_t lengths[][2] = {
        {1, 1}, {PIECE - 1, 1}, {PIECE, 1}, {PIECE + 1, 2}, {2 * PIECE - 1, 2}, {2 * PIECE, 2}, {2 * PIECE + 1, 3}};
    personseal_label label = personseal_kit_label(PERSONSEAL_FILE_PIECE);
    for (size_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        size_t length = lengths[index][0];
        personseal_room text;
        core_str_t blob = sealed_long(test, &label, length);
        CHECK_EQ_U64(test, blob.len, length + 28u * lengths[index][1]);
        CHECK_EQ_U64(test, long_nonce[0], lengths[index][1]);
        CHECK_EQ_U64(test, personseal_opened_bytes(blob.len), length);
        CHECK_EQ_I64(test, opened_long(test, &label, blob, &text), PERSONSEAL_OK);
        CHECK_EQ_MEM(test, long_opened, text.length, long_text, length);
    }
}

static void t_each_for_itself(ctest_t *test) {
    personseal_label label = personseal_kit_label(PERSONSEAL_PROOF);
    core_str_t blob = sealed_long(test, &label, LONG_MOST);
    core_str_t second = {blob.ptr + SEALED_PIECE, SEALED_PIECE};
    core_str_t last = {blob.ptr + 2u * SEALED_PIECE, 29};
    CHECK_EQ_U64(test, blob.len, 2u * SEALED_PIECE + 29u);
    CHECK_EQ_I64(test, personseal_kit_open(&label, (core_str_t){blob.ptr, SEALED_PIECE}), PERSONSEAL_OK);
    CHECK(test, core_str_eq(personseal_kit_opened(), personseal_kit_view(long_text, PIECE)));
    CHECK_EQ_I64(test, personseal_kit_open(&label, second), PERSONSEAL_OK);
    CHECK(test, core_str_eq(personseal_kit_opened(), personseal_kit_view(long_text + PIECE, PIECE)));
    CHECK_EQ_I64(test, personseal_kit_open(&label, last), PERSONSEAL_OK);
    CHECK(test, core_str_eq(personseal_kit_opened(), personseal_kit_view(long_text + 2u * PIECE, 1)));
}

static void t_damaged(ctest_t *test) {
    static const size_t places[] = {0, SEALED_PIECE, 2u * SEALED_PIECE};
    personseal_label label = personseal_kit_label(PERSONSEAL_REQUEST_WORDS);
    core_str_t blob = sealed_long(test, &label, LONG_MOST);
    personseal_room text;
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        long_sealed[places[index]] ^= 1u;
        CHECK_EQ_I64(test, opened_long(test, &label, blob, &text), PERSONSEAL_DAMAGED);
        CHECK_EQ_U64(test, text.length, 0);
        CHECK_EQ_U64(test, bytes_left(index * PIECE + 1u), 0);
        long_sealed[places[index]] ^= 1u;
    }
    label.text_sort = PERSONSEAL_PROOF;
    CHECK_EQ_I64(test, opened_long(test, &label, blob, &text), PERSONSEAL_DAMAGED);
    CHECK_EQ_U64(test, text.length, 0);
}

static void t_place_not_sealed(ctest_t *test) {
    static uint8_t swapped[2 * SEALED_PIECE];
    personseal_label label = personseal_kit_label(PERSONSEAL_PROOF);
    core_str_t blob = sealed_long(test, &label, LONG_MOST);
    personseal_room text;
    memcpy(swapped, blob.ptr + SEALED_PIECE, SEALED_PIECE);
    memcpy(swapped + SEALED_PIECE, blob.ptr, SEALED_PIECE);
    CHECK_EQ_I64(test, opened_long(test, &label, personseal_kit_view(swapped, sizeof swapped), &text), PERSONSEAL_OK);
    CHECK_EQ_U64(test, text.length, 2 * PIECE);
    CHECK_EQ_MEM(test, long_opened, PIECE, long_text + PIECE, PIECE);
}

static void t_short_sort(ctest_t *test) {
    personseal_label label = personseal_kit_label(PERSONSEAL_REASON);
    personseal_pieces pieces;
    personseal_room sealed = {long_sealed, sizeof long_sealed, 1};
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, text_of(PERSONSEAL_REASON_MOST + 1), &sealed), PERSONSEAL_OK);
    CHECK_EQ_I64(test, sealed_with(&pieces, &label), PERSONSEAL_E_LENGTH);
    CHECK_EQ_U64(test, sealed.length, 0);
    CHECK(test, !personseal_pieces_next(&pieces));
}

static void t_room(ctest_t *test) {
    personseal_pieces pieces;
    personseal_room sealed = {long_sealed, LONG_SEALED - 1, 1};
    personseal_room text = {long_opened, LONG_MOST - 1, 1};
    personseal_room enough = {long_opened, sizeof long_opened, 1};
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, text_of(1), &enough), PERSONSEAL_OK);
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, text_of(LONG_MOST), &sealed), PERSONSEAL_E_ROOM);
    CHECK(test, sealed.length == 0 && !personseal_pieces_next(&pieces));
    CHECK_EQ_I64(test, personseal_pieces_open(&pieces, personseal_kit_view(long_sealed, LONG_SEALED), &text), PERSONSEAL_E_ROOM);
    CHECK(test, text.length == 0 && !personseal_pieces_next(&pieces));
}

static void t_impossible_lengths(ctest_t *test) {
    personseal_pieces pieces;
    personseal_room room = {long_opened, sizeof long_opened, 1};
    for (size_t more = 0; more <= 28u; more++) {
        core_str_t blob = personseal_kit_view(long_sealed, more);
        CHECK_EQ_I64(test, personseal_pieces_open(&pieces, blob, &room), PERSONSEAL_DAMAGED);
        CHECK(test, room.length == 0 && !personseal_pieces_next(&pieces));
        CHECK_EQ_U64(test, personseal_opened_bytes(SEALED_PIECE + more), more == 0 ? PIECE : 0);
    }
    CHECK_EQ_U64(test, personseal_opened_bytes(SEALED_PIECE + 29), PIECE + 1);
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, text_of(0), &room), PERSONSEAL_E_LENGTH);
    CHECK(test, !personseal_pieces_next(&pieces));
    CHECK_EQ_U64(test, personseal_sealed_bytes(SIZE_MAX), 0);
}

static void t_nothing_given(ctest_t *test) {
    personseal_pieces pieces;
    personseal_room room = {long_opened, sizeof long_opened, 1};
    personseal_room nowhere = {NULL, sizeof long_opened, 1};
    core_str_t text = text_of(PIECE);
    CHECK_EQ_I64(test, personseal_pieces_seal(NULL, text, &room), PERSONSEAL_E_ARG);
    CHECK_EQ_U64(test, room.length, 0);
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, text, NULL), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, text, &nowhere), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, (core_str_t){NULL, 1}, &room), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_pieces_open(&pieces, (core_str_t){NULL, 29}, &room), PERSONSEAL_E_ARG);
    CHECK(test, !personseal_pieces_next(&pieces) && !personseal_pieces_next(NULL));
}

static void t_one_place(ctest_t *test) {
    personseal_pieces pieces;
    personseal_room inside = {long_sealed + PIECE - 1, 2 * SEALED_PIECE, 1};
    CHECK_EQ_I64(test, personseal_pieces_seal(&pieces, personseal_kit_view(long_sealed, PIECE), &inside), PERSONSEAL_E_ARG);
    CHECK_EQ_I64(test, personseal_pieces_open(&pieces, personseal_kit_view(long_sealed, PIECE), &inside), PERSONSEAL_E_ARG);
    CHECK(test, !personseal_pieces_next(&pieces));
}

CTEST_SUITE("personseal_pieces", {"a_long_text_comes_back_from_its_pieces", t_comes_back},
            {"each_piece_is_sealed_for_itself", t_each_for_itself},
            {"a_damaged_piece_leaves_nothing_of_the_text", t_damaged},
            {"only_the_digest_of_the_blob_knows_the_places", t_place_not_sealed},
            {"a_sort_with_a_shorter_limit_takes_no_longer_text", t_short_sort},
            {"a_long_text_needs_room_for_all_its_pieces", t_room},
            {"a_length_that_no_text_gives_is_damaged", t_impossible_lengths},
            {"nothing_given_is_refused", t_nothing_given},
            {"a_long_text_and_its_result_may_not_share_their_place", t_one_place})
