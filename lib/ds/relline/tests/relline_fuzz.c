#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/relline/relline.h"

enum { ROWS = 24, FIRST_LANDINGS = 16, STEPS = 24, NUMBERS = STEPS + 2, FIRST_NUMBER = 200, PLACES = 12, KINDS = 4 };

typedef struct fuzz_row {
    uint8_t version;
    uint8_t approved;
    uint8_t touches;
} fuzz_row;

typedef struct fuzz_step {
    uint8_t grows;
    uint8_t kind;
    uint8_t from;
    uint8_t version;
    uint8_t repair;
    uint8_t before;
    uint8_t after;
} fuzz_step;

typedef struct fuzz_input {
    fuzz_row rows[ROWS];
    fuzz_step steps[STEPS];
} fuzz_input;

typedef struct fuzz_wanted {
    relline_rc rc;
    uint32_t place;
    uint32_t added;
} fuzz_wanted;

static fuzz_input g_input;
static relline g_line;
static relline_landed g_rows[ROWS];
static relline_landed g_handed[ROWS];
static relline_change g_gained[ROWS];
static relline_change g_lost[ROWS];
static uint32_t g_holds[NUMBERS];
static uint32_t g_place[NUMBERS];
static uint32_t g_from[NUMBERS];
static uint32_t g_newest;
static uint32_t g_oldest;
static uint32_t g_today;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t bit_of(uint32_t row) {
    return UINT32_C(1) << row;
}

static uint32_t count_bits(uint32_t rows) {
    uint32_t count = 0;
    for (uint32_t row = 0; row < ROWS; row++) count += (rows & bit_of(row)) != 0 ? 1u : 0u;
    return count;
}

static void begin_world(void) {
    for (uint32_t row = 0; row < ROWS; row++) {
        const fuzz_row *input = &g_input.rows[row];
        bool again = row >= FIRST_LANDINGS;
        uint32_t version = again ? g_rows[row - FIRST_LANDINGS].change.version + 1u + input->version % 4u : 1u + input->version % PLACES;
        uint32_t number = FIRST_NUMBER + (again ? row - FIRST_LANDINGS : row);
        g_rows[row].change = (relline_change){.approval = input->approved % 2 == 0 ? 7 : 0, .number = number, .version = version};
        g_rows[row].apps = input->touches % 4 == 0 ? 2 : 3;
    }
    g_newest = 0;
    g_oldest = 1;
    g_today = 1;
    require(relline_begin(&g_line, 0));
}

static bool is_kept(uint32_t number) {
    return number >= g_oldest && number <= g_newest;
}

static uint32_t rows_until(uint32_t version) {
    uint32_t rows = 0;
    for (uint32_t row = 0; row < ROWS; row++) {
        if (g_rows[row].change.version <= version && (g_rows[row].apps & 1u) != 0) rows |= bit_of(row);
    }
    return rows;
}

static uint32_t rows_named(uint32_t number) {
    uint32_t rows = 0;
    for (uint32_t row = 0; row < ROWS; row++) {
        if (g_rows[row].change.number == number) rows |= bit_of(row);
    }
    return rows & rows_until(g_today);
}

static bool has_twice(uint32_t rows) {
    return (rows & (rows >> FIRST_LANDINGS)) != 0;
}

static bool is_full(const relline_order *order) {
    uint32_t open = g_holds[order->from] & ~rows_until(g_place[order->from]);
    return order->repair != 0 && count_bits(open) == RELLINE_REPAIRS;
}

static relline_rc wanted_place(const relline_order *order) {
    bool first = g_newest == 0 && order->from == 0 && order->repair == 0;
    uint32_t least = first ? 1 : g_place[order->from];
    if (!first && !is_kept(order->from)) return RELLINE_NO_SUCH_RELEASE;
    if (order->repair == 0 && order->version < least) return RELLINE_OLDER_PLACE;
    return is_full(order) ? RELLINE_REPAIRS_FULL : RELLINE_DONE;
}

static relline_rc wanted_rc(const relline_order *order, uint32_t added) {
    relline_rc rc = wanted_place(order);
    if (rc != RELLINE_DONE) return rc;
    if (has_twice(added)) return RELLINE_TWICE;
    return order->repair != 0 && added == 0 ? RELLINE_NO_REPAIR : RELLINE_DONE;
}

static fuzz_wanted model_cut(const relline_order *order) {
    uint32_t held = is_kept(order->from) ? g_holds[order->from] : 0;
    uint32_t place = order->repair != 0 ? g_place[order->from] : order->version;
    uint32_t added = (order->repair != 0 ? rows_named(order->repair) : rows_until(order->version)) & ~held;
    return (fuzz_wanted){.rc = wanted_rc(order, added), .place = place, .added = added};
}

static uint32_t rows_of(const relline_change *changes, uint32_t count) {
    uint32_t rows = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t row = 0;
        while (row < ROWS && memcmp(&g_rows[row].change, &changes[index], sizeof changes[index]) != 0) row++;
        require(row < ROWS && (rows & bit_of(row)) == 0);
        rows |= bit_of(row);
    }
    return rows;
}

static void check_release(const relline_order *order, const fuzz_wanted *wanted) {
    const relline_release *release = relline_find(&g_line, g_newest);
    uint32_t unapproved = 0;
    require(release != NULL && release->number == g_newest && release->from == order->from && release->version == wanted->place);
    require(rows_of(release->changes, release->change_count) == wanted->added);
    require(rows_of(release->repairs, release->repair_count) == (g_holds[g_newest] & ~rows_until(wanted->place)));
    for (uint32_t row = 0; row < ROWS; row++) {
        unapproved += (wanted->added & bit_of(row)) != 0 && g_rows[row].change.approval == 0 ? 1u : 0u;
    }
    require(release->unapproved == unapproved && (relline_unapproved(release, unapproved) == NULL));
    require(unapproved == 0 || relline_unapproved(release, unapproved - 1) != NULL);
}

static void check_cut(relline_order *order) {
    fuzz_wanted wanted = model_cut(order);
    relline_answer answer;
    order->landed = g_handed;
    order->program.bytes[0] = 1;
    for (uint32_t row = 0; row < ROWS; row++) {
        if (g_rows[row].change.version > g_today) continue;
        g_handed[order->landed_count] = g_rows[row];
        order->landed_count++;
    }
    answer = relline_cut(&g_line, order);
    require(answer.rc == wanted.rc);
    if (wanted.rc != RELLINE_DONE) return;
    g_newest++;
    g_holds[g_newest] = wanted.added | (order->from != 0 ? g_holds[order->from] : 0u);
    g_place[g_newest] = wanted.place;
    g_from[g_newest] = order->from;
    require(answer.number == g_newest);
    check_release(order, &wanted);
    require(answer.complete == (relline_find(&g_line, g_newest)->unapproved == 0));
}

static void check_forget(void) {
    bool can = g_newest > g_oldest;
    require(relline_forget(&g_line) == (can ? RELLINE_DONE : RELLINE_LAST_ONE));
    if (can) g_oldest++;
}

static relline_rc wanted_way(uint32_t before, uint32_t after) {
    if (!is_kept(before) || !is_kept(after)) return RELLINE_NO_SUCH_RELEASE;
    while (before != after) {
        uint32_t *later = before > after ? &before : &after;
        if (!is_kept(*later)) return RELLINE_NOT_KEPT;
        *later = g_from[*later];
    }
    return RELLINE_DONE;
}

static void check_between(uint32_t before, uint32_t after) {
    relline_difference difference = {.gained = {.rows = g_gained, .room = ROWS}, .lost = {.rows = g_lost, .room = ROWS}};
    relline_rc rc = relline_between(&g_line, before, after, &difference);
    bool done = rc == RELLINE_DONE;
    require(rc == wanted_way(before, after));
    require(rows_of(g_gained, difference.gained.count) == (done ? g_holds[after] & ~g_holds[before] : 0u));
    require(rows_of(g_lost, difference.lost.count) == (done ? g_holds[before] & ~g_holds[after] : 0u));
}

static void step(const fuzz_step *input) {
    relline_order order = {.from = input->from % (g_newest + 2)};
    g_today += input->grows % 2;
    if (input->kind % KINDS == 0) order.repair = FIRST_NUMBER + input->repair % FIRST_LANDINGS;
    else order.version = input->version % (g_today + 1);
    if (input->kind % (KINDS * 2) == KINDS + 1) check_forget();
    else check_cut(&order);
    require(g_line.newest == g_newest && g_line.kept == g_newest + 1 - g_oldest);
    check_between(input->before % (g_newest + 2), input->after % (g_newest + 2));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    begin_world();
    for (uint32_t index = 0; index < STEPS; index++) step(&g_input.steps[index]);
    return 0;
}
