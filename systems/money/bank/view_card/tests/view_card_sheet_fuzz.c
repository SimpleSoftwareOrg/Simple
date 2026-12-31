#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_sheet_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_PLACE_STEP = 64, FUZZ_MAX_ITEMS = 24, FUZZ_MOD_AMOUNT = 17, FUZZ_TIME_SPAN = 40000 };

typedef struct fuzz_head {
    uint32_t capacity;
    int32_t night_shift;
    uint8_t sales_count;
    uint8_t receipts_count;
    uint8_t flags;
    uint8_t reserved;
    int64_t moment_override;
} fuzz_head;

static void require(bool held) {
    if (!held) abort();
}

static void check_reply(bool whole, const unsigned char *place, uint32_t bytes) {
    rows_data data;
    rows_place found = {0};
    if (!whole) {
        require(bytes == 0);
        return;
    }
    require(rows_data_open(&data, place, bytes, &view_card_sheet_night_table));
    require(!rows_data_unnamed(&data, &found));
    require(!rows_data_idless(&data, &found));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static unsigned char place[ROWS_TAIL_MAX];
    fuzz_head head = {0};
    uint32_t bytes = 0;
    uint32_t capacity;
    view_card_sheet_read read;
    bool whole;
    memcpy(&head, data, size < sizeof head ? size : sizeof head);
    card_sheet_kit_reset();
    for (uint32_t index = 0; index < head.sales_count % FUZZ_MAX_ITEMS; index++) {
        int32_t cents = (int32_t)(((index + head.reserved) % FUZZ_MOD_AMOUNT + 1u) * 100u);
        card_sheet_kit_sale(index + 1u, (int64_t)((index * 197u) % FUZZ_TIME_SPAN), cents);
    }
    for (uint32_t index = 0; index < head.receipts_count % FUZZ_MAX_ITEMS; index++) {
        int32_t cents = (int32_t)(((index + head.flags) % FUZZ_MOD_AMOUNT + 1u) * 100u);
        card_sheet_kit_receipt(index + 1u, (int64_t)((index * 211u) % FUZZ_TIME_SPAN), cents);
    }
    if ((head.flags & 1u) != 0) card_sheet_kit_final(CARD_SHEET_KIT_NIGHT);
    if ((head.flags & 2u) != 0) card_sheet_kit_bank()->frozen_up_to_night = CARD_SHEET_KIT_NIGHT;
    if ((head.flags & 4u) != 0 && card_sheet_kit_bank()->n_kept > 0) {
        card_sheet_kit_bank()->kept[0].ins_utc = head.moment_override;
    }
    read = card_sheet_kit_asked(CARD_SHEET_KIT_NIGHT + head.night_shift % 2);
    capacity = head.capacity % FUZZ_PLACE_STEP == 0 ? sizeof place : head.capacity % sizeof place;
    whole = view_card_sheet_night_collect(&read, place, capacity, &bytes);
    check_reply(whole, place, bytes);
    return 0;
}
