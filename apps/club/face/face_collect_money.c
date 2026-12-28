#include "apps/club/face/face_collect_money.h"

#include "apps/club/face/looks.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"

enum { MONEY_BEST_SELLERS = 5 };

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

typedef struct money_sold {
    const mix_sales_book *book;
    const money_sales_shared_night *record;
    int32_t night;
    bool open;
} money_sold;

static bool money_sold_known(const face_day_from *from, const face_day_ask *ask, money_sold *sold) {
    const money_sales_shared_sales *sales = from->state(from->context, "money.sales_shared", sizeof(money_sales_shared_sales));
    if (sales == NULL || !money_night(ask, &sold->night)) return false;
    sold->book = from->state(from->context, "mix.book", sizeof(mix_sales_book));
    sold->record = money_sales_shared_night_of(sales, sold->night);
    if (sold->record != NULL && sold->record->source == MONEY_SOURCE_NONE) sold->record = NULL;
    sold->open = !money_sales_shared_night_final(sales, sold->night);
    return sold->book != NULL;
}

static bool money_night_bar(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    money_sold sold = {0};
    if (!money_sold_known(from, ask, &sold)) return false;
    mix_views_bar_read read = {.book = sold.book, .scratch = &from->scratch->bar_sold, .night = sold.night,
                               .bar_cents = sold.record == NULL ? 0 : sold.record->bar_cents,
                               .groups_most = MIX_VIEWS_SHEET_MOST, .products_most = MONEY_BEST_SELLERS,
                               .open = sold.open, .money_unknown = sold.record == NULL};
    return mix_views_bar_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool money_night_door(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    money_sold sold = {0};
    if (!money_sold_known(from, ask, &sold)) return false;
    mix_attend_door_read read = {.book = sold.book, .scratch = &from->scratch->door_sold, .night = sold.night,
                                 .entries = from->state(from->context, "mix.entries", sizeof(mix_attend_book)),
                                 .schemes = from->state(from->context, "mix.schemes", sizeof(mix_scheme_book)),
                                 .door_cents = sold.record == NULL ? 0 : sold.record->door_cents,
                                 .open = sold.open, .money_unknown = sold.record == NULL};
    return mix_attend_door_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool money_night_sum(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    view_money_sheet_read read = money_states(from, ask->now_utc);
    if (!money_night(ask, &read.night)) return false;
    read.lead = ask->lead && !ask->viewer;
    return view_money_sheet_night_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

bool face_is_money(const face_look *look) {
    return look == &club_look_money_night || look == &club_look_money_night_bar || look == &club_look_money_night_door;
}

bool face_collect_money(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    if (!ask->owner) return false;
    if (ask->look == &club_look_money_night) return money_night_sum(from, ask, answer);
    if (ask->viewer) return false;
    if (ask->look == &club_look_money_night_bar) return money_night_bar(from, ask, answer);
    return money_night_door(from, ask, answer);
}
