#include "apps/club/face/face_collect_money.h"

#include "apps/club/face/looks.h"
#include "apps/club/face/sold/face_sold.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"
#include "systems/money/money/view_month/view_month_sheet.h"
#include "systems/money/money/view_table/view_table_sheet.h"
#include "systems/money/money/view_till/view_till_sheet.h"

static bool money_night(const face_day_ask *ask, int32_t *night) {
    core_str_t text = {0};
    const json_value_t *given = json_obj_get(ask->arguments, core_str_from_cstr("night"));
    return json_get_str(given, &text) && eutime_day_from_text(text, night);
}

static const void *money_states(const face_day_from *from, const char *name, size_t bytes) {
    return from->state(from->context, name, bytes);
}

static view_money_sheet_read money_read(const face_day_from *from, int64_t now_utc) {
    return (view_money_sheet_read){.sales = money_states(from, "money.sales_shared", sizeof(money_sales_shared_sales)),
                                   .bank = money_states(from, "money.bank", sizeof(money_bank_bank)),
                                   .now_utc = now_utc};
}

static bool money_night_sold(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    face_sold_ask sold = {.context = from->context, .state = from->state, .place = answer->place,
                          .capacity = answer->capacity, .bytes = &answer->bytes};
    if (!money_night(ask, &sold.night)) return false;
    if (ask->look == &club_look_money_night_bar) return face_sold_bar(&sold, &from->scratch->bar_sold);
    return face_sold_door(&sold, &from->scratch->door_sold);
}

static view_costs_sheet_read money_costs(const face_day_from *from, int32_t night) {
    return (view_costs_sheet_read){.book = money_states(from, "money.costs", sizeof(costs_book)),
                                   .venue = money_states(from, "money.venue", sizeof(money_venue_venue)),
                                   .sales = money_states(from, "money.sales_shared", sizeof(money_sales_shared_sales)),
                                   .scratch = &from->scratch->costs, .night = night};
}

static bool money_night_costs(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    int32_t night;
    if (!money_night(ask, &night)) return false;
    view_costs_sheet_read read = money_costs(from, night);
    return view_costs_sheet_night_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool money_night_tips(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    view_money_sheet_read read = money_read(from, ask->now_utc);
    if (!money_night(ask, &read.night)) return false;
    return view_money_sheet_tips_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool money_bank_card_check(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    view_card_sheet_read read = {.bank = money_states(from, "money.bank", sizeof(money_bank_bank)),
                                 .sales = money_states(from, "money.sales_shared", sizeof(money_sales_shared_sales)),
                                 .work = &from->scratch->card_check};
    if (!money_night(ask, &read.night)) return false;
    return view_card_check_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool money_costs_known(const face_day_from *from, int32_t night) {
    view_costs_sheet_read costs = money_costs(from, night);
    return view_costs_sheet_known(&costs);
}

static void money_night_ways(const face_day_from *from, const face_day_ask *ask, view_money_sheet_read *read) {
    const face_sold_ask sold = {.context = from->context, .state = from->state, .night = read->night};
    if (ask->viewer) return;
    read->costs_here = ask->costs && ask->costs_page;
    read->to_costs = ask->costs && !ask->costs_page && ask->lead;
    read->to_sold = (read->costs_here || ask->lead) && face_sold_known(&sold);
}

static bool money_night_sum(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    view_money_sheet_read read = money_read(from, ask->now_utc);
    if (!money_night(ask, &read.night)) return false;
    money_night_ways(from, ask, &read);
    if (!ask->costs_page && view_money_sheet_is_before(&read)) read.left_out = !read.to_costs || !money_costs_known(from, read.night);
    return view_money_sheet_night_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

uint32_t face_month_card(const face_day_ask *ask) {
    int64_t card = 0;
    if (ask->look != &club_look_money_month || !json_get_i64(json_obj_get(ask->arguments, core_str_from_cstr("card")), &card)) return 0;
    return card >= VIEW_MONTH_CARD_COSTS && card <= VIEW_MONTH_CARD_NIGHTS ? card & UINT32_MAX : 0;
}

static costs_month_goods money_goods(const face_day_from *from, const face_day_ask *ask, const costs_month_input *input) {
    if (!ask->costs) return (costs_month_goods){0};
    face_goods_states states = {.sales = input->sales,
                                .supply = money_states(from, "supply.book", sizeof(supply_book)),
                                .nights = money_states(from, "supply.nights", sizeof(supply_nights_book)),
                                .recipes = money_states(from, "recipes.book", sizeof(recipes_book)),
                                .sold = money_states(from, "recipes.sold", sizeof(recipes_sold_book)),
                                .menu = money_states(from, "mix.book", sizeof(mix_sales_book)),
                                .entries = money_states(from, "mix.entries", sizeof(mix_attend_book)),
                                .costs = input->book,
                                .venue = input->venue};
    return face_goods_month(&states, input->first, input->tonight, &from->scratch->goods);
}

static bool money_month_base(const face_day_from *from, const face_day_ask *ask, int32_t tonight, costs_month_input *input) {
    core_str_t text = {0};
    view_costs_sheet_read states = money_costs(from, tonight);
    *input = (costs_month_input){.book = states.book, .venue = states.venue, .sales = states.sales, .tonight = tonight};
    if (!json_get_str(json_obj_get(ask->arguments, core_str_from_cstr("month")), &text)) return false;
    if (!eutime_month_from_text(text, &input->first)) return false;
    return input->book != NULL && input->venue != NULL && input->sales != NULL;
}

static bool money_month_inputs(const face_day_from *from, const face_day_ask *ask, int32_t tonight, costs_month_input *input) {
    if (!money_month_base(from, ask, tonight, input)) return false;
    input->goods = money_goods(from, ask, input);
    return true;
}

static bool money_month(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    costs_month_input input;
    costs_month *month = &from->scratch->month;
    if (!money_month_inputs(from, ask, words_shown_day(ask->now_utc, MONEY_SALES_SHARED_UTC_OFFSET_S), &input)) return false;
    costs_month_reckon(&input, &from->scratch->month_scratch, month);
    month->has_lines = month->has_lines && ask->costs;
    month->left_known = month->left_known && ask->costs;
    if (!view_month_sheet_has(month, face_month_card(ask))) {
        answer->bytes = 0;
        return true;
    }
    view_month_sheet_read read = {.book = input.book, .venue = input.venue, .month = month, .first = input.first};
    return view_month_sheet_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

typedef struct gaps_collect_ask {
    const costs_month_input *input;
    uint32_t part;
    uint8_t reserved[4];
} gaps_collect_ask;

static bool money_gaps_part(const face_day_ask *ask, uint32_t *part_id) {
    int64_t part = 0;
    if (!json_get_i64(json_obj_get(ask->arguments, core_str_from_cstr("part")), &part)) return false;
    if (part == VIEW_GAPS_PART_QUESTIONS) {
        *part_id = VIEW_GAPS_PART_QUESTIONS;
        return true;
    }
    if (part == VIEW_GAPS_PART_SUM) {
        *part_id = VIEW_GAPS_PART_SUM;
        return true;
    }
    return false;
}

static void money_fill_open_days(const view_till_days *till, view_gaps_open *open) {
    uint32_t shown = till->open_count < VIEW_GAPS_OPEN_DAYS_MAX ? till->open_count : VIEW_GAPS_OPEN_DAYS_MAX;
    uint32_t written = 0u;
    open->count = till->open_count;
    for (uint32_t index = 0u; index < till->count && written < shown; index++) {
        if (till->rows[index].state != VIEW_TILL_STATE_OPEN) continue;
        open->day[written] = till->rows[index].day;
        written++;
    }
}

static bool money_month_gaps_collect(const face_day_from *from, const face_day_ask *ask, const gaps_collect_ask *collect,
                                     face_day_answer *answer) {
    uint32_t limit = collect->part == VIEW_GAPS_PART_QUESTIONS ? 1u : 0u;
    view_gaps_sheet_read read = {.book = collect->input->book, .venue = collect->input->venue, .month = &from->scratch->month,
                                 .gaps = &from->scratch->gaps, .open = &from->scratch->gaps_open, .after = ask->after,
                                 .first = collect->input->first, .part = collect->part, .limit = limit};
    answer->before = limit != 0u ? view_gaps_sheet_before(&from->scratch->gaps, ask->after) : 0u;
    answer->gone = limit != 0u && ask->after.len > 0 && costs_gaps_named(&from->scratch->gaps, ask->after) == NULL;
    return view_gaps_sheet_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static void money_prepare_gaps(const face_day_from *from, const costs_month_input *input) {
    costs_month_reckon(input, &from->scratch->month_scratch, &from->scratch->month);
    costs_gaps_find_nights(input, &from->scratch->month_scratch, &from->scratch->gaps);
    view_till_find(input, &from->scratch->month_scratch, &from->scratch->till);
    money_fill_open_days(&from->scratch->till, &from->scratch->gaps_open);
}

static bool money_month_gaps(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    uint32_t part_id = 0;
    costs_month_input input;
    if (!money_gaps_part(ask, &part_id)) return false;
    if (!money_month_inputs(from, ask, eutime_night(ask->now_utc, MONEY_VENUE_UTC_OFFSET_S), &input)) return false;
    if (!ask->costs) {
        answer->bytes = 0;
        return true;
    }
    money_prepare_gaps(from, &input);
    if (part_id == VIEW_GAPS_PART_SUM && !view_gaps_sheet_has(&from->scratch->gaps, part_id) &&
        from->scratch->gaps_open.count == 0u) {
        answer->bytes = 0;
        return true;
    }
    gaps_collect_ask collect = {.input = &input, .part = part_id};
    return money_month_gaps_collect(from, ask, &collect, answer);
}

static bool money_till_part(const face_day_ask *ask, uint32_t *part_id) {
    int64_t part = 0;
    if (!json_get_i64(json_obj_get(ask->arguments, core_str_from_cstr("part")), &part)) return false;
    if (part == VIEW_TILL_PART_OPEN) {
        *part_id = VIEW_TILL_PART_OPEN;
        return true;
    }
    if (part == VIEW_TILL_PART_ALL) {
        *part_id = VIEW_TILL_PART_ALL;
        return true;
    }
    return false;
}

static bool money_month_till(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    uint32_t part_id = 0;
    costs_month_input input;
    view_till_sheet_read read;
    if (!money_till_part(ask, &part_id)) return false;
    if (!money_month_base(from, ask, eutime_night(ask->now_utc, MONEY_VENUE_UTC_OFFSET_S), &input)) return false;
    if (!ask->costs) {
        answer->bytes = 0;
        return true;
    }
    view_till_find(&input, &from->scratch->month_scratch, &from->scratch->till);
    if (!view_till_sheet_has(&from->scratch->till, part_id)) {
        answer->bytes = 0;
        return true;
    }
    read = (view_till_sheet_read){.days = &from->scratch->till, .first = input.first, .part = part_id};
    return view_till_sheet_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static uint32_t table_part_of(const face_look *look) {
    if (look == &club_look_money_month_table_head) return VIEW_TABLE_PART_HEAD;
    if (look == &club_look_money_month_table_bills) return VIEW_TABLE_PART_BILLS;
    return look == &club_look_money_month_table_sugs ? VIEW_TABLE_PART_SUGS : VIEW_TABLE_PART_NIGHTS;
}

static bool money_month_table(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    costs_month_input input;
    uint32_t part = table_part_of(ask->look);
    if (!money_month_inputs(from, ask, eutime_night(ask->now_utc, MONEY_VENUE_UTC_OFFSET_S), &input)) return false;
    if (!ask->costs) {
        answer->bytes = 0;
        return true;
    }
    costs_month_reckon(&input, &from->scratch->month_scratch, &from->scratch->month);
    costs_gaps_find(&input, &from->scratch->month_scratch, &from->scratch->gaps);
    view_table_sheet_read read = {.input = &input, .month = &from->scratch->month, .gaps = &from->scratch->gaps,
                                  .scratch = &from->scratch->table, .after = ask->after, .part = part,
                                  .limit = part == VIEW_TABLE_PART_NIGHTS ? ask->rows : 0u};
    if (part == VIEW_TABLE_PART_NIGHTS) {
        answer->before = view_table_sheet_before(&read, ask->after);
        answer->gone = ask->after.len > 0u && answer->before == 0u;
    }
    return view_table_sheet_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool money_is_night_look(const face_look *look) {
    return look == &club_look_money_night || look == &club_look_money_night_bar || look == &club_look_money_night_door ||
           look == &club_look_money_night_costs || look == &club_look_money_night_tips;
}

static bool money_is_table_look(const face_look *look) {
    return look == &club_look_money_month_table || look == &club_look_money_month_table_head ||
           look == &club_look_money_month_table_bills || look == &club_look_money_month_table_sugs;
}

bool face_is_money(const face_look *look) {
    return money_is_night_look(look) || money_is_table_look(look) ||
           look == &club_look_money_month || look == &club_look_money_month_gaps ||
           look == &club_look_money_month_till || look == &club_look_bank_card_check;
}

static bool money_collect_night(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    if (ask->look == &club_look_bank_card_check) return money_bank_card_check(from, ask, answer);
    if (ask->look == &club_look_money_night_costs) return money_night_costs(from, ask, answer);
    if (ask->look == &club_look_money_night_tips) return money_night_tips(from, ask, answer);
    return money_night_sold(from, ask, answer);
}

bool face_collect_money(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    if (!ask->owner) return false;
    if (ask->look == &club_look_money_night) return money_night_sum(from, ask, answer);
    if (ask->viewer) return false;
    if (ask->look == &club_look_money_month) return money_month(from, ask, answer);
    if (ask->look == &club_look_money_month_gaps) return money_month_gaps(from, ask, answer);
    if (ask->look == &club_look_money_month_till) return money_month_till(from, ask, answer);
    if (money_is_table_look(ask->look)) return money_month_table(from, ask, answer);
    return money_collect_night(from, ask, answer);
}
