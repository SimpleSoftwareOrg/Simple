#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_fuzz_fit.h"

enum { FUZZ_MAX_GAPS = 96 };

static model_night fuzz_nights[COSTS_MONTH_NIGHTS_CAP];
static costs_gap fuzz_list[FUZZ_MAX_GAPS];
static costs_picked fuzz_picked;
static costs_night_scratch fuzz_nscratch;
static costs_night fuzz_reckoned;
static uint32_t fuzz_line_masks[COSTS_LINES_CAP];
static bool fuzz_assigned[COSTS_MONTH_NIGHTS_CAP];
static uint32_t fuzz_n_list;

static void add_model_series(model_night *night, const uint8_t series_id[MONEY_COSTS_ID_BYTES]) {
    for (uint32_t index = 0; index < night->n_series; index++) {
        if (costs_same_id(night->series[index], series_id)) return;
    }
    if (night->n_series >= COSTS_NIGHT_EVENTS_CAP) {
        night->over = true;
        return;
    }
    memcpy(night->series[night->n_series], series_id, MONEY_COSTS_ID_BYTES);
    night->n_series++;
}

static bool night_has_series(const model_night *night, const uint8_t series_id[MONEY_COSTS_ID_BYTES]) {
    for (uint32_t other = 0; other < night->n_series; other++) {
        if (costs_same_id(night->series[other], series_id)) return true;
    }
    return false;
}

static bool same_model_series(const model_night *left, const model_night *right) {
    if (left->over || right->over || left->n_series != right->n_series) return false;
    for (uint32_t index = 0; index < left->n_series; index++) {
        if (!night_has_series(right, left->series[index])) return false;
    }
    return true;
}

static bool model_missing_row(const costs_night *night, uint32_t line) {
    for (uint32_t index = 0; index < night->n_rows; index++) {
        const costs_night_row *row = &night->row[index];
        if (row->line != line) continue;
        if (row->known || row->from == COSTS_FROM_ENTRY || row->from == COSTS_FROM_BILL) return false;
        return row->why != COSTS_NIGHT_WHY_OVERFLOW;
    }
    return false;
}

static bool model_has_row(const costs_night *night, uint32_t line) {
    for (uint32_t index = 0; index < night->n_rows; index++) {
        if (night->row[index].line == line) return true;
    }
    return false;
}

static bool model_bill_rate_seen(uint32_t line) {
    for (uint32_t index = 0; index < gaps_book.n_rates; index++) {
        const money_costs_rate_set *rate = &gaps_book.rate[index].said;
        if (rate->line == line && rate->state == MONEY_COSTS_RATE_IS_SET &&
            costs_rate_stands(&gaps_book, rate) && rate->since_day <= GAPS_LAST_JAN) return true;
    }
    return false;
}

static bool model_bill_entry_seen(uint32_t line) {
    for (uint32_t index = 0; index < gaps_book.n_entries; index++) {
        const money_costs_entry_set *entry = &gaps_book.entry[index].said;
        if (entry->line == line && costs_entry_living(&gaps_book, line, entry->fact) != NULL &&
            entry->day <= GAPS_LAST_JAN) return true;
    }
    return false;
}

static bool model_bill_record_seen(uint32_t line) {
    for (uint32_t index = 0; index < gaps_book.n_bills; index++) {
        const costs_bill *bill = &gaps_book.bill[index];
        if (bill->said.line == line && bill->withdrawn_by == 0u && bill->rows[0].day <= GAPS_LAST_JAN) {
            return true;
        }
    }
    return false;
}

static bool model_bill_missing(uint32_t line) {
    if (model_bill_rate_seen(line) || model_bill_entry_seen(line) || model_bill_record_seen(line)) return true;
    return gaps_book.line[line - 1].added_day <= GAPS_LAST_JAN;
}

static bool model_line_skip(uint32_t line, int32_t day) {
    if (gaps_book.line[line - 1].how == MONEY_COSTS_PER_MONTH) return true;
    if (costs_comes_once(&gaps_book, line) || costs_below_result(&gaps_book.line[line - 1])) return true;
    return costs_line_ended(&gaps_book, line, day);
}

static bool model_line_is_crew(uint32_t line, int32_t day, const model_night *night) {
    if (gaps_book.line[line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return false;
    if (!costs_line_has_position(&gaps_book, line, day)) return false;
    return model_day_priced(line, day, night->series, night->n_series);
}

static bool model_line_later(uint32_t line, int32_t day, const model_night *night) {
    return model_rate_later(line, day, GAPS_LAST_JAN, night) ||
           model_usual_later(line, day, GAPS_LAST_JAN, night);
}

static void model_scan_line(int32_t day, uint32_t off, uint32_t line) {
    if (model_line_skip(line, day)) return;
    if (model_line_is_crew(line, day, &fuzz_nights[off])) {
        if (model_missing_row(&fuzz_reckoned, line)) fuzz_nights[off].crew_mask |= 1ULL << (line - 1u);
    } else if (gaps_book.line[line - 1].how == MONEY_COSTS_PER_PERSON_EVENT && fuzz_nights[off].n_series == 0u) {
        return;
    } else if (model_has_row(&fuzz_reckoned, line)) {
        if (model_missing_row(&fuzz_reckoned, line)) fuzz_line_masks[line - 1] |= 1u << off;
    } else if (model_line_later(line, day, &fuzz_nights[off])) {
        fuzz_line_masks[line - 1] |= 1u << off;
    }
}

static bool model_night_took_place(const money_sales_shared_night *sale) {
    if (fuzz_nscratch.n_live != 0) return true;
    return fuzz_nscratch.n_events == 0 && sale != NULL && sale->source != MONEY_SOURCE_NONE;
}

static void model_scan_days(int32_t upto) {
    for (int32_t day = GAPS_JAN; day <= upto; day++) {
        uint32_t off = (uint32_t)(day - GAPS_JAN);
        costs_night_input input = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales,
                                   .picked = &fuzz_picked, .day = day};
        const money_sales_shared_night *sale = money_sales_shared_night_of(&gaps_sales, day);
        costs_night_reckon(&input, &fuzz_nscratch, &fuzz_reckoned);
        fuzz_nights[off].over = fuzz_nscratch.over;
        for (uint32_t event = 0; event < fuzz_nscratch.n_events; event++) {
            if (!fuzz_nscratch.cancelled[event]) add_model_series(&fuzz_nights[off], fuzz_nscratch.events[event].series);
        }
        fuzz_nights[off].took_place = model_night_took_place(sale);
        if (!fuzz_nights[off].took_place) continue;
        for (uint32_t line = 1; line <= gaps_book.n_lines; line++) model_scan_line(day, off, line);
    }
}

static uint32_t model_collect_crew(uint32_t off, uint32_t count) {
    uint32_t nights = 1u << off;
    fuzz_assigned[off] = true;
    for (uint32_t other = off + 1u; other < count; other++) {
        if (fuzz_assigned[other] || fuzz_nights[other].crew_mask != fuzz_nights[off].crew_mask) continue;
        if (!same_model_series(&fuzz_nights[off], &fuzz_nights[other])) continue;
        if (!model_same_crew_fit(fuzz_nights[off].crew_mask, GAPS_JAN + (int32_t)off, GAPS_JAN + (int32_t)other)) {
            continue;
        }
        nights |= 1u << other;
        fuzz_assigned[other] = true;
    }
    return nights;
}

static void model_add_crew(int32_t upto) {
    fuzz_gap_list out = {.items = fuzz_list, .count = fuzz_n_list};
    uint32_t count = (uint32_t)(upto - GAPS_JAN + 1);
    for (uint32_t off = 0; off < count; off++) {
        costs_gap gap = {.kind = COSTS_GAP_CREW};
        uint32_t nights;
        if (fuzz_assigned[off] || fuzz_nights[off].crew_mask == 0u) continue;
        nights = model_collect_crew(off, count);
        for (uint32_t line = 1; line <= gaps_book.n_lines && gap.n_lines < COSTS_GAP_LINES_MAX; line++) {
            if ((fuzz_nights[off].crew_mask & (1ULL << (line - 1u))) == 0u) continue;
            gap.line[gap.n_lines] = line;
            gap.n_lines++;
        }
        model_emit_crew_parts(&out, gap, nights);
    }
    fuzz_n_list = out.count;
}

static bool model_bill_skip(uint32_t line) {
    if (costs_comes_once(&gaps_book, line) || costs_below_result(&gaps_book.line[line - 1])) return true;
    return costs_line_ended(&gaps_book, line, GAPS_JAN);
}

static bool model_bill_known(const costs_night_row *row) {
    return row->known || row->from == COSTS_FROM_ENTRY || row->from == COSTS_FROM_BILL ||
           row->why == COSTS_NIGHT_WHY_OVERFLOW;
}

static bool model_bill_estimate(uint32_t line, int32_t tonight, const costs_night_row *row, costs_gap *gap) {
    costs_when when = {.day = GAPS_JAN};
    costs_rate_answer rate = costs_rate_for(&gaps_book, line, &when);
    if (tonight <= GAPS_LAST_JAN || row->from != COSTS_FROM_RATE || !row->estimated) return false;
    if (rate.kind != COSTS_RATE_AMOUNT || !rate.estimated) return false;
    gap->each_cents = rate.amount;
    gap->since_day = rate.since_day;
    gap->suggested = true;
    return true;
}

static void model_add_bill(uint32_t line, int32_t tonight) {
    costs_night_input input = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales,
                               .picked = &fuzz_picked, .day = GAPS_JAN};
    costs_night_row row;
    costs_gap gap = {.kind = COSTS_GAP_BILL, .entries = 1u, .n_lines = 1, .line = {line}};
    if (model_bill_skip(line)) return;
    if (!costs_night_month_row(&input, line, &row)) {
        if (!model_bill_missing(line)) return;
    } else if (model_bill_known(&row) && !model_bill_estimate(line, tonight, &row, &gap)) {
        return;
    }
    (void)snprintf(gap.key, sizeof gap.key, "bill-%u", line);
    fuzz_list[fuzz_n_list] = gap;
    fuzz_n_list++;
}

static void model_emit_line_group(uint32_t line, uint32_t group, bool *use_day) {
    while (group != 0u) {
        costs_gap gap = {.kind = COSTS_GAP_LINE, .n_lines = 1, .line = {line}};
        uint32_t first_offset;
        gap.nights = model_take_part(&gap, group, false, &gap.entries);
        first_offset = model_first_bit(gap.nights);
        gap.priced = model_day_priced(line, GAPS_JAN + (int32_t)first_offset,
                                      fuzz_nights[first_offset].series, fuzz_nights[first_offset].n_series);
        gaps_model_suggest(line, fuzz_nights, &gap);
        if (*use_day) (void)snprintf(gap.key, sizeof gap.key, "line-%u-%02u", line, first_offset + 1u);
        else (void)snprintf(gap.key, sizeof gap.key, "line-%u", line);
        fuzz_list[fuzz_n_list] = gap;
        fuzz_n_list++;
        *use_day = true;
        group &= ~gap.nights;
    }
}

static void model_emit_line(uint32_t line, uint32_t nights) {
    bool use_day = model_line_use_day(line, nights);
    while (nights != 0u) {
        uint32_t group = model_line_group(line, nights, model_first_bit(nights));
        model_emit_line_group(line, group, &use_day);
        nights &= ~group;
    }
}

static void model_add_lines(int32_t tonight) {
    for (uint32_t line = 1; line <= gaps_book.n_lines; line++) {
        if (gaps_book.line[line - 1].how == MONEY_COSTS_PER_MONTH) model_add_bill(line, tonight);
        else if (fuzz_line_masks[line - 1] != 0u) model_emit_line(line, fuzz_line_masks[line - 1]);
    }
}

__attribute__((noinline)) void gaps_model_run(int32_t tonight, costs_gaps *out) {
    int32_t upto = tonight - 1 < GAPS_LAST_JAN ? tonight - 1 : GAPS_LAST_JAN;
    memset(out, 0, sizeof *out);
    memset(fuzz_nights, 0, sizeof fuzz_nights);
    memset(fuzz_line_masks, 0, sizeof fuzz_line_masks);
    memset(fuzz_assigned, 0, sizeof fuzz_assigned);
    fuzz_n_list = 0;
    if (tonight < GAPS_JAN) return;
    costs_pick(&gaps_book, GAPS_JAN, GAPS_LAST_JAN, &fuzz_picked);
    model_scan_days(upto);
    model_add_crew(upto);
    model_add_lines(tonight);
    for (uint32_t index = 0; index < fuzz_n_list; index++) fuzz_list[index].vat_known = model_gap_vat_known(&fuzz_list[index]);
    model_sort_gaps(fuzz_list, fuzz_n_list);
    out->count = fuzz_n_list < COSTS_GAPS_MAX ? fuzz_n_list : COSTS_GAPS_MAX;
    out->left_out = fuzz_n_list > COSTS_GAPS_MAX ? fuzz_n_list - COSTS_GAPS_MAX : 0u;
    for (uint32_t index = 0; index < out->count; index++) out->gap[index] = fuzz_list[index];
}
