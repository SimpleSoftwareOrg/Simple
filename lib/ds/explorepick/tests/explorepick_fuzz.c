#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/explorepick/explorepick.h"

enum { ROWS = 8, WEIGHTS = 8, PLACES = ROWS * WEIGHTS, ORDERS = 64, DRAW_BYTES = 8, VERSIONS = 3, RANKS = 6, DULL = 20, SOME = 4 };

typedef struct fuzz_row {
    uint8_t version;
    uint8_t rank;
    uint8_t weight;
    uint8_t paused;
    uint8_t dull;
} fuzz_row;

typedef struct fuzz_order {
    uint8_t what;
    uint8_t draw[DRAW_BYTES];
    uint8_t row;
    uint8_t pieces;
    uint8_t seen;
} fuzz_order;

typedef struct fuzz_input {
    uint8_t count;
    fuzz_row rows[ROWS];
    fuzz_order orders[ORDERS];
} fuzz_input;

static fuzz_input g_input;
static explorepick_row g_rows[ROWS];
static explorepick_row g_plain[ROWS];
static uint32_t g_places[PLACES];
static uint32_t g_length;
static uint32_t g_count;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void fill_rows(void) {
    g_count = g_input.count % (ROWS + 1u);
    for (uint32_t index = 0; index < ROWS; index++) {
        const fuzz_row *from = &g_input.rows[index];
        g_rows[index] = (explorepick_row){
            .number = index + 1u,
            .version = from->version % VERSIONS,
            .next_piece = (uint64_t)index * (EXPLOREPICK_SEEDS - 1),
            .dull_pieces = 15u + from->dull % 8u,
            .kind = index,
            .weight = from->weight % WEIGHTS,
            .rank = (explorepick_rank)(from->rank % RANKS),
            .paused = from->paused % SOME == 1,
        };
        g_plain[index] = g_rows[index];
    }
}

static void put_place(uint32_t index, uint32_t times) {
    for (uint32_t turn = 0; turn < times; turn++) g_places[g_length++] = index;
}

static uint32_t plain_times(const explorepick_row *row) {
    return row->weight == 0 ? 1 : row->weight;
}

static void put_rank(uint32_t rank) {
    for (uint32_t index = 0; index < g_count; index++) {
        const explorepick_row *row = &g_plain[index];
        uint32_t own = row->rank == 0 || row->rank == 5 ? 4 : row->rank;
        if (!row->paused && row->dull_pieces < DULL && own == rank) put_place(index, plain_times(row));
    }
}

static void put_all(bool by_weight) {
    for (uint32_t index = 0; index < g_count; index++) {
        const explorepick_row *row = &g_plain[index];
        if (!row->paused) put_place(index, by_weight ? plain_times(row) : 1);
    }
}

static void put_places(uint64_t draw) {
    g_length = 0;
    if (draw % 10 == 0) {
        put_all(false);
        return;
    }
    for (uint32_t rank = 1; rank <= 4 && g_length == 0; rank++) put_rank(rank);
    if (g_length == 0) put_all(true);
}

static void order_next(const fuzz_order *order) {
    explorepick_table table = {g_rows, g_count};
    explorepick_choice choice;
    uint64_t draw = 0;
    memcpy(&draw, order->draw, sizeof draw);
    put_places(draw);
    choice = explorepick_next(&table, draw);
    require(choice.found == (g_length != 0));
    if (g_length == 0) {
        require(choice.row == 0 && choice.seed == 0 && choice.piece == 0);
        return;
    }
    require(choice.row == g_places[draw / 10 % g_length]);
    require(choice.seed >= 1 && choice.seed <= 999999999);
    require(choice.piece == g_plain[choice.row].next_piece);
    g_plain[choice.row].next_piece++;
}

static void plain_ended(explorepick_row *row, const explorepick_result *result) {
    row->dropped += result->dropped;
    if (result->pieces > 0) {
        row->pieces += result->pieces;
        row->dull_pieces += result->pieces;
        row->steps += result->steps;
        row->finds += result->finds;
        if (result->new_things > 0) row->dull_pieces = 0;
    }
}

static void order_ended(const fuzz_order *order, uint32_t index) {
    explorepick_result result = {
        .version = order->row / ROWS % VERSIONS,
        .steps = order->seen,
        .new_things = order->seen % SOME == 1,
        .finds = order->seen / SOME % SOME,
        .pieces = order->pieces % SOME,
        .dropped = order->pieces / SOME % SOME,
    };
    bool same = g_plain[index].version == result.version;
    if (same) plain_ended(&g_plain[index], &result);
    require(explorepick_ended(&g_rows[index], &result) == same);
}

static void order_renew(const fuzz_order *order, uint32_t index) {
    explorepick_row *row = &g_plain[index];
    uint64_t version = order->row / ROWS % VERSIONS;
    if (row->version != version) {
        *row = (explorepick_row){
            .number = row->number,
            .version = version,
            .next_piece = row->next_piece,
            .kind = row->kind,
            .weight = row->weight,
            .rank = row->rank,
            .paused = row->paused,
        };
    }
    explorepick_renew(&g_rows[index], version);
}

static void require_same(const explorepick_row *left, const explorepick_row *right) {
    require(left->number == right->number);
    require(left->version == right->version);
    require(left->next_piece == right->next_piece);
    require(left->pieces == right->pieces);
    require(left->dull_pieces == right->dull_pieces);
    require(left->dropped == right->dropped);
    require(left->steps == right->steps);
    require(left->finds == right->finds);
    require(left->kind == right->kind);
    require(left->weight == right->weight);
    require(left->rank == right->rank);
    require(left->paused == right->paused);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    if (size != 0) memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    fill_rows();
    for (uint32_t turn = 0; turn < ORDERS; turn++) {
        const fuzz_order *order = &g_input.orders[turn];
        uint32_t index = order->row % ROWS;
        if (order->what % SOME == 2) order_ended(order, index);
        if (order->what % SOME == 3) order_renew(order, index);
        if (order->what % SOME < 2) order_next(order);
        for (uint32_t row = 0; row < ROWS; row++) require_same(&g_rows[row], &g_plain[row]);
    }
    return 0;
}
