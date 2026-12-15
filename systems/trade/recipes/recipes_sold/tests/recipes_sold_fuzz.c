#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/trade/recipes/recipes_sold/recipes_sold.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEAD_BYTES = sizeof(mix_night_sold), RECORD_BYTES = sizeof(mix_sold_product), STEP_BYTES = 6 };

static recipes_sold_state state;
static unsigned char payload[HEAD_BYTES + (MIX_SOLD_MAX + 1) * RECORD_BYTES];

static bool slot_holds(const recipes_sold_night *night, uint32_t place) {
    if (night->night == 0) return night->count == 0u;
    if (recipes_sold_slot(night->night) != place || night->count > RECIPES_SOLD_PRODUCTS) return false;
    for (uint32_t index = night->count; index < RECIPES_SOLD_PRODUCTS; index++) {
        if (night->lines[index].product != 0u || night->lines[index].quantity_milli != 0) return false;
    }
    return true;
}

static bool shown_ones_are_recent(void) {
    int32_t oldest = recipes_sold_oldest(&state.book);
    for (uint32_t place = 0; place < RECIPES_SOLD_NIGHTS; place++) {
        int32_t night = state.book.nights[place].night;
        if (night > state.book.latest) return false;
        if (night != 0 && night < oldest && recipes_sold_night_of(&state.book, night) != NULL) return false;
    }
    return true;
}

static bool book_holds(void) {
    if (!shown_ones_are_recent()) return false;
    for (uint32_t place = 0; place < RECIPES_SOLD_NIGHTS; place++) {
        if (!slot_holds(&state.book.nights[place], place)) return false;
    }
    return true;
}

static void fold_one(const uint8_t *step) {
    const ev_fold *fold = &recipes_sold_module.selectors[0].folds[0];
    int32_t night = MIX_NIGHT_MIN - 2 + step[0] * 7 + step[1] * 401;
    uint16_t count = step[2] % 6u;
    uint32_t tail_bytes = count;
    mix_night_sold event = {.night = night, .count = count, .final = step[3] & 1u};
    ev_head head;
    tail_bytes *= RECORD_BYTES;
    if (step[4] == 7u) tail_bytes += RECORD_BYTES;
    memcpy(payload, &event, sizeof event);
    for (uint32_t index = 0; index * RECORD_BYTES < tail_bytes; index++) {
        mix_sold_product product = {.pos_id = 1u + step[5] + index, .quantity_milli = step[4] - 128, .cents = 1};
        memcpy(payload + HEAD_BYTES + index * RECORD_BYTES, &product, sizeof product);
    }
    head = (ev_head){.len = HEAD_BYTES + tail_bytes, .kind = fold->kind, .seq = 1};
    fold->fold(&state, &head, payload);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&state, 0, sizeof state);
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) {
        fold_one(data + place);
        if (!book_holds()) abort();
    }
    return 0;
}
