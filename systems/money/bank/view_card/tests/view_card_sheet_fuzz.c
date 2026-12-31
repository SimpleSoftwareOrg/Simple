#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_sheet_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_PLACE_STEP = 64, FUZZ_MAX_ITEMS = 24, FUZZ_OVER_CAP = 1025, FUZZ_MOD_AMOUNT = 17, FUZZ_TIME_SPAN = 40000 };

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
    require(!rows_data_closed(&data, 1u << ROWS_CLASS_GUEST));
}

static int32_t fuzz_sale_amount(const fuzz_head *head, uint32_t index) {
    int32_t cents = (int32_t)(((index + head->reserved) % FUZZ_MOD_AMOUNT + 1u) * 100u);
    if ((head->flags & 32u) != 0 && index == 0) return INT32_MIN;
    if ((head->flags & 16u) != 0 && (index & 1u) != 0) return -cents;
    return cents;
}

static void seed_fuzz_rows(const fuzz_head *head) {
    bool large = (head->flags & 64u) != 0 && (head->sales_count & 15u) == 0;
    uint32_t sales = large ? FUZZ_OVER_CAP : head->sales_count % FUZZ_MAX_ITEMS;
    uint32_t receipts = large ? FUZZ_OVER_CAP : head->receipts_count % FUZZ_MAX_ITEMS;
    for (uint32_t index = 0; index < sales; index++) {
        card_sheet_kit_sale(index + 1u, (int64_t)((index * 197u) % FUZZ_TIME_SPAN), fuzz_sale_amount(head, index));
    }
    for (uint32_t index = 0; index < receipts; index++) {
        int32_t cents = (int32_t)(((index + head->flags) % FUZZ_MOD_AMOUNT + 1u) * 100u);
        card_sheet_kit_receipt(index + 1u, (int64_t)((index * 211u) % FUZZ_TIME_SPAN), cents);
    }
}

static void apply_fuzz_flags(const fuzz_head *head) {
    money_bank_bank *bank = card_sheet_kit_bank();
    money_sales_shared_sales *sales = card_sheet_kit_sales();
    if ((head->flags & 1u) != 0) card_sheet_kit_final(CARD_SHEET_KIT_NIGHT);
    if ((head->flags & 2u) != 0) bank->frozen_up_to_night = CARD_SHEET_KIT_NIGHT;
    if ((head->flags & 8u) != 0) sales->frozen_up_to_night = CARD_SHEET_KIT_NIGHT;
    if ((head->flags & 4u) != 0 && bank->n_kept > 0) bank->kept[0].ins_utc = head->moment_override;
    if ((head->reserved & 1u) != 0 && sales->n_nights > 0) sales->nights[0].source = MONEY_SOURCE_TOTALS;
    if ((head->flags & 128u) != 0) {
        bank->n_kept = UINT32_MAX;
        bank->n_nights = UINT32_MAX;
        sales->n_kept = UINT32_MAX;
        sales->n_nights = UINT32_MAX;
        if (sales->nights[0].night != 0) sales->nights[0].receipts = UINT32_MAX;
    }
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
    seed_fuzz_rows(&head);
    apply_fuzz_flags(&head);
    read = card_sheet_kit_asked(CARD_SHEET_KIT_NIGHT + head.night_shift % 2);
    capacity = head.capacity % FUZZ_PLACE_STEP == 0 ? sizeof place : head.capacity % sizeof place;
    whole = view_card_sheet_night_collect(&read, place, capacity, &bytes);
    check_reply(whole, place, bytes);
    return 0;
}
