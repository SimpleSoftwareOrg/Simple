#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/money/money/costs_words/costs_words.h"

enum { COSTS_WORDS_ROW_ROOM = 900, COSTS_WORDS_TODAY_ROWS = 3, COSTS_WORDS_MARKED_DAYS = 62 };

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
    const money_costs_rate_set *rate;
    const money_costs_usual_set *usual;
    bool ends_shown;
} costs_words_line;

static const uint8_t costs_words_every[MONEY_COSTS_ID_BYTES];

static costs_when when_of(const costs_words_line *one, uint32_t weekday) {
    costs_when when = {.day = one->from->day, .weekday = core_at_most_u8(weekday, MONEY_COSTS_WEEKDAYS - 1u)};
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
        uint8_t kind = 0;
        answers->rate[day] = costs_rate_with(one->from->book, one->rate, one->line, &when);
        kind = answers->rate[day].kind;
        answers->said[day] = kind == COSTS_RATE_AMOUNT || kind == COSTS_RATE_NONE || (one->ends_shown && kind == COSTS_RATE_END);
        answers->paid[day] = paid_of(one->from->book, answers->rate[day].fact);
    }
}

static void ask_usual(const costs_words_line *one, costs_words_answers *answers) {
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        costs_when when = when_of(one, day);
        costs_usual_answer usual = costs_usual_with(one->from->book, one->usual, one->line, &when);
        answers->said[day] = usual.said;
        answers->number[day] = usual.number;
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
        if (same_answer(answers, day, other)) days = ((days | (1u << other)) & UINT8_MAX);
    }
    return days;
}

static void put_figure(core_buf_t *text, uint8_t how, const costs_rate_answer *rate) {
    uint32_t percent = 0;
    if (how == MONEY_COSTS_SHARE_OF_DOOR && rate->amount >= 0 && core_narrow_u32((uint64_t)rate->amount, &percent)) {
        costs_words_percent(text, percent);
    } else if (how == MONEY_COSTS_SHARE_OF_DOOR) {
        costs_words_cents(text, rate->amount);
        costs_words_text(text, " %");
    } else {
        costs_words_cents(text, rate->amount);
        costs_words_text(text, " EUR");
    }
    costs_words_text(text, " (VAT ");
    costs_words_percent(text, rate->vat);
    costs_words_text(text, rate->estimated ? ", about)" : ")");
}

static void put_rate_value(core_buf_t *text, uint8_t how, const costs_rate_answer *rate) {
    if (rate->kind == COSTS_RATE_NONE) costs_words_text(text, "no rate");
    else if (rate->kind == COSTS_RATE_END) costs_words_text(text, "the line is ended");
    else put_figure(text, how, rate);
}

static bool put_groups(core_buf_t *text, const costs_words_line *one, const costs_words_answers *answers, bool rates) {
    uint8_t done = 0;
    bool put = false;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        uint8_t days = days_like(answers, day);
        if (!answers->said[day] || (done & (1u << day)) != 0) continue;
        done = ((done | days) & UINT8_MAX);
        costs_words_text(text, put ? "; " : " ");
        put = true;
        costs_words_weekdays(text, days);
        costs_words_text(text, " ");
        if (rates) {
            put_rate_value(text, one->from->book->line[one->line - 1].how, &answers->rate[day]);
            if (answers->rate[day].kind == COSTS_RATE_AMOUNT) costs_words_paid(text, answers->paid[day]);
        } else costs_words_quarters(text, answers->number[day]);
    }
    return put;
}

static void put_rates(core_buf_t *text, const costs_words_line *one, const char *nothing) {
    costs_words_answers answers = {0};
    ask_rates(one, &answers);
    costs_words_text(text, " Rate, ");
    costs_words_kind(text, one->from->venue, one->series);
    costs_words_text(text, ":");
    if (!put_groups(text, one, &answers, true)) costs_words_text(text, nothing);
    costs_words_text(text, ".");
}

static void put_usual(core_buf_t *text, const costs_words_line *one, const char *nothing) {
    costs_words_answers answers = {0};
    ask_usual(one, &answers);
    costs_words_text(text, " Usual crew, ");
    costs_words_kind(text, one->from->venue, one->series);
    costs_words_text(text, ":");
    if (!put_groups(text, one, &answers, false)) costs_words_text(text, nothing);
    costs_words_text(text, ".");
}

static const char *position_name(const money_venue_venue *venue, uint8_t number) {
    for (uint32_t index = 0; index < MONEY_VENUE_POSITIONS_CAP; index++) {
        if (venue->roster.position[index].number == number) return venue->roster.position[index].name;
    }
    return "";
}

static void put_position_name(core_buf_t *text, const money_venue_venue *venue, uint8_t number) {
    core_buf_put_str(text, costs_words_stored(position_name(venue, number), MONEY_VENUE_NAME_BYTES));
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
    int32_t later = costs_rate_later_than(one->from->book, one->line, costs_words_every, one->from->day);
    if (costs_line_ended(one->from->book, one->line, one->from->day)) costs_words_text(text, " Ended.");
    if (later == 0) return;
    costs_words_text(text, " Changes from ");
    costs_words_day(text, later);
    costs_words_text(text, " are stored.");
}

static void put_title(core_buf_t *text, const costs_words_line *one) {
    const costs_line *held = &one->from->book->line[one->line - 1];
    core_buf_put_str(text, costs_words_name(one->from->book, one->line));
    costs_words_text(text, ": ");
    costs_words_text(text, costs_words_how(held->how));
    costs_words_text(text, ", ");
    costs_words_text(text, costs_words_result(held->result));
    costs_words_text(text, ".");
    put_end(text, one);
}

static void put_line(core_buf_t *text, const costs_words_from *from, uint32_t line) {
    costs_words_line one = {.from = from, .line = line, .series = costs_words_every};
    put_title(text, &one);
    if (from->book->line[line - 1].result != MONEY_COSTS_IS_ONCE) put_rates(text, &one, " none today");
    costs_words_text(text, "\n");
}

static void put_vat_of(core_buf_t *text, const char *name, bool said, uint16_t vat) {
    costs_words_text(text, name);
    if (said) costs_words_percent(text, vat);
    else costs_words_text(text, "not known");
}

static void put_income(core_buf_t *text, costs_income income) {
    put_vat_of(text, "VAT in the income: bar ", (income.said & MONEY_COSTS_INCOME_BAR) != 0, income.bar_vat);
    put_vat_of(text, ", door ", (income.said & MONEY_COSTS_INCOME_DOOR) != 0, income.door_vat);
    put_vat_of(text, ", other tills ", (income.said & MONEY_COSTS_INCOME_OTHER) != 0, income.other_vat);
    costs_words_text(text, ".");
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

static void put_about(core_buf_t *text, const costs_words_from *from, int32_t since, const uint8_t *series) {
    core_buf_put_str(text, costs_words_name(from->book, from->line));
    costs_words_text(text, " from ");
    costs_words_day(text, since);
    costs_words_text(text, ", ");
    costs_words_kind(text, from->venue, series);
    costs_words_text(text, ", ");
}

static uint32_t stored(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

void costs_words_rate_fact(core_buf_t *text, uint8_t how, const money_costs_rate_set *rate) {
    uint8_t days = (rate->amount_days | rate->none_days);
    if (rate->state == MONEY_COSTS_RATE_IS_ENDED) {
        costs_words_text(text, "the line ends");
    } else {
        costs_words_weekdays(text, days);
        costs_words_text(text, " ");
        for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
            if ((rate->amount_days & (1u << day)) == 0) continue;
            costs_rate_answer figure = {.amount = rate->amounts[day], .vat = rate->vat, .estimated = rate->estimated != 0};
            put_figure(text, how, &figure);
            costs_words_paid(text, rate->paid);
            break;
        }
        if (rate->amount_days == 0) costs_words_text(text, "no rate");
    }
    costs_words_text(text, " (change ");
    costs_words_number(text, rate->fact);
    costs_words_text(text, ")");
}

void costs_words_usual_fact(core_buf_t *text, const money_costs_usual_set *usual) {
    costs_words_weekdays(text, usual->days);
    costs_words_text(text, " ");
    costs_words_quarters(text, usual->number);
    costs_words_text(text, " (change ");
    costs_words_number(text, usual->fact);
    costs_words_text(text, ")");
}

static void put_part_of(core_buf_t *text, const char *name, bool said, uint16_t vat) {
    if (!said) return;
    costs_words_text(text, name);
    costs_words_percent(text, vat);
}

void costs_words_vat_fact(core_buf_t *text, const money_costs_income_vat_set *said) {
    put_part_of(text, " bar ", (said->said & MONEY_COSTS_INCOME_BAR) != 0, said->bar_vat);
    put_part_of(text, " door ", (said->said & MONEY_COSTS_INCOME_DOOR) != 0, said->door_vat);
    put_part_of(text, " other tills ", (said->said & MONEY_COSTS_INCOME_OTHER) != 0, said->other_vat);
    costs_words_text(text, " (change ");
    costs_words_number(text, said->fact);
    costs_words_text(text, ")");
}

void costs_words_rate_afterwards(core_buf_t *text, const costs_words_from *from, const money_costs_rate_set *extra) {
    costs_words_line one = {.from = from, .line = extra->line, .series = extra->series, .rate = extra, .ends_shown = true};
    costs_words_text(text, "\nAfterwards, on that day:");
    put_rates(text, &one, " none");
}

void costs_words_usual_afterwards(core_buf_t *text, const costs_words_from *from, const money_costs_usual_set *extra) {
    costs_words_line one = {.from = from, .line = extra->line, .series = extra->series, .usual = extra};
    costs_words_text(text, "\nAfterwards, on that day:");
    put_usual(text, &one, " no number");
}

void costs_words_vat_afterwards(core_buf_t *text, const costs_words_from *from, const money_costs_income_vat_set *extra) {
    costs_words_text(text, "\nAfterwards, on that day: ");
    put_income(text, costs_income_with(from->book, extra, from->day));
}

static void put_position_row(core_buf_t *text, const costs_words_from *from, uint32_t index) {
    const costs_position *said = &from->book->position[index];
    if (said->line != from->line) return;
    costs_words_text(text, "position ");
    put_position_name(text, from->venue, said->position);
    costs_words_text(text, said->state == MONEY_COSTS_POSITION_IS_SET ? " from " : " no longer from ");
    costs_words_day(text, said->since_day);
    costs_words_text(text, " (change ");
    costs_words_number(text, said->fact);
    costs_words_text(text, ")\n");
}

static void put_rate_row(core_buf_t *text, const costs_words_from *from, uint32_t index) {
    const money_costs_rate_set *rate = &from->book->rate[index].said;
    if (rate->line != from->line || !costs_rate_stands(from->book, rate)) return;
    costs_words_text(text, "rate: ");
    put_about(text, from, rate->since_day, rate->series);
    costs_words_rate_fact(text, from->book->line[from->line - 1].how, rate);
    costs_words_text(text, "\n");
}

static void put_usual_row(core_buf_t *text, const costs_words_from *from, uint32_t index) {
    const money_costs_usual_set *usual = &from->book->usual[index];
    if (usual->line != from->line || !costs_usual_stands(from->book, usual)) return;
    costs_words_text(text, "usual crew: ");
    put_about(text, from, usual->since_day, usual->series);
    costs_words_usual_fact(text, usual);
    costs_words_text(text, "\n");
}

static void put_today_row(core_buf_t *text, const costs_words_from *from, uint32_t row) {
    costs_words_line one = {.from = from, .line = from->line, .series = costs_words_every};
    size_t before = core_buf_len(text);
    if (from->book->line[from->line - 1].result == MONEY_COSTS_IS_ONCE) return;
    if (row == 0) put_rates(text, &one, " none today");
    else if (row == 1) put_usual(text, &one, " none today");
    else put_positions(text, &one);
    if (core_buf_len(text) != before) costs_words_text(text, "\n");
}

static uint32_t line_rows(const costs_book *book) {
    return COSTS_WORDS_TODAY_ROWS + stored(book->n_positions, COSTS_POSITIONS_CAP) + stored(book->n_rates, COSTS_RATES_CAP) +
           stored(book->n_usual, COSTS_USUAL_CAP);
}

static void put_line_row(core_buf_t *text, const costs_words_from *from, uint32_t row) {
    uint32_t positions = stored(from->book->n_positions, COSTS_POSITIONS_CAP);
    uint32_t rates = stored(from->book->n_rates, COSTS_RATES_CAP);
    if (row < COSTS_WORDS_TODAY_ROWS) {
        put_today_row(text, from, row);
        return;
    }
    row -= COSTS_WORDS_TODAY_ROWS;
    if (row < positions) put_position_row(text, from, row);
    else if (row - positions < rates) put_rate_row(text, from, row - positions);
    else put_usual_row(text, from, row - positions - rates);
}

static uint32_t overview_rows(const costs_book *book) {
    return stored(book->n_lines, COSTS_LINES_CAP) + stored(book->n_salaried, COSTS_SALARIED_CAP);
}

static void put_overview_row(core_buf_t *text, const costs_words_from *from, uint32_t row) {
    uint32_t lines = stored(from->book->n_lines, COSTS_LINES_CAP);
    if (row < lines) {
        put_line(text, from, row + 1u);
        return;
    }
    if (costs_person_stands(from->book, &from->book->salaried[row - lines])) {
        put_person(text, from, &from->book->salaried[row - lines]);
    }
}

static int32_t marked_first(int32_t today) {
    int32_t first = today > COSTS_WORDS_MARKED_DAYS - 1 ? today - (COSTS_WORDS_MARKED_DAYS - 1) : 0;
    return first > MONEY_COSTS_DAYS_FIRST ? first : MONEY_COSTS_DAYS_FIRST;
}

static bool has_marked_day(const costs_words_from *from) {
    for (int32_t day = marked_first(from->day); day <= from->day; day++) {
        if (costs_day_said(from->book, day) != 0) return true;
    }
    return false;
}

static bool put_marked_kind(core_buf_t *text, const costs_words_from *from, uint8_t wanted, const char *label) {
    bool any = false;
    for (int32_t day = marked_first(from->day); day <= from->day; day++) {
        if (costs_day_said(from->book, day) != wanted) continue;
        costs_words_text(text, any ? ", " : label);
        costs_words_day(text, day);
        any = true;
    }
    return any;
}

static void put_marked_days(core_buf_t *text, const costs_words_from *from) {
    bool had_till = false;
    bool had_night = false;
    if (from->day < MONEY_COSTS_DAYS_FIRST || !has_marked_day(from)) return;
    costs_words_text(text, "Marked days: ");
    had_till = put_marked_kind(text, from, MONEY_COSTS_DAY_IS_TILL, "only the till ");
    had_night = put_marked_kind(text, from, MONEY_COSTS_DAY_IS_NIGHT, had_till ? "; night " : "night ");
    if (had_till || had_night) costs_words_text(text, ".\n");
}

static void put_head(core_buf_t *text, const costs_words_from *from) {
    costs_words_line one = {.from = from, .line = from->line, .series = costs_words_every};
    if (from->line != 0) {
        put_title(text, &one);
        costs_words_text(text, "\n");
        return;
    }
    costs_words_text(text, "Cost lines on ");
    costs_words_day(text, from->day);
    costs_words_text(text, from->book->n_lines == 0 ? ": none yet.\n" : ":\n");
    put_income(text, costs_income_vat(from->book, from->day));
    costs_words_text(text, "\nNewest change: ");
    costs_words_number(text, from->book->last_fact);
    costs_words_text(text, ".\n");
    put_marked_days(text, from);
}

static void put_more(core_buf_t *text, const costs_words_from *from, uint32_t offset) {
    costs_words_text(text, "There is more: call list_costs again with ");
    if (from->line != 0) costs_words_text(text, "the same line and ");
    costs_words_text(text, "skip_rows ");
    costs_words_number(text, offset);
    costs_words_text(text, ".\n");
}

void costs_words_list(core_buf_t *text, const costs_words_from *from) {
    uint32_t rows = from->line != 0 ? line_rows(from->book) : overview_rows(from->book);
    put_head(text, from);
    for (uint32_t row = from->offset; row < rows; row++) {
        if (core_buf_len(text) + COSTS_WORDS_ROW_ROOM > COSTS_WORDS_ANSWER_MAX) {
            put_more(text, from, row);
            return;
        }
        if (from->line != 0) put_line_row(text, from, row);
        else put_overview_row(text, from, row);
    }
}
