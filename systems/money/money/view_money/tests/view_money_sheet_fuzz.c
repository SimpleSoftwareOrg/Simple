#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/view_money/tests/view_money_sheet_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_PLACE_STEP = 64 };

typedef struct fuzz_head {
    sheet_kit_money money;
    int64_t terminal_tip;
    int64_t now_utc;
    int64_t taken_up_to_utc;
    int32_t night_shift;
    uint32_t open;
    uint32_t capacity;
    uint8_t source;
    uint8_t ways;
    uint8_t reserved[2];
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
    require(rows_data_open(&data, place, bytes, &view_money_sheet_night_table));
    require(!rows_data_unnamed(&data, &found));
    require(!rows_data_idless(&data, &found));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static unsigned char place[ROWS_TAIL_MAX];
    fuzz_head head = {0};
    uint32_t bytes = 0;
    memcpy(&head, data, size < sizeof head ? size : sizeof head);
    sheet_kit_reset();
    money_sales_shared_night *record = sheet_kit_night(SHEET_KIT_NIGHT, head.source % 3, &head.money);
    record->open = head.open;
    record->open_cents = head.money.bar;
    record->refused = head.reserved[0];
    sheet_kit_terminal(SHEET_KIT_NIGHT, head.terminal_tip);
    sheet_kit_sales()->taken_up_to_utc = head.taken_up_to_utc;
    view_money_sheet_read read = sheet_kit_asked(SHEET_KIT_NIGHT + head.night_shift % 2);
    read.now_utc = head.now_utc;
    read.costs_here = (head.ways & 1) != 0;
    read.to_costs = (head.ways & 2) != 0;
    read.to_sold = (head.ways & 4) != 0;
    read.left_out = (head.ways & 8) != 0;
    uint32_t capacity = head.capacity % FUZZ_PLACE_STEP == 0 ? sizeof place : head.capacity % sizeof place;
    bool whole = view_money_sheet_night_collect(&read, place, capacity, &bytes);
    check_reply(whole, place, bytes);
    return 0;
}
