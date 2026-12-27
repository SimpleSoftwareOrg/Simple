#include "apps/club/face/tests/face_money_stage.h"

#include <string.h>

static uint32_t stage_asked;

static bool stage_shifts(uint32_t shifts) {
    for (uint32_t index = 0; index < shifts; index++) {
        uint32_t event = 1 + index / NIGHT_SHEET_SHIFTS_PER_EVENT;
        if (index % NIGHT_SHEET_SHIFTS_PER_EVENT == 0 && !kit_event(event, KIT_NIGHT)) return false;
        const kit_shift_spec spec = {.event = event, .position = KIT_POSITION_BAR,
                                     .slot = (1 + index % NIGHT_SHEET_SHIFTS_PER_EVENT) & UINT8_MAX, .person = KIT_PERSON_IVO,
                                     .pay_cents = MONEY_STAGE_PAY};
        if (!kit_shift(&spec)) return false;
    }
    return true;
}

bool face_money_stage_begin(uint32_t shifts) {
    static const kit_money evening = {.bar = 290500, .door = 140550, .cash = 142250, .card = 310000, .tip = 21200};
    stage_asked = 0;
    kit_reset();
    (void)kit_night(KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening);
    kit_taken_up_to(KIT_NIGHT);
    kit_terminal(KIT_NIGHT, 4800);
    return kit_position(KIT_POSITION_BAR, "Bar", 8000) && kit_person(KIT_PERSON_IVO, "Ivo Example") && stage_shifts(shifts);
}

uint32_t face_money_stage_asked(void) {
    return stage_asked;
}

const void *face_money_stage_state(void *context, const char *name, size_t bytes) {
    (void)context;
    if (strncmp(name, "money.", 6) == 0) stage_asked++;
    if (strcmp(name, "money.sales_shared") == 0 && bytes == sizeof(money_sales_shared_sales)) return kit_sales();
    if (strcmp(name, "money.bank") == 0 && bytes == sizeof(money_bank_bank)) return kit_bank();
    if (strcmp(name, "money.venue") == 0 && bytes == sizeof(money_venue_venue)) return kit_venue();
    return NULL;
}
