#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/night_sheet/tests/night_sheet_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_PEOPLE = 4, FUZZ_EVENTS = 6, FUZZ_SHIFTS = 64, FUZZ_SHIFT_BYTES = 8, FUZZ_POSITIONS = 3, FUZZ_PLACE_STEP = 64 };

typedef struct fuzz_head {
    kit_money money;
    int64_t terminal_tip;
    int64_t now_utc;
    int64_t taken_up_to_utc;
    int32_t night_shift;
    uint32_t open;
    uint32_t capacity;
    uint8_t source;
    uint8_t reserved[3];
} fuzz_head;

static void require(bool held) {
    if (!held) abort();
}

static void add_shifts(const uint8_t *data, size_t size) {
    for (size_t index = 0; index < FUZZ_SHIFTS && (index + 1) * FUZZ_SHIFT_BYTES <= size; index++) {
        const uint8_t *bytes = data + index * FUZZ_SHIFT_BYTES;
        int32_t pay = 0;
        memcpy(&pay, bytes + 4, sizeof pay);
        const kit_shift_spec spec = {.event = 1 + bytes[0] % FUZZ_EVENTS, .position = bytes[1] % FUZZ_POSITIONS + 1,
                                     .slot = bytes[2], .person = bytes[3] % (FUZZ_PEOPLE + 1), .pay_cents = pay};
        (void)kit_shift(&spec);
    }
}

static void check_reply(bool whole, const rows_table *table, const unsigned char *place, uint32_t bytes) {
    rows_data data;
    rows_place found = {0};
    if (!whole) {
        require(bytes == 0);
        return;
    }
    require(rows_data_open(&data, place, bytes, table));
    require(!rows_data_unnamed(&data, &found));
    require(!rows_data_idless(&data, &found));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static unsigned char place[ROWS_TAIL_MAX];
    fuzz_head head = {0};
    uint32_t bytes = 0;
    size_t taken = size < sizeof head ? size : sizeof head;
    memcpy(&head, data, taken);
    kit_reset();
    for (uint32_t person = 1; person <= FUZZ_PEOPLE; person++) require(kit_person(person, "Ada Example"));
    require(kit_position(1, "Bar", 1000) && kit_position(2, "", -1));
    for (uint32_t event = 1; event <= FUZZ_EVENTS; event++) require(kit_event(event, KIT_NIGHT));
    add_shifts(data + taken, size - taken);
    money_sales_shared_night *record = kit_night(KIT_NIGHT, head.source % 3, &head.money);
    record->open = head.open;
    record->open_cents = head.money.bar;
    kit_terminal(KIT_NIGHT, head.terminal_tip);
    kit_sales()->taken_up_to_utc = head.taken_up_to_utc;
    night_sheet_read read = kit_asked(KIT_NIGHT + head.night_shift % 2);
    read.now_utc = head.now_utc;
    uint32_t capacity = head.capacity % FUZZ_PLACE_STEP == 0 ? sizeof place : head.capacity % sizeof place;
    bool whole = night_sheet_income_collect(&read, place, capacity, &bytes);
    check_reply(whole, &night_sheet_income_table, place, bytes);
    whole = night_sheet_shifts_collect(&read, place, capacity, &bytes);
    check_reply(whole, &night_sheet_shifts_table, place, bytes);
    return 0;
}
