#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

enum { FUZZ_LINES = 8, FUZZ_EVENTS = 12, FUZZ_DAYS = 35, FUZZ_MAX_GAPS = 96 };

typedef struct feed {
    const uint8_t *bytes;
    size_t left;
} feed;

typedef struct model_night {
    uint64_t crew_mask;
    uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES];
    uint32_t n_series;
    bool over;
    bool took_place;
} model_night;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) abort();
}

static uint8_t take(feed *from) {
    if (from->left == 0) return 0;
    from->left--;
    return *from->bytes++;
}

static int32_t take_day(feed *from) {
    return GAPS_DEC + (int32_t)(take(from) % 65);
}

static void add_model_series(model_night *night, const uint8_t id[MONEY_COSTS_ID_BYTES]) {
    for (uint32_t index = 0; index < night->n_series; index++) {
        if (costs_same_id(night->series[index], id)) return;
    }
    if (night->n_series >= COSTS_NIGHT_EVENTS_CAP) {
        night->over = true;
        return;
    }
    memcpy(night->series[night->n_series], id, MONEY_COSTS_ID_BYTES);
    night->n_series++;
}

static bool same_model_series(const model_night *left, const model_night *right) {
    if (left->over || right->over || left->n_series != right->n_series) return false;
    for (uint32_t i = 0; i < left->n_series; i++) {
        bool found = false;
        for (uint32_t j = 0; j < right->n_series; j++) {
            if (costs_same_id(left->series[i], right->series[j])) found = true;
        }
        if (!found) return false;
    }
    return true;
}

static uint32_t count_bits(uint32_t mask) {
    uint32_t count = 0;
    for (uint32_t bit = 0; bit < COSTS_MONTH_NIGHTS_CAP; bit++) count += (mask >> bit) & 1u;
    return count;
}

static uint32_t first_bit(uint32_t mask) {
    for (uint32_t bit = 0; bit < COSTS_MONTH_NIGHTS_CAP; bit++) {
        if ((mask & (1u << bit)) != 0u) return bit;
    }
    return 0;
}

static bool model_before(const costs_gap *a, const costs_gap *b) {
    uint32_t ca = count_bits(a->nights);
    uint32_t cb = count_bits(b->nights);
    if (ca != cb) return ca > cb;
    if (a->kind != b->kind) return a->kind < b->kind;
    if (a->kind == COSTS_GAP_CREW) return first_bit(a->nights) < first_bit(b->nights);
    return a->line[0] < b->line[0];
}

static void model_sort(costs_gap *list, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t j = i + 1u; j < count; j++) {
            if (model_before(&list[j], &list[i])) {
                costs_gap tmp = list[i];
                list[i] = list[j];
                list[j] = tmp;
            }
        }
    }
}

static bool model_rate_best_day(uint32_t line, int32_t d0, int32_t last, const model_night *night, bool later, int32_t *out_day) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint8_t wd = costs_weekday(d0);
    uint32_t bit = 1u << (wd % MONEY_COSTS_WEEKDAYS);
    uint32_t n_ser = night->n_series != 0u ? night->n_series : 1u;
    bool found = false;
    for (uint32_t i = 0; i < gaps_book.n_rates; i++) {
        const money_costs_rate_set *r = &gaps_book.rate[i].said;
        if (r->line != line || r->state != MONEY_COSTS_RATE_IS_SET || (r->amount_days & bit) == 0u) continue;
        if (later && (r->since_day <= d0 || r->since_day > last || (found && r->since_day >= *out_day))) continue;
        if (!later && (r->since_day >= d0 || (found && r->since_day <= *out_day))) continue;
        for (uint32_t s = 0; s < n_ser; s++) {
            const uint8_t *ser = night->n_series != 0u ? night->series[s] : every;
            costs_when when = {.day = r->since_day, .weekday = wd};
            costs_rate_answer ans;
            if (!costs_no_id(r->series) && !costs_same_id(r->series, ser)) continue;
            memcpy(when.series, ser, MONEY_COSTS_ID_BYTES);
            ans = costs_rate_for(&gaps_book, line, &when);
            if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == r->since_day) { *out_day = r->since_day; found = true; break; }
        }
    }
    return found;
}

static bool model_rate_later(uint32_t line, int32_t day, int32_t last, const model_night *night) {
    int32_t unused = 0;
    return model_rate_best_day(line, day, last, night, true, &unused);
}

static bool model_usual_on_day(uint32_t line, int32_t day, uint8_t wd, const uint8_t ser[MONEY_COSTS_ID_BYTES],
                               const money_costs_usual_set **out) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint32_t bit = 1u << (wd % MONEY_COSTS_WEEKDAYS);
    for (uint32_t pass = 0; pass < 2u; pass++) {
        const uint8_t *want = pass == 0u ? ser : every;
        const money_costs_usual_set *best = NULL;
        for (uint32_t i = 0; i < gaps_book.n_usual; i++) {
            const money_costs_usual_set *u = &gaps_book.usual[i];
            if (u->line != line || u->state != MONEY_COSTS_USUAL_IS_SET) continue;
            if (u->since_day > day || (u->days & bit) == 0u || !costs_same_id(u->series, want)) continue;
            if (!costs_usual_stands(&gaps_book, u)) continue;
            if (best == NULL || u->since_day > best->since_day || (u->since_day == best->since_day && u->fact > best->fact)) {
                best = u;
            }
        }
        if (best != NULL) {
            *out = best;
            return true;
        }
    }
    *out = NULL;
    return false;
}

static bool model_usual_best_day(uint32_t line, int32_t d0, int32_t last, const model_night *night, bool later, int32_t *best_day) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint8_t wd = costs_weekday(d0);
    uint32_t bit = 1u << (wd % MONEY_COSTS_WEEKDAYS);
    uint32_t n_ser = night->n_series != 0u ? night->n_series : 1u;
    bool found = false;
    if (gaps_book.line[line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return false;
    for (uint32_t i = 0; i < gaps_book.n_usual; i++) {
        const money_costs_usual_set *u = &gaps_book.usual[i];
        if (u->line != line || u->state != MONEY_COSTS_USUAL_IS_SET || u->number == 0u || (u->days & bit) == 0u) continue;
        if (later && (u->since_day <= d0 || u->since_day > last || (found && u->since_day >= *best_day))) continue;
        if (!later && (u->since_day >= d0 || (found && u->since_day <= *best_day))) continue;
        for (uint32_t s = 0; s < n_ser; s++) {
            const uint8_t *ser = night->n_series != 0u ? night->series[s] : every;
            const money_costs_usual_set *top = NULL;
            if (!costs_no_id(u->series) && !costs_same_id(u->series, ser)) continue;
            if (model_usual_on_day(line, u->since_day, wd, ser, &top) && top->number > 0u && top->since_day == u->since_day) {
                *best_day = u->since_day;
                found = true;
                break;
            }
        }
    }
    return found;
}

static bool model_usual_later(uint32_t line, int32_t day, int32_t last, const model_night *night) {
    int32_t unused = 0;
    return model_usual_best_day(line, day, last, night, true, &unused);
}

static bool model_missing_row(const costs_night *night, uint32_t line) {
    for (uint32_t i = 0; i < night->n_rows; i++) {
        const costs_night_row *row = &night->row[i];
        if (row->line != line) continue;
        if (row->known || row->from == COSTS_FROM_ENTRY || row->from == COSTS_FROM_BILL) return false;
        return row->why != COSTS_NIGHT_WHY_OVERFLOW;
    }
    return false;
}

static bool model_has_row(const costs_night *night, uint32_t line) {
    for (uint32_t i = 0; i < night->n_rows; i++) {
        if (night->row[i].line == line) return true;
    }
    return false;
}

static uint8_t model_paid_of(uint32_t fact) {
    for (uint32_t i = 0; i < gaps_book.n_rates; i++) {
        if (gaps_book.rate[i].said.fact == fact) return gaps_book.rate[i].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

static bool model_rate_on(uint32_t line, int32_t day, uint8_t wd, const model_night *night, bool stand,
                          costs_rate_answer *out) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint32_t n_ser = night->n_series != 0u ? night->n_series : 1u;
    bool any = false, amt = false, has = false, bad = false;
    uint8_t paid = 0;
    for (uint32_t s = 0; s < n_ser; s++) {
        costs_when when = {.day = day, .weekday = wd};
        costs_rate_answer ans;
        bool is_amt;
        memcpy(when.series, night->n_series != 0u ? night->series[s] : every, MONEY_COSTS_ID_BYTES);
        ans = costs_rate_for(&gaps_book, line, &when);
        is_amt = ans.kind == COSTS_RATE_AMOUNT;
        if (!stand && (!is_amt || ans.since_day != day)) continue;
        if (stand && any && amt != is_amt) bad = true;
        else if (is_amt && has && (ans.amount != out->amount || ans.vat != out->vat || model_paid_of(ans.fact) != paid)) bad = true;
        if (is_amt && !has) { *out = ans; paid = model_paid_of(ans.fact); has = true; }
        if (!any) amt = is_amt;
        any = true;
    }
    return has && !bad;
}

static bool model_rate_fit(uint32_t line, int32_t d0, const model_night *night, costs_rate_answer *out) {
    uint8_t wd = costs_weekday(d0);
    int32_t day = d0;
    if (model_rate_on(line, d0, wd, night, true, out)) return true;
    {
        static const uint8_t every[MONEY_COSTS_ID_BYTES];
        uint32_t n_ser = night->n_series != 0u ? night->n_series : 1u;
        for (uint32_t s = 0; s < n_ser; s++) {
            costs_when when = {.day = d0, .weekday = wd};
            memcpy(when.series, night->n_series != 0u ? night->series[s] : every, MONEY_COSTS_ID_BYTES);
            if (costs_rate_for(&gaps_book, line, &when).kind == COSTS_RATE_AMOUNT) return false;
        }
    }
    if (!model_rate_best_day(line, d0, GAPS_LAST_JAN, night, true, &day) &&
        !model_rate_best_day(line, d0, GAPS_LAST_JAN, night, false, &day)) return false;
    return model_rate_on(line, day, wd, night, false, out);
}

static bool model_usual_fit(uint32_t line, int32_t d0, const model_night *night, const money_costs_usual_set **out) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint8_t wd = costs_weekday(d0);
    uint32_t n_ser = night->n_series != 0u ? night->n_series : 1u;
    bool any_said = false;
    int32_t day = d0;
    *out = NULL;
    for (uint32_t s = 0; s < n_ser; s++) {
        const money_costs_usual_set *top = NULL;
        if (!model_usual_on_day(line, d0, wd, night->n_series != 0u ? night->series[s] : every, &top)) continue;
        any_said = true;
        if (top->number != 0u && (*out == NULL || top->number > (*out)->number ||
            (top->number == (*out)->number && (top->since_day > (*out)->since_day ||
            (top->since_day == (*out)->since_day && top->fact > (*out)->fact))))) *out = top;
    }
    if (*out != NULL) return true;
    if (!model_usual_best_day(line, d0, GAPS_LAST_JAN, night, true, &day) &&
        (any_said || !model_usual_best_day(line, d0, GAPS_LAST_JAN, night, false, &day))) return false;
    for (uint32_t s = 0; s < n_ser; s++) {
        const money_costs_usual_set *top = NULL;
        if (!model_usual_on_day(line, day, wd, night->n_series != 0u ? night->series[s] : every, &top)) continue;
        if (top->number != 0u && top->since_day == day && (*out == NULL || top->number > (*out)->number ||
            (top->number == (*out)->number && top->fact > (*out)->fact))) *out = top;
    }
    return *out != NULL;
}

__attribute__((noinline)) static void model_suggest(uint32_t line, const model_night *nights, costs_gap *gap) {
    uint32_t first_off = first_bit(gap->nights);
    int32_t d0 = GAPS_JAN + (int32_t)first_off;
    const money_costs_usual_set *u = NULL;
    costs_rate_answer r = {.kind = COSTS_RATE_SILENT};
    int64_t prod = 0;
    int64_t cents;
    if (gaps_book.line[line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return;
    if (!model_rate_fit(line, d0, &nights[first_off], &r)) return;
    if (!model_usual_fit(line, d0, &nights[first_off], &u)) return;
    if (__builtin_mul_overflow((int64_t)u->number, r.amount, &prod)) return;
    cents = (prod + (prod < 0 ? -2 : 2)) / 4;
    if (cents > MONEY_COSTS_CENTS_MAX || cents < -MONEY_COSTS_CENTS_MAX) return;
    gap->suggested = true;
    gap->each_number = u->number;
    gap->each_cents = cents;
    gap->since_day = r.since_day > u->since_day ? r.since_day : u->since_day;
}

static void note_bill_side(int32_t day, bool *until, bool *later) {
    if (day > GAPS_LAST_JAN) *later = true;
    else *until = true;
}

static bool model_bill_missing(uint32_t line) {
    bool until = false;
    bool later = false;
    for (uint32_t i = 0; i < gaps_book.n_rates; i++) {
        const money_costs_rate_set *r = &gaps_book.rate[i].said;
        if (r->line == line && r->state == MONEY_COSTS_RATE_IS_SET && costs_rate_stands(&gaps_book, r))
            note_bill_side(r->since_day, &until, &later);
    }
    for (uint32_t i = 0; i < gaps_book.n_entries; i++) {
        const money_costs_entry_set *e = &gaps_book.entry[i].said;
        if (e->line == line && costs_entry_living(&gaps_book, line, e->fact) != NULL)
            note_bill_side(e->day, &until, &later);
    }
    for (uint32_t i = 0; i < gaps_book.n_bills; i++) {
        const costs_bill *b = &gaps_book.bill[i];
        if (b->said.line == line && b->withdrawn_by == 0u) note_bill_side(b->rows[0].day, &until, &later);
    }
    return until || (!later && gaps_book.line[line - 1].added_day <= GAPS_LAST_JAN);
}

static model_night fuzz_nights[COSTS_MONTH_NIGHTS_CAP];
static costs_gap fuzz_list[FUZZ_MAX_GAPS];
static costs_picked fuzz_picked;
static costs_night_scratch fuzz_nscratch;
static costs_night fuzz_reckoned;
static uint32_t fuzz_line_masks[COSTS_LINES_CAP];
static bool fuzz_assigned[COSTS_MONTH_NIGHTS_CAP];
static uint32_t fuzz_n_list;

static void model_scan_line(int32_t d, uint32_t off, uint32_t l) {
    if (gaps_book.line[l - 1].how == MONEY_COSTS_PER_MONTH) return;
    if (costs_comes_once(&gaps_book, l) || costs_below_result(&gaps_book.line[l - 1]) || costs_line_ended(&gaps_book, l, d)) return;
    if (costs_line_has_position(&gaps_book, l, d)) {
        if (model_missing_row(&fuzz_reckoned, l)) fuzz_nights[off].crew_mask |= 1ULL << (l - 1u);
    } else if (gaps_book.line[l - 1].how == MONEY_COSTS_PER_PERSON_EVENT && fuzz_nights[off].n_series == 0u) {
        return;
    } else if (model_has_row(&fuzz_reckoned, l)) {
        if (model_missing_row(&fuzz_reckoned, l)) fuzz_line_masks[l - 1] |= 1u << off;
    } else if (model_rate_later(l, d, GAPS_LAST_JAN, &fuzz_nights[off]) ||
               model_usual_later(l, d, GAPS_LAST_JAN, &fuzz_nights[off])) {
        fuzz_line_masks[l - 1] |= 1u << off;
    }
}

static void model_scan_days(int32_t upto) {
    for (int32_t d = GAPS_JAN; d <= upto; d++) {
        uint32_t off = (uint32_t)(d - GAPS_JAN);
        costs_night_input in = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales, .picked = &fuzz_picked, .day = d};
        const money_sales_shared_night *sale = money_sales_shared_night_of(&gaps_sales, d);
        costs_night_reckon(&in, &fuzz_nscratch, &fuzz_reckoned);
        fuzz_nights[off].over = fuzz_nscratch.over;
        for (uint32_t e = 0; e < fuzz_nscratch.n_events; e++) {
            if (!fuzz_nscratch.cancelled[e]) add_model_series(&fuzz_nights[off], fuzz_nscratch.events[e].series);
        }
        fuzz_nights[off].took_place =
            fuzz_nscratch.n_live != 0 || (fuzz_nscratch.n_events == 0 && sale != NULL && sale->source != MONEY_SOURCE_NONE);
        if (!fuzz_nights[off].took_place) continue;
        for (uint32_t l = 1; l <= gaps_book.n_lines; l++) model_scan_line(d, off, l);
    }
}

static void model_add_crew(int32_t upto) {
    for (uint32_t off = 0; off < (uint32_t)(upto - GAPS_JAN + 1); off++) {
        costs_gap g = {0};
        if (fuzz_assigned[off] || fuzz_nights[off].crew_mask == 0u) continue;
        g.kind = COSTS_GAP_CREW;
        g.nights = 1u << off;
        fuzz_assigned[off] = true;
        for (uint32_t j = off + 1u; j < (uint32_t)(upto - GAPS_JAN + 1); j++) {
            if (fuzz_assigned[j] || fuzz_nights[j].crew_mask != fuzz_nights[off].crew_mask) continue;
            if (!same_model_series(&fuzz_nights[off], &fuzz_nights[j])) continue;
            g.nights |= 1u << j;
            fuzz_assigned[j] = true;
        }
        for (uint32_t l = 1; l <= gaps_book.n_lines && g.n_lines < COSTS_GAP_LINES_MAX; l++) {
            if ((fuzz_nights[off].crew_mask & (1ULL << (l - 1u))) != 0u) g.line[g.n_lines++] = l;
        }
        (void)snprintf(g.key, sizeof g.key, "crew-%02u", off + 1u);
        fuzz_list[fuzz_n_list++] = g;
    }
}

static void model_add_bill(uint32_t l, int32_t tonight) {
    costs_night_input in = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales, .picked = &fuzz_picked, .day = GAPS_JAN};
    costs_night_row row;
    costs_gap g = {.kind = COSTS_GAP_BILL, .n_lines = 1, .line = {l}};
    if (costs_comes_once(&gaps_book, l) || costs_below_result(&gaps_book.line[l - 1]) || costs_line_ended(&gaps_book, l, GAPS_JAN)) return;
    if (!costs_night_month_row(&in, l, &row)) {
        if (!model_bill_missing(l)) return;
    } else if (row.known || row.from == COSTS_FROM_ENTRY || row.from == COSTS_FROM_BILL || row.why == COSTS_NIGHT_WHY_OVERFLOW) {
        costs_when when = {.day = GAPS_JAN};
        costs_rate_answer r = costs_rate_for(&gaps_book, l, &when);
        if (tonight <= GAPS_LAST_JAN || row.from != COSTS_FROM_RATE || !row.estimated) return;
        if (r.kind != COSTS_RATE_AMOUNT || !r.estimated) return;
        g.each_cents = r.amount;
        g.since_day = r.since_day;
        g.suggested = true;
    }
    (void)snprintf(g.key, sizeof g.key, "bill-%u", l);
    fuzz_list[fuzz_n_list++] = g;
}

static void model_add_lines(int32_t tonight) {
    for (uint32_t l = 1; l <= gaps_book.n_lines; l++) {
        if (gaps_book.line[l - 1].how == MONEY_COSTS_PER_MONTH) {
            model_add_bill(l, tonight);
        } else if (fuzz_line_masks[l - 1] != 0u) {
            costs_gap g = {.kind = COSTS_GAP_LINE, .nights = fuzz_line_masks[l - 1], .n_lines = 1, .line = {l}};
            model_suggest(l, fuzz_nights, &g);
            (void)snprintf(g.key, sizeof g.key, "line-%u", l);
            fuzz_list[fuzz_n_list++] = g;
        }
    }
}

__attribute__((noinline)) static void model_run(int32_t tonight, costs_gaps *out) {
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
    model_sort(fuzz_list, fuzz_n_list);
    out->count = fuzz_n_list < COSTS_GAPS_MAX ? fuzz_n_list : COSTS_GAPS_MAX;
    out->left_out = fuzz_n_list > COSTS_GAPS_MAX ? fuzz_n_list - COSTS_GAPS_MAX : 0u;
    for (uint32_t i = 0; i < out->count; i++) out->gap[i] = fuzz_list[i];
}

static void fuzz_op_rule(feed *from, uint8_t op, uint32_t line) {
    if (op == 0 && gaps_book.n_lines < FUZZ_LINES) {
        (void)gaps_line((uint8_t)(take(from) % 6 + 1), (uint8_t)(take(from) % 4 + 1), take_day(from));
    } else if (op == 1 && gaps_book.n_lines != 0 && gaps_book.n_rates < 16) {
        uint8_t flags = take(from);
        uint8_t days = take(from) & 127u;
        uint32_t fact = gaps_rate_from(line, take_day(from), (int64_t)take(from) * 100, (flags & 1u) != 0u ? 0u : days);
        money_costs_rate_set *said = &gaps_book.rate[gaps_book.n_rates - 1u].said;
        if ((flags & 1u) != 0u) said->none_days = days;
        said->paid = flags % 3u;
        said->vat = (uint16_t)((flags % 4u) * 500u);
        gaps_rate_series(fact, take(from) % 4);
        if (take(from) % 3 == 0) gaps_rate_est(fact, (uint16_t)(take(from) * 10u));
        if (take(from) % 7 == 0) gaps_rate_state(fact, MONEY_COSTS_RATE_IS_ENDED);
    } else if (op == 2 && gaps_book.n_lines != 0 && gaps_book.n_usual < 16) {
        uint8_t num = take(from) % 6u == 0u ? 0u : take(from) % 40u;
        gaps_usual_series(gaps_usual_from(line, take_day(from), num, take(from) & 127u), take(from) % 4);
    }
}

static void fuzz_op(feed *from, uint8_t op, uint32_t line) {
    if (op < 3) {
        fuzz_op_rule(from, op, line);
    } else if (op == 3 && gaps_book.n_lines != 0 && gaps_book.n_positions < 12) {
        (void)gaps_position(line, (uint8_t)(take(from) % 4 + 1), take_day(from));
    } else if (op == 4 && gaps_book.n_lines != 0 && gaps_book.n_entries < 20) {
        (void)gaps_entry((gaps_said){.line = line, .day = take_day(from), .part = take(from) % 2,
                                     .state = (uint8_t)(take(from) % 2 + 1), .cents = (int64_t)take(from) * 10});
    } else if (op == 5 && gaps_book.n_lines != 0 && gaps_book.n_bills < 8) {
        (void)gaps_bill((gaps_said){.line = line, .day = take_day(from), .cents = (int64_t)take(from) * 10});
    } else if (op == 6 && gaps_sales.n_nights < 8) {
        gaps_sale(GAPS_JAN + (int32_t)(take(from) % 31), (int64_t)take(from) * 100);
    }
}

static int32_t seed_fuzz(feed *from) {
    int32_t tonight = take_day(from);
    uint8_t events = take(from) % FUZZ_EVENTS;
    for (uint8_t e = 1; e <= events; e++) {
        gaps_event(e, GAPS_JAN + (int32_t)(take(from) % 31), take(from) % 4);
        if (take(from) % 5 == 0) gaps_cancel(e);
    }
    return tonight;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static costs_gaps want;
    feed from = {.bytes = data, .left = size};
    int32_t tonight;
    gaps_kit_reset();
    tonight = seed_fuzz(&from);
    while (from.left != 0) {
        uint8_t op = take(&from) % 7;
        uint32_t line = gaps_book.n_lines != 0 ? (uint32_t)(take(&from) % gaps_book.n_lines) + 1u : 1u;
        fuzz_op(&from, op, line);
    }
    model_run(tonight, &want);
    require(memcmp(gaps_run(GAPS_JAN, tonight), &want, sizeof want) == 0);
    return 0;
}
