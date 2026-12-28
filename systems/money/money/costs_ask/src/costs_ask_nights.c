#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_ask/src/costs_ask_part.h"

typedef struct costs_ask_night {
    int32_t day;
    uint8_t weekday;
    uint8_t series[MONEY_COSTS_ID_BYTES];
} costs_ask_night;

static bool on_night(const costs_ask_work *work, size_t index, int32_t day, const money_venue_event **event) {
    *event = money_venue_event_at(work->input->venue, index);
    return *event != NULL && money_venue_event_night(*event) == day;
}

static void series_of(const costs_ask_work *work, const uint8_t wanted[MONEY_COSTS_ID_BYTES], costs_ask_night *night) {
    const money_venue_event *event = NULL;
    memset(night->series, 0, sizeof night->series);
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        if (!on_night(work, index, night->day, &event) || costs_no_id(event->series)) continue;
        if (!costs_no_id(night->series) && !costs_same_id(event->series, wanted)) continue;
        memcpy(night->series, event->series, sizeof night->series);
        if (costs_same_id(event->series, wanted)) return;
    }
}

static bool night_at(const costs_ask_work *work, const costs_ask_from *from, uint32_t index, costs_ask_night *night) {
    night->day = work->input->sales->nights[index].night;
    night->weekday = costs_weekday(night->day);
    if (night->day < from->since || (from->days & (1u << night->weekday)) == 0) return false;
    series_of(work, from->series, night);
    return costs_no_id(from->series) || costs_same_id(from->series, night->series);
}

static uint32_t nights_held(const costs_ask_work *work) {
    uint32_t held = work->input->sales->n_nights;
    return held < MONEY_SALES_SHARED_NIGHTS_CAP ? held : MONEY_SALES_SHARED_NIGHTS_CAP;
}

static void old_add(costs_ask_old *old, bool said, int64_t value) {
    old->nights++;
    if (!said) {
        old->none++;
        return;
    }
    if (old->nights - old->none == 1 || value < old->low) old->low = value;
    if (old->nights - old->none == 1 || value > old->high) old->high = value;
}

static void put_count(costs_ask_work *work, const costs_ask_from *from, const costs_ask_old *old, const char *what) {
    costs_words_text(work->text, "\n");
    costs_words_number(work->text, old->nights);
    costs_words_text(work->text, " of the ");
    costs_words_number(work->text, old->since_nights);
    costs_words_text(work->text, " nights with income since ");
    costs_words_day(work->text, from->since);
    costs_words_text(work->text, what);
}

static bool rate_wins(const costs_ask_work *work, const money_costs_rate_set *said, const costs_ask_night *night,
                      costs_rate_answer *now) {
    costs_when when = {.day = night->day, .weekday = night->weekday};
    costs_rate_answer general = costs_rate_for(work->input->book, said->line, &when);
    memcpy(when.series, night->series, sizeof when.series);
    *now = costs_rate_for(work->input->book, said->line, &when);
    if (costs_no_id(said->series) && now->fact != general.fact) return false;
    if (!costs_no_id(said->series) && now->fact == general.fact) return true;
    return now->kind == COSTS_RATE_SILENT || said->since_day >= now->since_day;
}

static bool rate_differs(const money_costs_rate_set *said, const costs_ask_night *night, const costs_rate_answer *now) {
    uint32_t bit = 1u << night->weekday;
    if (said->state == MONEY_COSTS_RATE_IS_ENDED) return now->kind != COSTS_RATE_SILENT && now->kind != COSTS_RATE_END;
    if ((said->none_days & bit) != 0) return now->kind != COSTS_RATE_NONE;
    return now->kind != COSTS_RATE_AMOUNT || now->amount != said->amounts[night->weekday] || now->vat != said->vat ||
           now->estimated != (said->estimated != 0);
}

static void put_range(costs_ask_work *work, const costs_ask_old *old, bool percent) {
    if (old->nights == old->none) {
        costs_words_text(work->text, " Until now none of them had one.");
        return;
    }
    costs_words_text(work->text, " Until now from ");
    if (percent) costs_words_percent(work->text, (uint32_t)(old->low & UINT32_MAX));
    else costs_words_cents(work->text, old->low);
    costs_words_text(work->text, " to ");
    if (percent) costs_words_percent(work->text, (uint32_t)(old->high & UINT32_MAX));
    else costs_words_cents(work->text, old->high);
    costs_words_text(work->text, ", none on ");
    costs_words_number(work->text, old->none);
    costs_words_text(work->text, ".");
}

void costs_ask_rate_effect(costs_ask_work *work, const money_costs_rate_set *said) {
    costs_ask_from from = {.since = said->since_day,
                           .days = said->state == MONEY_COSTS_RATE_IS_ENDED
                                       ? MONEY_COSTS_WEEKDAYS_ALL
                                       : (uint8_t)((said->amount_days | said->none_days) & MONEY_COSTS_WEEKDAYS_ALL)};
    costs_ask_old old = {0};
    memcpy(from.series, said->series, sizeof from.series);
    for (uint32_t index = 0; index < nights_held(work); index++) {
        costs_ask_night night;
        costs_rate_answer now;
        if (!night_at(work, &from, index, &night)) continue;
        old.since_nights++;
        if (rate_wins(work, said, &night, &now) && rate_differs(said, &night, &now)) {
            old_add(&old, now.kind == COSTS_RATE_AMOUNT, now.amount);
        }
    }
    put_count(work, &from, &old, " change.");
    put_range(work, &old, work->input->book->line[said->line - 1].how == MONEY_COSTS_SHARE_OF_DOOR);
    costs_words_text(work->text, " By how much the sums of those nights change is not known here.");
}

static bool usual_holds(const money_costs_usual_set *held, const money_costs_usual_set *said,
                        const costs_ask_night *night) {
    if (held->line != said->line || held->since_day > night->day || (held->days & (1u << night->weekday)) == 0) {
        return false;
    }
    if (costs_same_id(held->series, said->series)) return held->since_day > said->since_day;
    return costs_no_id(said->series) && !costs_no_id(night->series) && costs_same_id(held->series, night->series);
}

static bool usual_blocked(const costs_ask_work *work, const money_costs_usual_set *said, const costs_ask_night *night) {
    for (uint32_t index = 0; index < work->input->book->n_usual && index < COSTS_USUAL_CAP; index++) {
        if (usual_holds(&work->input->book->usual[index], said, night)) return true;
    }
    return false;
}

static void usual_night(costs_ask_work *work, const money_costs_usual_set *said, const costs_ask_night *night,
                        costs_ask_old *old) {
    costs_when when = {.day = night->day, .weekday = night->weekday};
    uint32_t number = 0;
    bool known = false;
    memcpy(when.series, night->series, sizeof when.series);
    known = costs_usual_for(work->input->book, said->line, &when, &number);
    if (usual_blocked(work, said, night) || (known && number == said->number)) return;
    old_add(old, known, number);
}

void costs_ask_usual_effect(costs_ask_work *work, const money_costs_usual_set *said) {
    costs_ask_from from = {.since = said->since_day, .days = said->days};
    costs_ask_old old = {0};
    memcpy(from.series, said->series, sizeof from.series);
    for (uint32_t index = 0; index < nights_held(work); index++) {
        costs_ask_night night;
        if (!night_at(work, &from, index, &night)) continue;
        old.since_nights++;
        usual_night(work, said, &night, &old);
    }
    costs_words_text(work->text, " (");
    costs_words_number(work->text, old.nights);
    costs_words_text(work->text, " of ");
    costs_words_number(work->text, old.since_nights);
    costs_words_text(work->text, " nights with income since then get another usual number, ");
    costs_words_number(work->text, old.none);
    costs_words_text(work->text, " of them had none; sums not known here)");
}

typedef struct costs_ask_stood {
    int64_t pay;
    uint32_t shifts;
} costs_ask_stood;

static void count_event(const costs_ask_work *work, const money_venue_event *event, uint8_t position,
                        costs_ask_stood *stood) {
    money_venue_shifts_event held;
    money_venue_shifts_shift *shifts = work->input->shifts;
    size_t count = 0;
    if (!money_venue_shifts_event_of(work->input->venue, event->core.event_id, &held)) return;
    count = money_venue_shifts_view(work->input->venue, &held, shifts, MONEY_VENUE_PER_EVENT);
    for (size_t index = 0; index < count && index < MONEY_VENUE_PER_EVENT; index++) {
        if (shifts[index].position != position || shifts[index].person == 0) continue;
        stood->shifts++;
        if (shifts[index].pay_cents > 0) stood->pay += shifts[index].pay_cents;
    }
}

static uint32_t count_night(const costs_ask_work *work, int32_t day, uint8_t position, costs_ask_stood *stood) {
    const money_venue_event *event = NULL;
    uint32_t before = stood->shifts;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        if (on_night(work, index, day, &event)) count_event(work, event, position, stood);
    }
    return stood->shifts != before ? 1u : 0u;
}

void costs_ask_position_effect(costs_ask_work *work, const money_costs_position_set *said) {
    costs_ask_from from = {.since = said->since_day, .days = MONEY_COSTS_WEEKDAYS_ALL};
    costs_ask_old old = {0};
    costs_ask_stood stood = {0};
    for (uint32_t index = 0; index < nights_held(work); index++) {
        costs_ask_night night;
        if (!night_at(work, &from, index, &night)) continue;
        old.since_nights++;
        old.nights += count_night(work, night.day, said->position, &stood);
    }
    put_count(work, &from, &old, " have somebody at this position: ");
    costs_words_number(work->text, stood.shifts);
    costs_words_text(work->text, " shifts, pay written at them ");
    costs_words_cents(work->text, stood.pay);
    costs_words_text(work->text, " EUR. By how much the sums change is not known here.");
}

static bool vat_blocked(const costs_ask_work *work, const money_costs_income_vat_set *said, uint8_t bit, int32_t day) {
    for (uint32_t index = 0; index < work->input->book->n_income && index < COSTS_INCOME_CAP; index++) {
        const money_costs_income_vat_set *held = &work->input->book->income[index];
        if ((held->said & bit) != 0 && held->since_day <= day && held->since_day > said->since_day) return true;
    }
    return false;
}

static bool vat_night(const costs_ask_work *work, const money_costs_income_vat_set *said, int32_t day) {
    costs_income now = costs_income_vat(work->input->book, day);
    const uint16_t wanted[] = {said->bar_vat, said->door_vat, said->other_vat};
    const uint16_t held[] = {now.bar_vat, now.door_vat, now.other_vat};
    for (uint32_t part = 0; part < 3; part++) {
        uint8_t bit = (uint8_t)((1u << part) & UINT8_MAX);
        if ((said->said & bit) == 0 || vat_blocked(work, said, bit, day)) continue;
        if ((now.said & bit) == 0 || held[part] != wanted[part]) return true;
    }
    return false;
}

void costs_ask_vat_effect(costs_ask_work *work, const money_costs_income_vat_set *said) {
    costs_ask_from from = {.since = said->since_day, .days = MONEY_COSTS_WEEKDAYS_ALL};
    costs_ask_old old = {0};
    for (uint32_t index = 0; index < nights_held(work); index++) {
        costs_ask_night night;
        if (!night_at(work, &from, index, &night)) continue;
        old.since_nights++;
        if (vat_night(work, said, night.day)) old.nights++;
    }
    put_count(work, &from, &old, " are read with another VAT. By how much is not known here.");
}

typedef struct costs_ask_pay {
    const money_costs_person_set *said;
    int32_t day;
} costs_ask_pay;

static bool counts_at(const costs_ask_work *work, const money_venue_shifts_shift *shift, int32_t day) {
    uint32_t line = costs_position_owner(work->input->book, shift->position, day);
    return line != 0 && work->input->book->line[line - 1].how <= MONEY_COSTS_PER_HOUR;
}

static bool event_has_person(const costs_ask_work *work, const money_venue_event *event, const costs_ask_pay *pay) {
    money_venue_shifts_event held;
    money_venue_shifts_shift *shifts = work->input->shifts;
    size_t count = 0;
    if (!money_venue_shifts_event_of(work->input->venue, event->core.event_id, &held)) return false;
    count = money_venue_shifts_view(work->input->venue, &held, shifts, MONEY_VENUE_PER_EVENT);
    for (size_t index = 0; index < count && index < MONEY_VENUE_PER_EVENT; index++) {
        if (shifts[index].person == pay->said->whom && counts_at(work, &shifts[index], pay->day)) return true;
    }
    return false;
}

static bool night_has_person(const costs_ask_work *work, const costs_ask_pay *pay) {
    const money_venue_event *event = NULL;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        if (on_night(work, index, pay->day, &event) && event_has_person(work, event, pay)) return true;
    }
    return false;
}

static bool pay_differs(const costs_ask_work *work, const money_costs_person_set *said, int32_t day) {
    bool now = costs_person_salaried(work->input->book, said->whom, day);
    costs_ask_pay pay = {.said = said, .day = day};
    return now != costs_person_salaried_after(work->input->book, said, day) && night_has_person(work, &pay);
}

void costs_ask_person_effect(costs_ask_work *work, const money_costs_person_set *said) {
    uint32_t changed = 0;
    for (uint32_t index = 0; index < nights_held(work); index++) {
        if (pay_differs(work, said, work->input->sales->nights[index].night)) changed++;
    }
    costs_words_text(work->text, "\nThe figure changes on ");
    costs_words_number(work->text, changed);
    costs_words_text(work->text, " nights with income. By how much is not known here.");
}
