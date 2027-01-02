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

typedef enum gap_filter_rc {
    GAP_FILTER_UNCHANGED = 0,
    GAP_FILTER_DROPPED,
    GAP_FILTER_EMPTY,
    GAP_FILTER_FAILED
} gap_filter_rc;

static bool gap_value_given(const json_value_t *value) {
    core_str_t text = {0};
    if (value == NULL || json_type(value) == JSON_NULL) return false;
    if (json_type(value) == JSON_ARRAY) return json_len(value) > 0u;
    if (json_get_str(value, &text)) return core_str_trim(text).len > 0u;
    return true;
}

static bool gap_row_has_figure(const json_value_t *row) {
    if (json_type(row) != JSON_OBJECT) return true;
    return gap_value_given(json_obj_get(row, core_str_from_cstr("number"))) ||
           gap_value_given(json_obj_get(row, core_str_from_cstr("amount")));
}

static gap_filter_rc gap_count_rows(const json_value_t *args, uint32_t *kept, uint32_t *dropped) {
    core_str_t key = {0};
    const json_value_t *answers = json_obj_get(args, core_str_from_cstr("answers"));
    *kept = 0u;
    *dropped = 0u;
    if (!json_get_str(json_obj_get(args, core_str_from_cstr("gap")), &key)) return GAP_FILTER_UNCHANGED;
    if (!core_str_starts_with(key, core_str_from_cstr("night-")) || json_type(answers) != JSON_ARRAY) {
        return GAP_FILTER_UNCHANGED;
    }
    for (size_t index = 0u; index < json_len(answers); index++) {
        if (gap_row_has_figure(json_at(answers, index))) (*kept)++;
        else (*dropped)++;
    }
    if (*dropped == 0u) return GAP_FILTER_UNCHANGED;
    return *kept == 0u ? GAP_FILTER_EMPTY : GAP_FILTER_DROPPED;
}

static bool gap_write_member(core_buf_t *out, core_str_t key, const json_value_t *value, bool comma) {
    if (comma) core_buf_put_char(out, ',');
    core_buf_put_char(out, '"');
    core_buf_put_str(out, key);
    core_buf_put_str(out, core_str_from_cstr("\":"));
    return json_write(out, value);
}

static bool gap_write_kept_rows(core_buf_t *out, const json_value_t *answers) {
    bool comma = false;
    core_buf_put_str(out, core_str_from_cstr("\"answers\":["));
    for (size_t index = 0u; index < json_len(answers); index++) {
        const json_value_t *row = json_at(answers, index);
        if (!gap_row_has_figure(row)) continue;
        if (comma) core_buf_put_char(out, ',');
        if (!json_write(out, row)) return false;
        comma = true;
    }
    core_buf_put_char(out, ']');
    return !core_buf_overflow(out);
}

static bool gap_write_one(core_buf_t *out, const json_value_t *args, size_t index, bool comma) {
    core_str_t key = json_key_at(args, index);
    if (!core_str_eq(key, core_str_from_cstr("answers"))) {
        return gap_write_member(out, key, json_at(args, index), comma);
    }
    if (comma) core_buf_put_char(out, ',');
    return gap_write_kept_rows(out, json_at(args, index));
}

static bool gap_write_filtered(core_buf_t *out, const json_value_t *args, int64_t seen) {
    bool comma = false;
    core_buf_put_char(out, '{');
    for (size_t index = 0u; index < json_len(args); index++) {
        if (!gap_write_one(out, args, index, comma)) return false;
        comma = true;
    }
    if (seen >= 0) {
        if (comma) core_buf_put_char(out, ',');
        press_form_say(out, "\"confirm\":true,\"seen\":");
        core_buf_put_u64(out, (uint64_t)seen);
    }
    core_buf_put_char(out, '}');
    return !core_buf_overflow(out);
}

static gap_filter_rc gap_prepare_args(const press_form_looking *looking, core_str_t *arguments, bool *replaced) {
    uint32_t kept = 0u;
    uint32_t dropped = 0u;
    gap_filter_rc status = gap_count_rows(looking->args, &kept, &dropped);
    char *place;
    core_buf_t out;
    *replaced = false;
    *arguments = core_buf_str(&looking->room->args);
    if (status != GAP_FILTER_DROPPED) return status;
    place = core_arena_alloc(&looking->room->arena, sizeof looking->room->args_bytes, 1u);
    if (place == NULL) return GAP_FILTER_FAILED;
    core_buf_start(&out, place, sizeof looking->room->args_bytes);
    if (!gap_write_filtered(&out, looking->args, -1)) return GAP_FILTER_FAILED;
    *arguments = core_buf_str(&out);
    *replaced = true;
    return GAP_FILTER_DROPPED;
}

static bool look_gap_sets(const press_form_looking *looking, const ask_money_sheet_gap *gap, bool replaced) {
    core_buf_t *sets = &looking->room->sets;
    if (replaced) {
        looking->room->sets_replaces = true;
        return gap_write_filtered(sets, looking->args, gap->seen);
    }
    press_form_say(sets, "{\"confirm\":true,\"seen\":");
    core_buf_put_u64(sets, (uint64_t)gap->seen);
    press_form_say(sets, "}");
    return !core_buf_overflow(sets);
}

bool press_form_answer_gap_look(const press_form_looking *looking) {
    press_form_room *room = looking->room;
    ask_money_sheet_gap gap;
    core_str_t arguments = {0};
    bool replaced = false;
    gap_filter_rc filtered = gap_prepare_args(looking, &arguments, &replaced);
    if (filtered == GAP_FILTER_EMPTY) return press_form_look_refuse(looking, "answers: Please fill this in.");
    if (filtered == GAP_FILTER_FAILED) return press_form_look_refuse(looking, "The costs cannot be read now. Nothing changed.");
    const ask_money_sheet_read read = {.book = clubd_page_state(looking->ports, "money.costs", sizeof(costs_book)),
                                       .venue = clubd_page_state(looking->ports, "money.venue", sizeof(money_venue_venue)),
                                       .sales = clubd_page_state(looking->ports, "money.sales_shared", sizeof(money_sales_shared_sales)),
                                       .arena = &room->arena, .text = &room->words, .arguments = arguments,
                                       .person = looking->person, .today = eutime_night(looking->now_utc, MONEY_VENUE_UTC_OFFSET_S)};
    ask_money_sheet_rc found = ask_money_sheet_answer_gap(&read, &gap);
    if (found == ASK_MONEY_SHEET_UNREADABLE) return press_form_look_refuse(looking, "The costs cannot be read now. Nothing changed.");
    return found == ASK_MONEY_SHEET_STANDS && look_gap_sets(looking, &gap, replaced);
}

static bool look_seen_sets(core_buf_t *sets, int64_t seen) {
    press_form_say(sets, "{\"confirm\":true,\"seen\":");
    core_buf_put_u64(sets, (uint64_t)seen);
    press_form_say(sets, "}");
    return !core_buf_overflow(sets);
}

bool press_form_till_day_look(const press_form_looking *looking) {
    press_form_room *room = looking->room;
    ask_money_sheet_gap day;
    const ask_money_sheet_read read = {.book = clubd_page_state(looking->ports, "money.costs", sizeof(costs_book)),
                                       .venue = clubd_page_state(looking->ports, "money.venue", sizeof(money_venue_venue)),
                                       .sales = clubd_page_state(looking->ports, "money.sales_shared", sizeof(money_sales_shared_sales)),
                                       .arena = &room->arena, .text = &room->words, .arguments = core_buf_str(&room->args),
                                       .person = looking->person, .today = eutime_night(looking->now_utc, MONEY_VENUE_UTC_OFFSET_S)};
    ask_money_sheet_rc found = ask_money_sheet_set_till_day(&read, &day);
    if (found == ASK_MONEY_SHEET_UNREADABLE) return press_form_look_refuse(looking, "The costs cannot be read now. Nothing changed.");
    return found == ASK_MONEY_SHEET_STANDS && look_seen_sets(&room->sets, day.seen);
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
