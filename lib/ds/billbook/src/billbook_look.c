#include <stddef.h>

#include "lib/ds/billbook/billbook.h"

enum { ATTEMPT_ROOM = 100 };

const billbook_bill *billbook_find(const billbook *book, uint32_t number) {
    if (number == 0) return NULL;
    for (uint32_t index = 0; index < BILLBOOK_BILLS; index++) {
        if (book->bills[index].number == number) return &book->bills[index];
    }
    return NULL;
}

const billbook_head *billbook_printed(const billbook *book, uint32_t number) {
    if (number == 0) return NULL;
    for (uint32_t index = 0; index < BILLBOOK_HEADS && index < book->head_count; index++) {
        if (book->heads[index].number == number) return &book->heads[index];
    }
    return NULL;
}

billsum_total billbook_total(const billbook_bill *bill) {
    billsum_total total = {0};
    (void)billsum_set_tip(&total, bill->tip_cents);
    for (uint32_t index = 0; index < BILLSUM_LINES && index < bill->lines; index++) {
        billsum_line left = bill->line[index].sold;
        if (bill->line[index].taken >= left.pieces) continue;
        left.pieces = (uint16_t)(left.pieces - bill->line[index].taken);
        (void)billsum_add_line(&total, &left);
    }
    return total;
}

uint32_t billbook_unclear(const billbook *book) {
    uint32_t unclear = 0;
    for (uint32_t index = 0; index < BILLBOOK_BILLS; index++) {
        if (book->bills[index].number != 0 && book->bills[index].state >= BILLBOOK_NOT_KNOWN) unclear++;
    }
    return unclear;
}

uint32_t billbook_reference(uint32_t number, uint16_t attempt) {
    if (number == 0 || number > BILLBOOK_LAST_NUMBER || attempt > BILLBOOK_ATTEMPTS) return 0;
    return number * ATTEMPT_ROOM + attempt;
}
