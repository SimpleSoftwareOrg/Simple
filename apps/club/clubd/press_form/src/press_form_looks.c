#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/args/args.h"
#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

void press_form_say(core_buf_t *out, const char *words) {
    core_buf_put_str(out, core_str_from_cstr(words));
}

bool press_form_look_refuse(const press_form_looking *looking, const char *words) {
    core_buf_truncate(&looking->room->words, 0);
    press_form_say(&looking->room->words, words);
    return false;
}

static bool look_money(core_buf_t *out, const char *before, int64_t cents) {
    press_form_say(out, before);
    if (!pressfields_put_money(out, cents)) return false;
    press_form_say(out, " euro");
    return true;
}

static bool look_income_stands(core_buf_t *words, const money_sales_shared_night *night) {
    if (!look_money(words, "Stands now: bar ", night->bar_cents) || !look_money(words, ", door ", night->door_cents)) return false;
    if (night->visitors == 0) return true;
    press_form_say(words, ", visitors ");
    core_buf_put_u64(words, night->visitors);
    return !core_buf_overflow(words);
}

bool press_form_income_look(const press_form_looking *looking) {
    const money_sales_shared_sales *sales = looking->host->state(looking->memory, "money.sales_shared", sizeof(money_sales_shared_sales));
    core_str_t date = {0};
    int32_t day = 0;
    if (!json_get_str(json_obj_get(looking->args, core_str_from_cstr("date")), &date) || !eutime_day_from_text(date, &day) || sales == NULL) {
        return press_form_look_refuse(looking, "The income of this night cannot be read now. Nothing changed.");
    }
    const money_sales_shared_night *night = money_sales_shared_night_of(sales, day);
    if (night != NULL && night->source == MONEY_SOURCE_RECEIPTS) {
        return press_form_look_refuse(looking, "This night has receipts from the till, so its income is not entered by hand. Nothing changed.");
    }
    if (night == NULL || night->source == MONEY_SOURCE_NONE) {
        press_form_say(&looking->room->words, "Nothing is entered for this night yet.");
        return true;
    }
    return look_income_stands(&looking->room->words, night);
}

static bool look_cost_sets(core_buf_t *sets, const costs_ask_plan *plan) {
    press_form_say(sets, "{\"confirm\":true,\"seen\":");
    core_buf_put_u64(sets, (uint64_t)plan->look.seen);
    press_form_say(sets, ",\"amount\":");
    if (!pressfields_put_money(sets, plan->entry.amount_cents)) return false;
    if (plan->look.event[0] != '\0') {
        press_form_say(sets, ",\"event\":\"");
        press_form_say(sets, plan->look.event);
        press_form_say(sets, "\"");
    }
    press_form_say(sets, "}");
    return !core_buf_overflow(sets);
}

bool press_form_cost_look(const press_form_looking *looking) {
    press_form_room *room = looking->room;
    args_reader reader;
    costs_ask_in input = {.reader = &reader, .person = looking->person, .tool = MONEY_TOOL_SET_COST,
                          .book = looking->host->state(looking->memory, "money.costs", sizeof(costs_book)),
                          .venue = looking->host->state(looking->memory, "money.venue", sizeof(money_venue_venue)),
                          .sales = looking->host->state(looking->memory, "money.sales_shared", sizeof(money_sales_shared_sales)),
                          .today = eutime_night(looking->now_utc, MONEY_VENUE_UTC_OFFSET_S)};
    costs_ask_plan *plan = core_arena_alloc(&room->arena, sizeof *plan, _Alignof(costs_ask_plan));
    input.shifts = core_arena_alloc(&room->arena, MONEY_VENUE_PER_EVENT * sizeof *input.shifts, _Alignof(money_venue_shifts_shift));
    if (plan == NULL || input.shifts == NULL || input.book == NULL || input.venue == NULL || input.sales == NULL ||
        !args_open(&reader, &room->arena, core_buf_str(&room->args), &room->words)) {
        return press_form_look_refuse(looking, "The costs cannot be read now. Nothing changed.");
    }
    costs_enter_plan_tool(&input, plan);
    if (!plan->look.stands || args_failing(&reader)) return false;
    core_buf_truncate(&room->words, plan->look.said_bytes);
    return look_cost_sets(&room->sets, plan);
}
