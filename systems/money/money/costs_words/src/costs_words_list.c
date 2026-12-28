#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_words/costs_words.h"

enum { COSTS_WORDS_TAIL_ROOM = 160, COSTS_WORDS_SERIES_MAX = 4, COSTS_WORDS_PEOPLE_MAX = 16 };

typedef struct costs_words_answers {
    costs_rate_answer rate[MONEY_COSTS_WEEKDAYS];
    uint32_t number[MONEY_COSTS_WEEKDAYS];
    bool said[MONEY_COSTS_WEEKDAYS];
    uint8_t paid[MONEY_COSTS_WEEKDAYS];
} costs_words_answers;

typedef struct costs_words_line {
    const costs_words_from *from;
    uint32_t line;
    const uint8_t *series;
} costs_words_line;

static costs_when when_of(const costs_words_line *one, uint32_t weekday) {
    costs_when when = {.day = one->from->day, .weekday = (uint8_t)(weekday & UINT8_MAX)};
    for (uint32_t index = 0; index < MONEY_COSTS_ID_BYTES; index++) when.series[index] = one->series[index];
    return when;
}

static uint8_t paid_of(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        if (book->rate[index].said.fact == fact) return book->rate[index].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

static void ask_rates(const costs_words_line *one, costs_words_answers *answers) {
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        costs_when when = when_of(one, day);
        answers->rate[day] = costs_rate_for(one->from->book, one->line, &when);
        answers->said[day] = answers->rate[day].kind == COSTS_RATE_AMOUNT || answers->rate[day].kind == COSTS_RATE_NONE;
        answers->paid[day] = paid_of(one->from->book, answers->rate[day].fact);
    }
}

static void ask_usual(const costs_words_line *one, costs_words_answers *answers) {
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        costs_when when = when_of(one, day);
        answers->said[day] = costs_usual_for(one->from->book, one->line, &when, &answers->number[day]);
    }
}

static bool same_answer(const costs_words_answers *answers, uint32_t left, uint32_t right) {
    const costs_rate_answer *first = &answers->rate[left];
    const costs_rate_answer *second = &answers->rate[right];
    if (answers->said[left] != answers->said[right] || answers->number[left] != answers->number[right]) return false;
    if (answers->paid[left] != answers->paid[right]) return false;
    if (first->kind != second->kind || first->amount != second->amount) return false;
    return first->vat == second->vat && first->estimated == second->estimated;
}

static uint8_t days_like(const costs_words_answers *answers, uint32_t day) {
    uint8_t days = 0;
    for (uint32_t other = 0; other < MONEY_COSTS_WEEKDAYS; other++) {
        if (same_answer(answers, day, other)) days = (uint8_t)((days | (1u << other)) & UINT8_MAX);
    }
    return days;
}

static void put_rate_value(core_buf_t *text, const costs_line *line, const costs_rate_answer *rate) {
    if (rate->kind == COSTS_RATE_NONE) {
        costs_words_text(text, "no rate");
        return;
    }
    if (line->how == MONEY_COSTS_SHARE_OF_DOOR) {
        costs_words_percent(text, (uint32_t)(rate->amount & UINT32_MAX));
        return;
    }
    costs_words_cents(text, rate->amount);
    costs_words_text(text, " EUR (VAT ");
    costs_words_percent(text, rate->vat);
    costs_words_text(text, rate->estimated ? ", about)" : ")");
}

static bool put_groups(core_buf_t *text, const costs_words_line *one, const costs_words_answers *answers, bool rates) {
    uint8_t done = 0;
    bool put = false;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        uint8_t days = days_like(answers, day);
        if (!answers->said[day] || (done & (1u << day)) != 0) continue;
        done = (uint8_t)((done | days) & UINT8_MAX);
        costs_words_text(text, put ? "; " : " ");
        put = true;
        costs_words_weekdays(text, days);
        costs_words_text(text, " ");
        if (rates) {
            put_rate_value(text, &one->from->book->line[one->line - 1], &answers->rate[day]);
            if (answers->rate[day].kind == COSTS_RATE_AMOUNT) costs_words_paid(text, answers->paid[day]);
        } else costs_words_quarters(text, answers->number[day]);
    }
    return put;
}

static void put_rates(core_buf_t *text, const costs_words_line *one) {
    costs_words_answers answers = {0};
    ask_rates(one, &answers);
    costs_words_text(text, " Rate, ");
    costs_words_kind(text, one->from->venue, one->series);
    costs_words_text(text, ":");
    if (!put_groups(text, one, &answers, true)) costs_words_text(text, " none today");
    costs_words_text(text, ".");
}

static void put_usual(core_buf_t *text, const costs_words_line *one) {
    costs_words_answers answers = {0};
    size_t before = core_buf_len(text);
    ask_usual(one, &answers);
    costs_words_text(text, " Usual crew, ");
    costs_words_kind(text, one->from->venue, one->series);
    costs_words_text(text, ":");
    if (!put_groups(text, one, &answers, false)) core_buf_truncate(text, before);
    else costs_words_text(text, ".");
}

static bool series_has_own(const costs_book *book, uint32_t line, const uint8_t *series) {
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (rate->line == line && costs_same_id(rate->series, series)) return true;
    }
    for (uint32_t index = 0; index < book->n_usual && index < COSTS_USUAL_CAP; index++) {
        const money_costs_usual_set *usual = &book->usual[index];
        if (usual->line == line && costs_same_id(usual->series, series)) return true;
    }
    return false;
}

static bool seen_series(const money_venue_venue *venue, size_t upto, const uint8_t *series) {
    for (size_t index = 0; index < upto; index++) {
        const money_venue_event *event = money_venue_event_at(venue, index);
        if (event != NULL && costs_same_id(event->series, series)) return true;
    }
    return false;
}

static void put_own_series(core_buf_t *text, const costs_words_line *one) {
    uint32_t shown = 0;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP && shown < COSTS_WORDS_SERIES_MAX; index++) {
        const money_venue_event *event = money_venue_event_at(one->from->venue, index);
        if (event == NULL || costs_no_id(event->series)) continue;
        if (seen_series(one->from->venue, index, event->series)) continue;
        if (!series_has_own(one->from->book, one->line, event->series)) continue;
        costs_words_line own = {.from = one->from, .line = one->line, .series = event->series};
        put_rates(text, &own);
        put_usual(text, &own);
        shown++;
    }
}

static void put_positions(core_buf_t *text, const costs_words_line *one) {
    const char *before = " Position: ";
    for (uint32_t index = 0; index < MONEY_VENUE_POSITIONS_CAP; index++) {
        const money_venue_position *position = &one->from->venue->roster.position[index];
        if (position->number == 0) continue;
        if (!costs_position_holds(one->from->book, one->line, position->number, one->from->day)) continue;
        costs_words_text(text, before);
        core_buf_put_str(text, costs_words_stored(position->name, MONEY_VENUE_NAME_BYTES));
        before = ", ";
    }
}

static void put_end(core_buf_t *text, const costs_words_line *one) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    int32_t later = costs_rate_later_than(one->from->book, one->line, every, one->from->day);
    if (costs_line_ended(one->from->book, one->line, one->from->day)) costs_words_text(text, " Ended.");
    if (later == 0) return;
    costs_words_text(text, " Changes from ");
    costs_words_day(text, later);
    costs_words_text(text, " are stored.");
}

static void put_line(core_buf_t *text, const costs_words_from *from, uint32_t line) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    costs_words_line one = {.from = from, .line = line, .series = every};
    const costs_line *held = &from->book->line[line - 1];
    core_buf_put_str(text, costs_words_name(from->book, line));
    costs_words_text(text, ": ");
    costs_words_text(text, costs_words_how(held->how));
    costs_words_text(text, ", ");
    costs_words_text(text, costs_words_result(held->result));
    costs_words_text(text, ".");
    put_end(text, &one);
    if (held->result != MONEY_COSTS_IS_ONCE) {
        put_rates(text, &one);
        put_usual(text, &one);
        put_own_series(text, &one);
        put_positions(text, &one);
    }
    costs_words_text(text, "\n");
}

static void put_vat_of(core_buf_t *text, const char *name, bool said, uint16_t vat) {
    costs_words_text(text, name);
    if (said) costs_words_percent(text, vat);
    else costs_words_text(text, "not known");
}

static void put_income(core_buf_t *text, const costs_words_from *from) {
    costs_income income = costs_income_vat(from->book, from->day);
    put_vat_of(text, "VAT in the income: bar ", (income.said & MONEY_COSTS_INCOME_BAR) != 0, income.bar_vat);
    put_vat_of(text, ", door ", (income.said & MONEY_COSTS_INCOME_DOOR) != 0, income.door_vat);
    put_vat_of(text, ", other tills ", (income.said & MONEY_COSTS_INCOME_OTHER) != 0, income.other_vat);
    costs_words_text(text, ".\nNewest change: ");
    costs_words_number(text, from->book->last_fact);
    costs_words_text(text, ".\n");
}

static void put_person(core_buf_t *text, const costs_words_from *from, const money_costs_person_set *said) {
    core_buf_put_str(text, money_venue_person_name(from->venue, said->whom));
    costs_words_text(text, said->state == MONEY_COSTS_PERSON_IS_COVERED ? ": on a monthly pay from "
                                                                       : ": shifts count again from ");
    costs_words_day(text, said->since_day);
    costs_words_text(text, " (change ");
    costs_words_number(text, said->fact);
    costs_words_text(text, ").\n");
}

static void put_monthly(core_buf_t *text, const costs_words_from *from) {
    uint32_t shown = 0;
    uint32_t left = 0;
    for (uint32_t index = 0; index < from->book->n_salaried && index < COSTS_SALARIED_CAP; index++) {
        const money_costs_person_set *said = &from->book->salaried[index];
        if (!costs_person_stands(from->book, said)) continue;
        if (shown >= COSTS_WORDS_PEOPLE_MAX) {
            left++;
            continue;
        }
        shown++;
        put_person(text, from, said);
    }
    if (left == 0) return;
    costs_words_number(text, left);
    costs_words_text(text, " more changes of monthly pay do not fit this answer.\n");
}

static void put_left_out(core_buf_t *text, uint32_t left) {
    costs_words_number(text, left);
    costs_words_text(text, " more lines do not fit this answer.\n");
}

void costs_words_list(core_buf_t *text, const costs_words_from *from) {
    uint32_t lines = from->book->n_lines < COSTS_LINES_CAP ? from->book->n_lines : COSTS_LINES_CAP;
    costs_words_text(text, "Cost lines on ");
    costs_words_day(text, from->day);
    costs_words_text(text, lines == 0 ? ": none yet.\n" : ":\n");
    put_income(text, from);
    put_monthly(text, from);
    for (uint32_t line = 1; line <= lines; line++) {
        size_t before = core_buf_len(text);
        put_line(text, from, line);
        if (core_buf_len(text) + COSTS_WORDS_TAIL_ROOM <= COSTS_WORDS_ANSWER_MAX) continue;
        core_buf_truncate(text, before);
        put_left_out(text, lines - line + 1);
        return;
    }
}
