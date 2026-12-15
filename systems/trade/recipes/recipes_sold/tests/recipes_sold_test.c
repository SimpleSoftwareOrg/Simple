#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"

enum { NIGHT = 20800, HEAD_BYTES = sizeof(mix_night_sold), RECORD_BYTES = sizeof(mix_sold_product) };

static recipes_sold_state state;
static unsigned char payload[HEAD_BYTES + (MIX_SOLD_MAX + 1) * RECORD_BYTES];

static void fold_bytes(int32_t night, uint16_t count, const mix_sold_product *lines, uint32_t tail_bytes) {
    const ev_selector *selector = &recipes_sold_module.selectors[0];
    mix_night_sold event = {.night = night, .count = count};
    ev_head head = {.len = HEAD_BYTES + tail_bytes, .kind = selector->folds[0].kind, .seq = 1};
    memcpy(payload, &event, sizeof event);
    if (tail_bytes > 0u) memcpy(payload + HEAD_BYTES, lines, tail_bytes);
    selector->folds[0].fold(&state, &head, payload);
}

static void fold_night(int32_t night, uint16_t count, const mix_sold_product *lines) {
    uint32_t bytes = count;
    fold_bytes(night, count, lines, bytes * RECORD_BYTES);
}

static void t_the_module_is_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, recipes_sold_module.name, "recipes.sold");
    CHECK_EQ_STR(test, recipes_sold_module.selectors[0].name, "recipes.sold");
    CHECK_EQ_U64(test, recipes_sold_module.slot_count, 1);
    CHECK(test, recipes_sold_module.slots[RECIPES_SOLD_BIND_NIGHT_SOLD] == &mix_night_sold_entry);
    CHECK_EQ_U64(test, recipes_sold_module.state_bytes, 822416);
    CHECK_EQ_U64(test, recipes_sold_module.selectors[0].folds[0].kind, EV_SCOPE_SLOT * EV_SCOPE_KINDS);
}

static void t_a_night_lands_in_its_slot_and_replaces_itself(ctest_t *test) {
    static const mix_sold_product first[] = {{101, 3000, 1950}, {102, -1000, -500}};
    static const mix_sold_product later[] = {{118, 2000, 2000}};
    const recipes_sold_night *night;
    memset(&state, 0, sizeof state);
    fold_night(NIGHT, 2, first);
    night = recipes_sold_night_of(&state.book, NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->count, 2);
    CHECK_EQ_U64(test, night->lines[1].product, 102);
    CHECK_EQ_I64(test, night->lines[1].quantity_milli, -1000);
    fold_night(NIGHT, 1, later);
    CHECK_EQ_U64(test, night->count, 1);
    CHECK_EQ_U64(test, night->lines[0].product, 118);
    CHECK_EQ_U64(test, night->lines[1].product, 0);
    CHECK_EQ_U64(test, state.book.kept, 2);
}

static void t_the_ring_keeps_400_nights(ctest_t *test) {
    static const mix_sold_product line[] = {{101, 1000, 650}};
    memset(&state, 0, sizeof state);
    CHECK_EQ_U64(test, recipes_sold_slot(MIX_NIGHT_MIN), 0);
    CHECK_EQ_U64(test, recipes_sold_slot(MIX_NIGHT_MIN + 401), 1);
    CHECK_EQ_U64(test, recipes_sold_slot(MIX_NIGHT_MIN - 1), RECIPES_SOLD_NIGHTS);
    fold_night(NIGHT, 1, line);
    fold_night(NIGHT + RECIPES_SOLD_NIGHTS, 1, line);
    CHECK(test, recipes_sold_night_of(&state.book, NIGHT) == NULL);
    CHECK(test, recipes_sold_night_of(&state.book, NIGHT + RECIPES_SOLD_NIGHTS) != NULL);
    fold_night(NIGHT, 1, line);
    CHECK_EQ_U64(test, state.book.stale, 1);
    CHECK(test, recipes_sold_night_of(&state.book, NIGHT + RECIPES_SOLD_NIGHTS) != NULL);
    CHECK(test, recipes_sold_night_of(NULL, NIGHT) == NULL);
}

static void t_nights_before_the_last_400_are_not_shown(ctest_t *test) {
    static const mix_sold_product line[] = {{101, 1000, 650}};
    memset(&state, 0, sizeof state);
    CHECK_EQ_I64(test, recipes_sold_oldest(&state.book), 0);
    fold_night(NIGHT, 1, line);
    fold_night(NIGHT + 1, 1, line);
    CHECK_EQ_I64(test, state.book.latest, NIGHT + 1);
    fold_night(NIGHT + RECIPES_SOLD_NIGHTS, 1, line);
    CHECK_EQ_I64(test, recipes_sold_oldest(&state.book), NIGHT + 1);
    CHECK(test, recipes_sold_night_of(&state.book, NIGHT + 1) != NULL);
    fold_night(NIGHT + RECIPES_SOLD_NIGHTS - 1, 1, line);
    CHECK_EQ_I64(test, state.book.latest, NIGHT + RECIPES_SOLD_NIGHTS);
    fold_night(NIGHT + RECIPES_SOLD_NIGHTS + 1, 1, line);
    CHECK(test, recipes_sold_night_of(&state.book, NIGHT + 1) == NULL);
    CHECK(test, recipes_sold_night_of(&state.book, NIGHT + RECIPES_SOLD_NIGHTS - 1) != NULL);
}

static void t_a_broken_night_is_counted_and_not_kept(ctest_t *test) {
    static const mix_sold_product lines[2] = {{101, 1000, 650}, {102, 1000, 650}};
    memset(&state, 0, sizeof state);
    fold_bytes(NIGHT, 2, lines, RECORD_BYTES);
    fold_bytes(NIGHT, 1, lines, 2u * RECORD_BYTES);
    fold_bytes(MIX_NIGHT_MIN - 1, 0, NULL, 0);
    fold_bytes(MIX_NIGHT_MAX + 1, 0, NULL, 0);
    fold_bytes(NIGHT, MIX_SOLD_MAX + 1, NULL, 0);
    CHECK_EQ_U64(test, state.book.refused, 5);
    CHECK(test, recipes_sold_night_of(&state.book, NIGHT) == NULL);
    fold_night(NIGHT, 0, NULL);
    CHECK(test, recipes_sold_night_of(&state.book, NIGHT) != NULL);
}

static void t_a_full_night_keeps_every_product(ctest_t *test) {
    static mix_sold_product lines[MIX_SOLD_MAX];
    const recipes_sold_night *night;
    memset(&state, 0, sizeof state);
    for (uint32_t index = 0; index < MIX_SOLD_MAX; index++) lines[index] = (mix_sold_product){.pos_id = 1000u + index, .quantity_milli = 1000};
    fold_night(NIGHT, MIX_SOLD_MAX, lines);
    night = recipes_sold_night_of(&state.book, NIGHT);
    CHECK(test, night != NULL && night->count == MIX_SOLD_MAX);
    CHECK(test, night != NULL && night->lines[MIX_SOLD_MAX - 1].product == 1255u);
}

CTEST_SUITE("recipes_sold", {"the_module_is_pinned", t_the_module_is_pinned},
            {"nights_before_the_last_400_are_not_shown", t_nights_before_the_last_400_are_not_shown},
            {"a_night_lands_in_its_slot_and_replaces_itself", t_a_night_lands_in_its_slot_and_replaces_itself},
            {"the_ring_keeps_400_nights", t_the_ring_keeps_400_nights},
            {"a_broken_night_is_counted_and_not_kept", t_a_broken_night_is_counted_and_not_kept},
            {"a_full_night_keeps_every_product", t_a_full_night_keeps_every_product})
