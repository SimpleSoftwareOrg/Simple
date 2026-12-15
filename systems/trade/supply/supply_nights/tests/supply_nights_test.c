#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"

enum { NIGHT = 20820, ROOM = RECIPES_NIGHT_DRAINED_BYTES + RECIPES_DRAINED_MAX * sizeof(recipes_drained_stock) };

static supply_nights_state state;
static unsigned char payload[ROOM];

static void fold_bytes(uint32_t bytes) {
    const ev_fold *row = &supply_nights_module.selectors[0].folds[0];
    ev_head head = {.len = bytes, .kind = row->kind, .seq = 1};
    row->fold(&state.book, &head, payload);
}

static void drained(int32_t night, uint16_t count, int64_t amount_milli) {
    recipes_night_drained head = {.night = night, .count = count, .gen = 1, .gross_cents = 9000, .entries_milli = 2000};
    memcpy(payload, &head, sizeof head);
    for (uint16_t index = 0; index < count; index++) {
        recipes_drained_stock line = {.stock = 201u + index, .unit = RECIPES_UNIT_ML, .amount_milli = amount_milli};
        memcpy(payload + sizeof head + (size_t)index * sizeof line, &line, sizeof line);
    }
    fold_bytes((uint32_t)(sizeof head + count * sizeof(recipes_drained_stock)));
}

static void t_the_module_is_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, supply_nights_module.name, "supply.nights");
    CHECK_EQ_STR(test, supply_nights_module.selectors[0].name, "supply.nights");
    CHECK_EQ_U64(test, supply_nights_module.state_bytes, 530448);
    CHECK_EQ_U64(test, supply_nights_module.slot_count, 1);
    CHECK(test, supply_nights_module.slots[0] == &recipes_night_drained_entry);
    CHECK_EQ_U64(test, supply_nights_module.handler_count, 0);
}

static void t_a_night_keeps_its_latest_sending(ctest_t *test) {
    const supply_night *kept;
    memset(&state, 0, sizeof state);
    drained(NIGHT, 2, 50000);
    drained(NIGHT, 1, 70000);
    kept = supply_nights_find(&state.book, NIGHT);
    CHECK(test, kept != NULL && kept->count == 1 && kept->lines[0].amount_milli == 70000 && kept->lines[1].stock == 0);
    CHECK(test, kept->gross_cents == 9000 && kept->entries_milli == 2000 && kept->flags == 0);
    CHECK_EQ_U64(test, state.book.count, 1);
    CHECK_EQ_U64(test, state.book.kept, 2);
    CHECK(test, supply_nights_find(&state.book, NIGHT + 1) == NULL);
}

static void t_lines_past_128_are_cut_and_flagged(ctest_t *test) {
    const supply_night *kept;
    memset(&state, 0, sizeof state);
    drained(NIGHT, 129, 1000);
    kept = supply_nights_find(&state.book, NIGHT);
    CHECK(test, kept != NULL && kept->count == 128 && kept->flags == SUPPLY_NIGHT_CAPPED && kept->lines[127].stock == 328);
}

static void t_a_full_book_drops_its_oldest_night(ctest_t *test) {
    memset(&state, 0, sizeof state);
    for (int32_t night = 0; night < SUPPLY_NIGHTS; night++) drained(NIGHT + night * 2, 1, 1000);
    CHECK_EQ_I64(test, supply_nights_oldest(&state.book), NIGHT);
    drained(NIGHT + 1, 1, 1000);
    CHECK(test, supply_nights_find(&state.book, NIGHT) == NULL && supply_nights_find(&state.book, NIGHT + 1) != NULL);
    drained(NIGHT - 1, 1, 1000);
    CHECK(test, supply_nights_find(&state.book, NIGHT - 1) == NULL);
    CHECK_EQ_U64(test, state.book.stale, 1);
    CHECK_EQ_U64(test, state.book.count, SUPPLY_NIGHTS);
}

static void t_a_malformed_sending_is_refused(ctest_t *test) {
    recipes_night_drained head = {.night = NIGHT, .count = 2};
    memset(&state, 0, sizeof state);
    memcpy(payload, &head, sizeof head);
    fold_bytes(sizeof head + sizeof(recipes_drained_stock));
    head.count = RECIPES_DRAINED_MAX + 1;
    memcpy(payload, &head, sizeof head);
    fold_bytes(sizeof head);
    CHECK_EQ_U64(test, state.book.refused, 2);
    CHECK_EQ_U64(test, state.book.count, 0);
    CHECK_EQ_I64(test, supply_nights_oldest(&state.book), 0);
}

CTEST_SUITE("supply_nights", {"the_module_is_pinned", t_the_module_is_pinned},
            {"a_night_keeps_its_latest_sending", t_a_night_keeps_its_latest_sending},
            {"lines_past_128_are_cut_and_flagged", t_lines_past_128_are_cut_and_flagged},
            {"a_full_book_drops_its_oldest_night", t_a_full_book_drops_its_oldest_night},
            {"a_malformed_sending_is_refused", t_a_malformed_sending_is_refused})
