#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "ctest/ctest.h"
#include "lib/ds/explorepick/explorepick.h"
#include "lib/sim/simrng/simrng.h"

enum {
    NOBODY = 999,
    MANY = 100,
    DRAWS = 10000,
    RANDOM_SEED = 1146,
    MACHINES = 4,
    MACHINE_PIECES = 25000,
    MACHINE_RANGE = 1000000,
    ALL_PIECES = MACHINES * MACHINE_PIECES,
    ODD_RANKS = 3
};

static explorepick_row g_rows[EXPLOREPICK_ROWS + 1];
static uint32_t g_chosen[EXPLOREPICK_ROWS + 1];
static uint32_t g_seeds[ALL_PIECES];

static const explorepick_rank g_odd_ranks[ODD_RANKS] = {(explorepick_rank)0, (explorepick_rank)5, (explorepick_rank)99};

static explorepick_row plain(uint64_t number, explorepick_rank rank) {
    return (explorepick_row){.number = number, .version = 1, .weight = 1, .rank = rank};
}

static explorepick_row dull(uint64_t number, explorepick_rank rank) {
    explorepick_row row = plain(number, rank);
    row.dull_pieces = EXPLOREPICK_DULL_PIECES;
    return row;
}

static explorepick_choice next_of(uint32_t count, uint64_t draw) {
    explorepick_table table = {g_rows, count};
    return explorepick_next(&table, draw);
}

static uint32_t chosen(uint32_t count, uint64_t draw) {
    explorepick_choice choice = next_of(count, draw);
    return choice.found ? choice.row : NOBODY;
}

static void same_counts(ctest_t *test, const explorepick_row *row, const explorepick_row *wanted) {
    CHECK_EQ_U64(test, row->pieces, wanted->pieces);
    CHECK_EQ_U64(test, row->dull_pieces, wanted->dull_pieces);
    CHECK_EQ_U64(test, row->dropped, wanted->dropped);
    CHECK_EQ_U64(test, row->steps, wanted->steps);
    CHECK_EQ_U64(test, row->finds, wanted->finds);
}

static void same_row(ctest_t *test, const explorepick_row *row, const explorepick_row *wanted) {
    same_counts(test, row, wanted);
    CHECK_EQ_U64(test, row->number, wanted->number);
    CHECK_EQ_U64(test, row->version, wanted->version);
    CHECK_EQ_U64(test, row->next_piece, wanted->next_piece);
    CHECK_EQ_U64(test, row->kind, wanted->kind);
    CHECK_EQ_U64(test, row->weight, wanted->weight);
    CHECK_EQ_U64(test, row->rank, wanted->rank);
    CHECK(test, row->paused == wanted->paused);
}

static void nothing(ctest_t *test, explorepick_choice choice) {
    CHECK(test, !choice.found);
    CHECK_EQ_U64(test, choice.row, 0);
    CHECK_EQ_U64(test, choice.seed, 0);
    CHECK_EQ_U64(test, choice.piece, 0);
}

static void t_r11_changed_today_comes_before_release_production_and_the_rest(ctest_t *test) {
    static const explorepick_rank ranks[] = {EXPLOREPICK_LIVE, EXPLOREPICK_CHANGED, EXPLOREPICK_REST, EXPLOREPICK_RELEASING};
    static const uint32_t order[] = {1, 3, 0, 2};
    for (uint32_t index = 0; index < 4; index++) g_rows[index] = plain(index, ranks[index]);
    for (uint64_t draw = 1; draw < 10; draw++) CHECK_EQ_U64(test, chosen(4, draw), 1);
    for (uint32_t turn = 0; turn < 4; turn++) {
        for (uint64_t draw = 1; draw < 40; draw += 10) CHECK_EQ_U64(test, chosen(4, draw), order[turn]);
        g_rows[order[turn]].dull_pieces = EXPLOREPICK_DULL_PIECES;
    }
}

static void t_a_dull_app_gives_its_time_to_another(ctest_t *test) {
    explorepick_result result = {.version = 1, .pieces = 1};
    g_rows[0] = plain(0, EXPLOREPICK_CHANGED);
    g_rows[1] = plain(1, EXPLOREPICK_REST);
    for (uint32_t piece = 0; piece < 19; piece++) CHECK(test, explorepick_ended(&g_rows[0], &result));
    for (uint64_t draw = 1; draw < 30; draw += 10) CHECK_EQ_U64(test, chosen(2, draw), 0);
    CHECK(test, explorepick_ended(&g_rows[0], &result));
    for (uint64_t draw = 1; draw < 30; draw += 10) CHECK_EQ_U64(test, chosen(2, draw), 1);
}

static void t_something_new_makes_a_row_fresh(ctest_t *test) {
    explorepick_result fresh = {.version = 1, .pieces = 1, .new_things = 1};
    explorepick_result known = {.version = 1, .pieces = 3, .finds = 5, .steps = 40, .dropped = 2};
    explorepick_row row = plain(0, EXPLOREPICK_CHANGED);
    row.dull_pieces = 25;
    CHECK(test, explorepick_ended(&row, &fresh));
    CHECK_EQ_U64(test, row.dull_pieces, 0);
    row.dull_pieces = 19;
    CHECK(test, explorepick_ended(&row, &known));
    CHECK_EQ_U64(test, row.dull_pieces, 22);
    CHECK_EQ_U64(test, row.pieces, 4);
    CHECK_EQ_U64(test, row.finds, 5);
    CHECK_EQ_U64(test, row.steps, 40);
    CHECK_EQ_U64(test, row.dropped, 2);
}

static void t_a_new_version_is_fresh_again(ctest_t *test) {
    explorepick_row before = {.number = 7, .version = 1, .next_piece = 1000020, .pieces = 20, .dull_pieces = 20, .dropped = 2};
    explorepick_row after = {.number = 7, .version = 2, .next_piece = 1000020};
    before.steps = 9;
    before.finds = 1;
    before.kind = after.kind = 3;
    before.weight = after.weight = 5;
    before.rank = after.rank = EXPLOREPICK_CHANGED;
    before.paused = after.paused = true;
    g_rows[0] = before;
    explorepick_renew(&g_rows[0], 1);
    same_row(test, &g_rows[0], &before);
    explorepick_renew(&g_rows[0], 2);
    same_row(test, &g_rows[0], &after);
    g_rows[0].paused = false;
    g_rows[1] = plain(1, EXPLOREPICK_RELEASING);
    CHECK_EQ_U64(test, chosen(2, 1), 0);
}

static void t_a_late_result_of_the_old_version_changes_nothing(ctest_t *test) {
    explorepick_result late = {.version = 1, .pieces = 1, .steps = 8, .new_things = 7, .finds = 1, .dropped = 1};
    explorepick_row row = dull(7, EXPLOREPICK_LIVE);
    explorepick_row before;
    row.version = 2;
    before = row;
    CHECK(test, !explorepick_ended(&row, &late));
    same_row(test, &row, &before);
}

static uint32_t others_of(ctest_t *test, simrng_t *random) {
    uint32_t others = 0;
    g_rows[0] = plain(0, EXPLOREPICK_CHANGED);
    for (uint32_t index = 0; index < MANY; index++) g_chosen[index] = 0;
    for (uint32_t index = 1; index < MANY; index++) g_rows[index] = dull(index, EXPLOREPICK_CHANGED);
    for (uint64_t draw = 0; draw < DRAWS; draw++) {
        uint32_t row = chosen(MANY, random != NULL ? simrng_u64(random) : draw);
        CHECK(test, row < MANY);
        if (row < MANY) g_chosen[row]++;
    }
    for (uint32_t index = 1; index < MANY; index++) others += g_chosen[index];
    return others;
}

static void t_one_piece_in_ten_goes_anywhere(ctest_t *test) {
    simrng_t random;
    uint32_t others = others_of(test, NULL);
    CHECK_EQ_U64(test, others, 990);
    CHECK_EQ_U64(test, g_chosen[0], 9010);
    for (uint32_t index = 1; index < MANY; index++) CHECK_EQ_U64(test, g_chosen[index], 10);
    simrng_seed(&random, RANDOM_SEED);
    others = others_of(test, &random);
    CHECK(test, others >= 800 && others <= 1200);
}

static void t_one_piece_in_ten_does_not_look_at_the_weight(ctest_t *test) {
    g_rows[0] = dull(0, EXPLOREPICK_CHANGED);
    g_rows[0].weight = 1000;
    g_rows[1] = plain(1, EXPLOREPICK_REST);
    CHECK_EQ_U64(test, chosen(2, 0), 0);
    CHECK_EQ_U64(test, chosen(2, 10), 1);
    CHECK_EQ_U64(test, chosen(2, 20), 0);
}

static void t_inside_a_rank_by_weight_and_0_is_1(ctest_t *test) {
    static const uint32_t wanted[] = {0, 0, 0, 1, 2, 0};
    for (uint32_t index = 0; index < 3; index++) g_rows[index] = plain(index, EXPLOREPICK_LIVE);
    g_rows[0].weight = 3;
    g_rows[2].weight = 0;
    for (uint32_t turn = 0; turn < 6; turn++) CHECK_EQ_U64(test, chosen(3, turn * 10u + 1u), wanted[turn]);
}

static void t_when_all_are_dull_they_share_by_weight(ctest_t *test) {
    static const uint32_t wanted[] = {0, 0, 1, 0};
    g_rows[0] = dull(0, EXPLOREPICK_CHANGED);
    g_rows[0].weight = 2;
    g_rows[1] = dull(1, EXPLOREPICK_REST);
    for (uint32_t turn = 0; turn < 4; turn++) CHECK_EQ_U64(test, chosen(2, turn * 10u + 1u), wanted[turn]);
}

static void t_an_unknown_rank_is_the_rest(ctest_t *test) {
    for (uint32_t index = 0; index < ODD_RANKS; index++) {
        g_rows[0] = plain(0, g_odd_ranks[index]);
        g_rows[1] = plain(1, EXPLOREPICK_LIVE);
        CHECK_EQ_U64(test, chosen(2, 1), 1);
        CHECK_EQ_U64(test, chosen(2, 11), 1);
        g_rows[1].rank = EXPLOREPICK_REST;
        CHECK_EQ_U64(test, chosen(2, 1), 0);
        CHECK_EQ_U64(test, chosen(2, 11), 1);
    }
}

static void t_r3_a_dropped_piece_loses_only_its_seed(ctest_t *test) {
    explorepick_result result = {.version = 1, .dropped = 1, .steps = 7, .new_things = 3, .finds = 1};
    explorepick_row wanted = plain(7, EXPLOREPICK_CHANGED);
    explorepick_choice first;
    explorepick_choice second;
    wanted.dull_pieces = 19;
    wanted.pieces = 19;
    wanted.steps = 50;
    g_rows[0] = wanted;
    first = next_of(1, 1);
    CHECK(test, explorepick_ended(&g_rows[0], &result));
    wanted.dropped = 1;
    wanted.next_piece = 1;
    same_row(test, &g_rows[0], &wanted);
    second = next_of(1, 1);
    CHECK(test, first.found && second.found);
    CHECK_EQ_U64(test, second.piece, first.piece + 1);
    CHECK(test, first.seed != second.seed);
}

static void t_pieces_that_run_at_once_have_their_own_seeds(ctest_t *test) {
    static const uint32_t seeds[] = {626768366, 244802355, 862836343};
    g_rows[0] = plain(7, EXPLOREPICK_CHANGED);
    for (uint32_t piece = 0; piece < 3; piece++) {
        explorepick_choice choice = next_of(1, piece);
        CHECK_EQ_U64(test, choice.piece, piece);
        CHECK_EQ_U64(test, choice.seed, seeds[piece]);
    }
}

static uint32_t seed_at(uint64_t number, uint64_t version, uint64_t piece) {
    g_rows[0] = plain(number, EXPLOREPICK_CHANGED);
    g_rows[0].version = version;
    g_rows[0].next_piece = piece;
    return next_of(1, 1).seed;
}

static void t_the_seed_hangs_on_row_and_version(ctest_t *test) {
    CHECK_EQ_U64(test, seed_at(7, 2, 0), 83210317);
    CHECK_EQ_U64(test, seed_at(8, 1, 0), 877913177);
    CHECK_EQ_U64(test, seed_at(0, 0, 0), 1);
    CHECK_EQ_U64(test, seed_at(7, 1, 999999998), 8734378);
    CHECK_EQ_U64(test, seed_at(7, 1, 999999999), 626768366);
}

static int by_size(const void *left, const void *right) {
    const uint32_t *one = left;
    const uint32_t *two = right;
    return (*one > *two) - (*one < *two);
}

static void t_no_seed_comes_twice(ctest_t *test) {
    uint32_t count = 0;
    uint32_t twice = 0;
    for (uint32_t machine = 0; machine < MACHINES; machine++) {
        g_rows[0] = plain(7, EXPLOREPICK_CHANGED);
        g_rows[0].next_piece = (uint64_t)machine * MACHINE_RANGE;
        for (uint64_t draw = 0; draw < MACHINE_PIECES; draw++) g_seeds[count++] = next_of(1, draw).seed;
    }
    qsort(g_seeds, ALL_PIECES, sizeof g_seeds[0], by_size);
    for (uint32_t index = 1; index < ALL_PIECES; index++) twice += g_seeds[index] == g_seeds[index - 1] ? 1u : 0u;
    CHECK_EQ_U64(test, twice, 0);
    CHECK_EQ_U64(test, g_seeds[0], 4817);
    CHECK_EQ_U64(test, g_seeds[ALL_PIECES - 1], 999993237);
}

static void t_a_paused_row_is_never_chosen(ctest_t *test) {
    for (uint32_t index = 0; index < 3; index++) g_rows[index] = plain(index, EXPLOREPICK_CHANGED);
    g_rows[0].paused = true;
    g_rows[1].rank = EXPLOREPICK_REST;
    g_rows[2].paused = true;
    for (uint64_t draw = 0; draw < 1000; draw++) CHECK_EQ_U64(test, chosen(3, draw), 1);
    g_rows[1].dull_pieces = EXPLOREPICK_DULL_PIECES;
    for (uint64_t draw = 0; draw < 1000; draw++) CHECK_EQ_U64(test, chosen(3, draw), 1);
}

static void t_paused_rows_only_give_nothing(ctest_t *test) {
    explorepick_table empty = {NULL, 0};
    g_rows[0] = plain(7, EXPLOREPICK_CHANGED);
    g_rows[0].paused = true;
    for (uint64_t draw = 0; draw < 2; draw++) {
        nothing(test, next_of(1, draw));
        nothing(test, explorepick_next(&empty, draw));
    }
    CHECK_EQ_U64(test, g_rows[0].next_piece, 0);
}

static void t_a_table_that_is_too_long_gives_nothing(ctest_t *test) {
    uint64_t given = 0;
    for (uint32_t index = 0; index <= EXPLOREPICK_ROWS; index++) g_rows[index] = plain(index, EXPLOREPICK_CHANGED);
    nothing(test, next_of(EXPLOREPICK_ROWS + 1, 0));
    nothing(test, next_of(EXPLOREPICK_ROWS + 1, 1));
    for (uint32_t index = 0; index <= EXPLOREPICK_ROWS; index++) given += g_rows[index].next_piece;
    CHECK_EQ_U64(test, given, 0);
}

static void t_a_full_table(ctest_t *test) {
    for (uint32_t index = 0; index < EXPLOREPICK_ROWS; index++) g_rows[index] = plain(index, EXPLOREPICK_CHANGED);
    CHECK_EQ_U64(test, chosen(EXPLOREPICK_ROWS, 10231), 1023);
    CHECK_EQ_U64(test, chosen(EXPLOREPICK_ROWS, 10241), 0);
    for (uint32_t index = 0; index < EXPLOREPICK_ROWS; index++) g_rows[index].weight = UINT32_MAX;
    CHECK_EQ_U64(test, chosen(EXPLOREPICK_ROWS, UINT64_MAX), 409);
}

static void t_counts_stop_at_the_largest_number(ctest_t *test) {
    explorepick_result result = {.version = 1, .pieces = 3, .steps = 3, .finds = 3, .dropped = 3};
    explorepick_row row = plain(7, EXPLOREPICK_CHANGED);
    explorepick_row wanted = row;
    row.pieces = row.dull_pieces = row.dropped = row.steps = row.finds = UINT64_MAX - 1;
    wanted.pieces = wanted.dull_pieces = wanted.dropped = wanted.steps = wanted.finds = UINT64_MAX;
    CHECK(test, explorepick_ended(&row, &result));
    same_row(test, &row, &wanted);
}

CTEST_SUITE("explorepick",
            {"r11_changed_today_comes_before_release_production_and_the_rest",
             t_r11_changed_today_comes_before_release_production_and_the_rest},
            {"a_dull_app_gives_its_time_to_another", t_a_dull_app_gives_its_time_to_another},
            {"something_new_makes_a_row_fresh", t_something_new_makes_a_row_fresh},
            {"a_new_version_is_fresh_again", t_a_new_version_is_fresh_again},
            {"a_late_result_of_the_old_version_changes_nothing", t_a_late_result_of_the_old_version_changes_nothing},
            {"one_piece_in_ten_goes_anywhere", t_one_piece_in_ten_goes_anywhere},
            {"one_piece_in_ten_does_not_look_at_the_weight", t_one_piece_in_ten_does_not_look_at_the_weight},
            {"inside_a_rank_by_weight_and_0_is_1", t_inside_a_rank_by_weight_and_0_is_1},
            {"when_all_are_dull_they_share_by_weight", t_when_all_are_dull_they_share_by_weight},
            {"an_unknown_rank_is_the_rest", t_an_unknown_rank_is_the_rest},
            {"r3_a_dropped_piece_loses_only_its_seed", t_r3_a_dropped_piece_loses_only_its_seed},
            {"pieces_that_run_at_once_have_their_own_seeds", t_pieces_that_run_at_once_have_their_own_seeds},
            {"the_seed_hangs_on_row_and_version", t_the_seed_hangs_on_row_and_version},
            {"no_seed_comes_twice", t_no_seed_comes_twice},
            {"a_paused_row_is_never_chosen", t_a_paused_row_is_never_chosen},
            {"paused_rows_only_give_nothing", t_paused_rows_only_give_nothing},
            {"a_table_that_is_too_long_gives_nothing", t_a_table_that_is_too_long_gives_nothing},
            {"a_full_table", t_a_full_table},
            {"counts_stop_at_the_largest_number", t_counts_stop_at_the_largest_number})
