#include "apps/club/face/tests/face_money_stage.h"

#include <string.h>

static uint32_t stage_asked;

void face_money_stage_begin(void) {
    static const sheet_kit_money evening = {.bar = 290500, .door = 140550, .cash = 142250, .card = 310000, .tip = 21200};
    stage_asked = 0;
    sheet_kit_reset();
    (void)sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
    sheet_kit_terminal(SHEET_KIT_NIGHT, 4800);
}

uint32_t face_money_stage_asked(void) {
    return stage_asked;
}

const void *face_money_stage_state(void *context, const char *name, size_t bytes) {
    (void)context;
    if (strncmp(name, "money.", 6) == 0) stage_asked++;
    if (strcmp(name, "money.sales_shared") == 0 && bytes == sizeof(money_sales_shared_sales)) return sheet_kit_sales();
    if (strcmp(name, "money.bank") == 0 && bytes == sizeof(money_bank_bank)) return sheet_kit_bank();
    return NULL;
}
