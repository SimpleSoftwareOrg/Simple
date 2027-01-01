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

static bool model_rate_later(uint32_t line, int32_t day, int32_t last, const model_night *night) {
    uint32_t bit = 1u << (costs_weekday(day) % MONEY_COSTS_WEEKDAYS);
    for (uint32_t i = 0; i < gaps_book.n_rates; i++) {
        const money_costs_rate_set *r = &gaps_book.rate[i].said;
        if (r->line != line || r->state != MONEY_COSTS_RATE_IS_SET) continue;
        if (r->since_day <= day || r->since_day > last) continue;
        if ((r->amount_days & bit) == 0u || !costs_rate_stands(&gaps_book, r)) continue;
        if (costs_no_id(r->series)) return true;
        for (uint32_t s = 0; s < night->n_series; s++) {
            if (costs_same_id(night->series[s], r->series)) return true;
        }
    }
    return false;
}

static bool model_usual_later(uint32_t line, int32_t day, int32_t last, const model_night *night) {
    uint32_t bit = 1u << (costs_weekday(day) % MONEY_COSTS_WEEKDAYS);
    if (gaps_book.line[line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return false;
    for (uint32_t i = 0; i < gaps_book.n_usual; i++) {
        const money_costs_usual_set *u = &gaps_book.usual[i];
        if (u->line != line || u->state != MONEY_COSTS_USUAL_IS_SET || u->number == 0u) continue;
        if (u->since_day <= day || u->since_day > last) continue;
        if ((u->days & bit) == 0u || !costs_usual_stands(&gaps_book, u)) continue;
        if (costs_no_id(u->series)) return true;
        for (uint32_t s = 0; s < night->n_series; s++) {
            if (costs_same_id(night->series[s], u->series)) return true;
        }
    }
    return false;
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

static const money_costs_usual_set *model_usual_at(uint32_t line, const costs_when *when, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    const money_costs_usual_set *best = NULL;
    uint32_t bit = 1u << (when->weekday % MONEY_COSTS_WEEKDAYS);
    for (uint32_t i = 0; i < gaps_book.n_usual; i++) {
        const money_costs_usual_set *u = &gaps_book.usual[i];
        if (u->line != line || u->state != MONEY_COSTS_USUAL_IS_SET || u->number == 0u) continue;
        if (u->since_day > when->day || (u->days & bit) == 0u || !costs_same_id(u->series, series)) continue;
        if (!costs_usual_stands(&gaps_book, u)) continue;
        if (best == NULL || u->since_day > best->since_day || (u->since_day == best->since_day && u->fact > best->fact)) {
            best = u;
        }
    }
    return best;
}

static const money_costs_rate_set *model_prior_rate(uint32_t line, const costs_when *when, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    const money_costs_rate_set *best = NULL;
    uint32_t bit = 1u << (when->weekday % MONEY_COSTS_WEEKDAYS);
    for (uint32_t i = 0; i < gaps_book.n_rates; i++) {
        const money_costs_rate_set *r = &gaps_book.rate[i].said;
        if (r->line != line || r->state != MONEY_COSTS_RATE_IS_SET || r->since_day > when->day) continue;
        if ((r->amount_days & bit) == 0u || !costs_same_id(r->series, series)) continue;
        if (!costs_rate_stands(&gaps_book, r)) continue;
        if (best == NULL || r->since_day > best->since_day || (r->since_day == best->since_day && r->fact > best->fact)) {
            best = r;
        }
    }
    return best;
}

__attribute__((noinline)) static void model_suggest(uint32_t line, const model_night *nights, costs_gap *gap) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint32_t first_off = first_bit(gap->nights);
    int32_t d0 = GAPS_JAN + (int32_t)first_off;
    costs_when when = {.day = d0, .weekday = costs_weekday(d0)};
    const money_costs_usual_set *u = NULL;
    costs_rate_answer r = {.kind = COSTS_RATE_SILENT};
    int64_t prod = 0;
    int64_t cents;
    if (gaps_book.line[line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return;
    if (nights[first_off].n_series != 0) memcpy(when.series, nights[first_off].series[0], MONEY_COSTS_ID_BYTES);
    for (int32_t d = d0 + 1; d <= GAPS_LAST_JAN; d++) {
        when.day = d;
        when.weekday = costs_weekday(d);
        u = model_usual_at(line, &when, when.series);
        if (u == NULL) u = model_usual_at(line, &when, every);
        r = costs_rate_for(&gaps_book, line, &when);
        if (u != NULL && r.kind == COSTS_RATE_AMOUNT) break;
        u = NULL;
    }
    if (u == NULL) {
        const money_costs_rate_set *pr;
        r = (costs_rate_answer){.kind = COSTS_RATE_SILENT};
        when.day = d0;
        when.weekday = costs_weekday(d0);
        u = model_usual_at(line, &when, when.series);
        if (u == NULL) u = model_usual_at(line, &when, every);
        pr = model_prior_rate(line, &when, when.series);
        if (pr == NULL) pr = model_prior_rate(line, &when, every);
        if (pr != NULL) {
            r = (costs_rate_answer){.kind = COSTS_RATE_AMOUNT, .amount = pr->amounts[when.weekday], .since_day = pr->since_day};
        }
    }
    if (u == NULL || r.kind != COSTS_RATE_AMOUNT) return;
    if (__builtin_mul_overflow((int64_t)u->number, r.amount, &prod)) return;
    cents = (prod + (prod < 0 ? -2 : 2)) / 4;
    if (cents > MONEY_COSTS_CENTS_MAX || cents < -MONEY_COSTS_CENTS_MAX) return;
    gap->suggested = true;
    gap->each_number = u->number;
    gap->each_cents = cents;
    gap->since_day = r.since_day > u->since_day ? r.since_day : u->since_day;
}

static bool model_bill_missing(uint32_t line) {
    bool until = false;
    bool later = false;
    for (uint32_t i = 0; i < gaps_book.n_rates; i++) {
        const money_costs_rate_set *r = &gaps_book.rate[i].said;
        if (r->line != line || r->state != MONEY_COSTS_RATE_IS_SET || !costs_rate_stands(&gaps_book, r)) continue;
        if (r->since_day > GAPS_LAST_JAN) later = true;
        else until = true;
    }
    for (uint32_t i = 0; i < gaps_book.n_entries; i++) {
        const money_costs_entry_set *e = &gaps_book.entry[i].said;
        if (e->line != line || costs_entry_living(&gaps_book, line, e->fact) == NULL) continue;
        if (e->day > GAPS_LAST_JAN) later = true;
        else until = true;
    }
    for (uint32_t i = 0; i < gaps_book.n_bills; i++) {
        const costs_bill *b = &gaps_book.bill[i];
        if (b->said.line != line || b->withdrawn_by != 0u) continue;
        if (b->rows[0].day > GAPS_LAST_JAN) later = true;
        else until = true;
    }
    return until || (!later && gaps_book.line[line - 1].added_day <= GAPS_LAST_JAN);
}

__attribute__((noinline)) static void model_run(int32_t tonight, costs_gaps *out) {
    static model_night nights[COSTS_MONTH_NIGHTS_CAP];
    static costs_gap list[FUZZ_MAX_GAPS];
    static costs_picked picked;
    static costs_night_scratch nscratch;
    static costs_night reckoned;
    static uint32_t line_masks[COSTS_LINES_CAP];
    static bool assigned[COSTS_MONTH_NIGHTS_CAP];
    static costs_gap g;
    uint32_t n_list = 0;
    int32_t upto = tonight - 1 < GAPS_LAST_JAN ? tonight - 1 : GAPS_LAST_JAN;
    memset(out, 0, sizeof *out);
    memset(nights, 0, sizeof nights);
    memset(line_masks, 0, sizeof line_masks);
    memset(assigned, 0, sizeof assigned);
    if (tonight < GAPS_JAN) return;
    costs_pick(&gaps_book, GAPS_JAN, GAPS_LAST_JAN, &picked);
    for (int32_t d = GAPS_JAN; d <= upto; d++) {
        uint32_t off = (uint32_t)(d - GAPS_JAN);
        costs_night_input in = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales, .picked = &picked, .day = d};
        const money_sales_shared_night *sale = money_sales_shared_night_of(&gaps_sales, d);
        costs_night_reckon(&in, &nscratch, &reckoned);
        nights[off].over = nscratch.over;
        for (uint32_t e = 0; e < nscratch.n_events; e++) {
            if (!nscratch.cancelled[e]) add_model_series(&nights[off], nscratch.events[e].series);
        }
        nights[off].took_place = nscratch.n_live != 0 || (nscratch.n_events == 0 && sale != NULL && sale->source != MONEY_SOURCE_NONE);
        if (!nights[off].took_place) continue;
        for (uint32_t l = 1; l <= gaps_book.n_lines; l++) {
            if (gaps_book.line[l - 1].how == MONEY_COSTS_PER_MONTH) continue;
            if (costs_comes_once(&gaps_book, l) || costs_below_result(&gaps_book.line[l - 1]) || costs_line_ended(&gaps_book, l, d)) continue;
            if (costs_line_has_position(&gaps_book, l, d)) {
                if (model_missing_row(&reckoned, l)) nights[off].crew_mask |= 1ULL << (l - 1u);
            } else if (model_has_row(&reckoned, l)) {
                if (model_missing_row(&reckoned, l)) line_masks[l - 1] |= 1u << off;
            } else if (model_rate_later(l, d, GAPS_LAST_JAN, &nights[off]) || model_usual_later(l, d, GAPS_LAST_JAN, &nights[off])) {
                line_masks[l - 1] |= 1u << off;
            }
        }
    }
    for (int32_t d = GAPS_JAN; d <= upto; d++) {
        uint32_t off = (uint32_t)(d - GAPS_JAN);
        memset(&g, 0, sizeof g);
        if (assigned[off] || nights[off].crew_mask == 0u) continue;
        g.kind = COSTS_GAP_CREW;
        g.nights = 1u << off;
        assigned[off] = true;
        for (uint32_t j = off + 1u; j < (uint32_t)(upto - GAPS_JAN + 1); j++) {
            if (!assigned[j] && nights[j].crew_mask == nights[off].crew_mask && same_model_series(&nights[off], &nights[j])) {
                g.nights |= 1u << j;
                assigned[j] = true;
            }
        }
        for (uint32_t l = 1; l <= gaps_book.n_lines && g.n_lines < COSTS_GAP_LINES_MAX; l++) {
            if ((nights[off].crew_mask & (1ULL << (l - 1u))) != 0u) g.line[g.n_lines++] = l;
        }
        (void)snprintf(g.key, sizeof g.key, "crew-%02u", off + 1u);
        list[n_list++] = g;
    }
    for (uint32_t l = 1; l <= gaps_book.n_lines; l++) {
        memset(&g, 0, sizeof g);
        if (gaps_book.line[l - 1].how == MONEY_COSTS_PER_MONTH) {
            costs_night_input in = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales, .picked = &picked, .day = GAPS_JAN};
            costs_night_row row;
            if (costs_comes_once(&gaps_book, l) || costs_below_result(&gaps_book.line[l - 1]) || costs_line_ended(&gaps_book, l, GAPS_JAN)) continue;
            if (!costs_night_month_row(&in, l, &row)) {
                if (!model_bill_missing(l)) continue;
            } else if (row.known || row.from == COSTS_FROM_ENTRY || row.from == COSTS_FROM_BILL || row.why == COSTS_NIGHT_WHY_OVERFLOW) {
                if (tonight > GAPS_LAST_JAN && row.from == COSTS_FROM_RATE && row.estimated) {
                    costs_when when = {.day = GAPS_JAN};
                    costs_rate_answer r = costs_rate_for(&gaps_book, l, &when);
                    if (r.kind == COSTS_RATE_AMOUNT && r.estimated) {
                        g.each_cents = r.amount;
                        g.since_day = r.since_day;
                        g.suggested = true;
                    } else continue;
                } else continue;
            }
            g.kind = COSTS_GAP_BILL;
            g.n_lines = 1;
            g.line[0] = l;
            (void)snprintf(g.key, sizeof g.key, "bill-%u", l);
            list[n_list++] = g;
        } else if (line_masks[l - 1] != 0u) {
            g.kind = COSTS_GAP_LINE;
            g.nights = line_masks[l - 1];
            g.n_lines = 1;
            g.line[0] = l;
            model_suggest(l, nights, &g);
            (void)snprintf(g.key, sizeof g.key, "line-%u", l);
            list[n_list++] = g;
        }
    }
    model_sort(list, n_list);
    out->count = n_list < COSTS_GAPS_MAX ? n_list : COSTS_GAPS_MAX;
    out->left_out = n_list > COSTS_GAPS_MAX ? n_list - COSTS_GAPS_MAX : 0u;
    for (uint32_t i = 0; i < out->count; i++) out->gap[i] = list[i];
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static costs_gaps want;
    feed from = {.bytes = data, .left = size};
    int32_t tonight;
    uint8_t events;
    const costs_gaps *got;
    gaps_kit_reset();
    tonight = take_day(&from);
    events = take(&from) % FUZZ_EVENTS;
    for (uint8_t e = 1; e <= events; e++) {
        gaps_event(e, GAPS_JAN + (int32_t)(take(&from) % 31), take(&from) % 4);
        if (take(&from) % 5 == 0) gaps_cancel(e);
    }
    while (from.left != 0) {
        uint8_t op = take(&from) % 7;
        uint32_t line = gaps_book.n_lines != 0 ? (uint32_t)(take(&from) % gaps_book.n_lines) + 1u : 1u;
        if (op == 0 && gaps_book.n_lines < FUZZ_LINES) {
            (void)gaps_line((uint8_t)(take(&from) % 6 + 1), (uint8_t)(take(&from) % 4 + 1), take_day(&from));
        } else if (op == 1 && gaps_book.n_lines != 0 && gaps_book.n_rates < 16) {
            uint32_t fact = gaps_rate_from(line, take_day(&from), (int64_t)take(&from) * 100, take(&from) & 127u);
            gaps_rate_series(fact, take(&from) % 4);
            if (take(&from) % 3 == 0) gaps_rate_est(fact, (uint16_t)(take(&from) * 10u));
            if (take(&from) % 7 == 0) gaps_rate_state(fact, MONEY_COSTS_RATE_IS_ENDED);
        } else if (op == 2 && gaps_book.n_lines != 0 && gaps_book.n_usual < 16) {
            uint32_t fact = gaps_usual_from(line, take_day(&from), take(&from) % 40u, take(&from) & 127u);
            gaps_usual_series(fact, take(&from) % 4);
        } else if (op == 3 && gaps_book.n_lines != 0 && gaps_book.n_positions < 12) {
            (void)gaps_position(line, (uint8_t)(take(&from) % 4 + 1), take_day(&from));
        } else if (op == 4 && gaps_book.n_lines != 0 && gaps_book.n_entries < 20) {
            (void)gaps_entry((gaps_said){.line = line, .day = take_day(&from), .part = take(&from) % 2,
                                         .state = (uint8_t)(take(&from) % 2 + 1), .cents = (int64_t)take(&from) * 10});
        } else if (op == 5 && gaps_book.n_lines != 0 && gaps_book.n_bills < 8) {
            (void)gaps_bill((gaps_said){.line = line, .day = take_day(&from), .cents = (int64_t)take(&from) * 10});
        } else if (op == 6 && gaps_sales.n_nights < 8) {
            gaps_sale(GAPS_JAN + (int32_t)(take(&from) % 31), (int64_t)take(&from) * 100);
        }
    }
    got = gaps_run(GAPS_JAN, tonight);
    model_run(tonight, &want);
    require(memcmp(got, &want, sizeof want) == 0);
    return 0;
}
