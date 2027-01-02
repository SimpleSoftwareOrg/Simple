#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_money/ask_money_sheet.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/trade/mix/mix_free/mix_free.h"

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
    const money_sales_shared_sales *sales = clubd_page_state(looking->ports, "money.sales_shared", sizeof(money_sales_shared_sales));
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

static bool look_cost_sets(core_buf_t *sets, const ask_money_sheet_cost *cost) {
    press_form_say(sets, "{\"confirm\":true,\"seen\":");
    core_buf_put_u64(sets, (uint64_t)cost->seen);
    press_form_say(sets, ",\"amount\":");
    if (!pressfields_put_money(sets, cost->amount_cents)) return false;
    if (cost->event[0] != '\0') {
        press_form_say(sets, ",\"event\":\"");
        press_form_say(sets, cost->event);
        press_form_say(sets, "\"");
    }
    press_form_say(sets, "}");
    return !core_buf_overflow(sets);
}

bool press_form_cost_look(const press_form_looking *looking) {
    press_form_room *room = looking->room;
    ask_money_sheet_cost cost;
    const ask_money_sheet_read read = {.book = clubd_page_state(looking->ports, "money.costs", sizeof(costs_book)),
                                       .venue = clubd_page_state(looking->ports, "money.venue", sizeof(money_venue_venue)),
                                       .sales = clubd_page_state(looking->ports, "money.sales_shared", sizeof(money_sales_shared_sales)),
                                       .arena = &room->arena, .text = &room->words, .arguments = core_buf_str(&room->args),
                                       .person = looking->person, .today = eutime_night(looking->now_utc, MONEY_VENUE_UTC_OFFSET_S)};
    ask_money_sheet_rc found = ask_money_sheet_set_cost(&read, &cost);
    if (found == ASK_MONEY_SHEET_UNREADABLE) return press_form_look_refuse(looking, "The costs cannot be read now. Nothing changed.");
    return found == ASK_MONEY_SHEET_STANDS && look_cost_sets(&room->sets, &cost);
}

static bool look_gap_sets(core_buf_t *sets, const ask_money_sheet_gap *gap) {
    press_form_say(sets, "{\"confirm\":true,\"seen\":");
    core_buf_put_u64(sets, (uint64_t)gap->seen);
    press_form_say(sets, "}");
    return !core_buf_overflow(sets);
}

bool press_form_answer_gap_look(const press_form_looking *looking) {
    press_form_room *room = looking->room;
    ask_money_sheet_gap gap;
    const ask_money_sheet_read read = {.book = clubd_page_state(looking->ports, "money.costs", sizeof(costs_book)),
                                       .venue = clubd_page_state(looking->ports, "money.venue", sizeof(money_venue_venue)),
                                       .sales = clubd_page_state(looking->ports, "money.sales_shared", sizeof(money_sales_shared_sales)),
                                       .arena = &room->arena, .text = &room->words, .arguments = core_buf_str(&room->args),
                                       .person = looking->person, .today = eutime_night(looking->now_utc, MONEY_VENUE_UTC_OFFSET_S)};
    ask_money_sheet_rc found = ask_money_sheet_answer_gap(&read, &gap);
    if (found == ASK_MONEY_SHEET_UNREADABLE) return press_form_look_refuse(looking, "The costs cannot be read now. Nothing changed.");
    return found == ASK_MONEY_SHEET_STANDS && look_gap_sets(&room->sets, &gap);
}

static bool look_free_stands(core_buf_t *words, const mix_free_night *night) {
    press_form_say(words, "Stands now: ");
    core_buf_put_u64(words, night->people);
    press_form_say(words, " free");
    if (night->reason[0] != '\0') {
        press_form_say(words, ", reason: ");
        press_form_say(words, night->reason);
    }
    press_form_say(words, ".");
    return !core_buf_overflow(words);
}

bool press_form_free_look(const press_form_looking *looking) {
    const mix_free_book *book = clubd_page_state(looking->ports, "mix.free", sizeof(mix_free_book));
    core_str_t date = {0};
    int32_t day = 0;
    if (!json_get_str(json_obj_get(looking->args, core_str_from_cstr("date")), &date) || !eutime_day_from_text(date, &day) || book == NULL) {
        return press_form_look_refuse(looking, "The free entrances of this night cannot be read now. Nothing changed.");
    }
    const mix_free_night *night = mix_free_night_of(book, day);
    if (night == NULL || night->people == 0) {
        press_form_say(&looking->room->words, "Nothing is entered for this night yet.");
        return true;
    }
    return look_free_stands(&looking->room->words, night);
}
