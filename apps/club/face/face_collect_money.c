#include "apps/club/face/face_collect_money.h"

#include "apps/club/face/looks.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"

static bool money_night(const face_day_ask *ask, int32_t *night) {
    core_str_t text = {0};
    const json_value_t *given = json_obj_get(ask->arguments, core_str_from_cstr("night"));
    return json_get_str(given, &text) && eutime_day_from_text(text, night);
}

static view_money_sheet_read money_states(const face_day_from *from, int64_t now_utc) {
    return (view_money_sheet_read){.sales = from->state(from->context, "money.sales_shared", sizeof(money_sales_shared_sales)),
                                   .bank = from->state(from->context, "money.bank", sizeof(money_bank_bank)),
                                   .now_utc = now_utc};
}

bool face_is_money(const face_look *look) {
    return look == &club_look_money_night;
}

bool face_collect_money(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    if (!ask->owner) return false;
    view_money_sheet_read read = money_states(from, ask->now_utc);
    if (!money_night(ask, &read.night)) return false;
    return view_money_sheet_night_collect(&read, answer->place, answer->capacity, &answer->bytes);
}
