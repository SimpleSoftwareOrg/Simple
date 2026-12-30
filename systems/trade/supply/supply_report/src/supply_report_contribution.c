#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

enum { MILLI = 1000 };

static const char too_many_text[] =
    "Failed: these nights name more than 256 stock items, or their amounts are too large to add up; ask for fewer nights.";
static const char missed_text[] = "; may not be complete: the book had no room for an event or a shift of this night";
static const char staff_unknown_text[] = ", staff not known (no shift with a person)";
static const char costs_text[] = " (may be too high: not all costs are known)";
static const char staff_text[] = " (may be too high: the staff cost may not be complete)";
static const char before_text[] = " (before staff cost)";
static const char before_costs_text[] = " (before staff cost; not all costs are known)";
static const char older_text[] = "not available (older than the 256 nights with sales that are kept)";

typedef struct supply_report_note {
    bool whole;
    bool staff_part;
    bool all_unknown;
    uint32_t unknown_nights;
} supply_report_note;

typedef struct supply_report_sums {
    int64_t income_cents;
    int64_t staff_cents;
    int64_t restock_cents;
    int64_t visitors_milli;
    uint32_t counted;
    uint32_t left_out;
    uint32_t not_whole;
    uint32_t staff_missed;
    uint32_t staff_no_pay;
    uint32_t staff_unknown;
} supply_report_sums;

static int64_t net_of(int64_t gross_cents) {
    int64_t net = 0;
    return supply_goods_mul_div(gross_cents, SUPPLY_REPORT_NET_SHARE, SUPPLY_REPORT_GROSS_SHARE, &net) ? net : 0;
}

static bool fill_night(const supply_report_run *run, int32_t day, supply_report_night *night) {
    supply_staff_pay pay = supply_staff_pay_on(run->books->staff, day);
    memset(night, 0, sizeof *night);
    if (!supply_report_take_night(run, day, night)) return false;
    night->staff_cents = pay.cents;
    night->shifts = pay.shifts;
    night->staff_no_pay = pay.no_pay;
    night->staff_missed = pay.missed;
    return true;
}

static bool staff_incomplete(const supply_report_night *night) {
    return night->staff_missed || night->staff_no_pay > 0u;
}

static bool staff_unknown(const supply_report_night *night) {
    return night->has_sales && night->shifts == 0u && !night->staff_missed;
}

static bool shown_night(const supply_report_night *night) {
    return night->older || night->has_sales || night->shifts > 0u || night->staff_missed;
}

static void put_missing_note(rows *builder, const supply_report_note *note) {
    rows_literal(builder, " (staff cost missing for ");
    rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, note->unknown_nights);
    rows_literal(builder, note->unknown_nights == 1u ? " night" : " nights");
    if (!note->whole) rows_literal(builder, "; not all costs are known");
    if (note->staff_part) rows_literal(builder, "; staff cost may not be complete");
    rows_literal(builder, ")");
}

static void put_note(rows *builder, const supply_report_note *note) {
    if (note->unknown_nights == 0u) {
        if (!note->whole) rows_literal(builder, costs_text);
        else if (note->staff_part) rows_literal(builder, staff_text);
        return;
    }
    if (note->all_unknown) {
        rows_literal(builder, note->whole ? before_text : before_costs_text);
        return;
    }
    put_missing_note(builder, note);
}

static void put_per_visitor(rows *builder, int64_t remains_cents, int64_t visitors_milli,
                            const supply_report_note *note) {
    int64_t each = 0;
    rows_literal(builder, "; ");
    supply_report_milli(builder, visitors_milli);
    rows_literal(builder, visitors_milli == MILLI ? " visitor" : " visitors");
    if (visitors_milli <= 0 || !supply_goods_mul_div(remains_cents, MILLI, visitors_milli, &each)) return;
    rows_literal(builder, ", ");
    supply_report_money(builder, each);
    rows_literal(builder, " a visitor");
    if (note != NULL) put_note(builder, note);
}

static void put_staff(rows *builder, const supply_report_night *night) {
    if (staff_unknown(night)) {
        rows_literal(builder, staff_unknown_text);
        return;
    }
    rows_literal(builder, ", staff ");
    supply_report_money(builder, night->staff_cents);
    rows_literal(builder, " (");
    rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, night->shifts);
    rows_literal(builder, night->shifts == 1u ? " shift" : " shifts");
    if (night->staff_no_pay > 0u) {
        rows_literal(builder, "; ");
        rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, night->staff_no_pay);
        rows_literal(builder, " with no pay in this book");
    }
    if (night->staff_missed) rows_literal(builder, missed_text);
    rows_literal(builder, ")");
}

static void put_restock(rows *builder, const supply_report_night *night) {
    rows_literal(builder, ", restock ");
    supply_report_money(builder, night->restock_cents);
    if (night->unpriced > 0u) {
        rows_literal(builder, " (");
        rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, night->unpriced);
        rows_literal(builder, night->unpriced == 1u ? " stock item not costed)" : " stock items not costed)");
    }
    if (night->partial) rows_literal(builder, " (stock lines incomplete)");
}

static void put_remains(rows *builder, int64_t remains_cents, const supply_report_note *note) {
    rows_literal(builder, ", contribution ");
    supply_report_money(builder, remains_cents);
    put_note(builder, note);
}

static bool whole_night(const supply_report_night *night) {
    return night->unpriced == 0u && !night->partial;
}

static void put_figures(rows *builder, const supply_report_night *night) {
    int64_t remains = net_of(night->gross_cents) - night->staff_cents - night->restock_cents;
    bool unknown = staff_unknown(night);
    supply_report_note note = {.whole = whole_night(night), .staff_part = staff_incomplete(night),
                               .all_unknown = unknown, .unknown_nights = unknown ? 1u : 0u};
    rows_literal(builder, "net income ");
    supply_report_money(builder, net_of(night->gross_cents));
    put_staff(builder, night);
    put_restock(builder, night);
    put_remains(builder, remains, &note);
    put_per_visitor(builder, remains, night->visitors_milli, unknown ? &note : NULL);
}

static void fill_one(rows *builder, const supply_report_night *night) {
    supply_report_line(builder, "- ");
    supply_report_day(builder, night->night);
    rows_literal(builder, ": ");
    if (night->older) rows_literal(builder, older_text);
    if (!night->older) put_figures(builder, night);
    rows_literal(builder, "\n");
}

static void add_night(supply_report_sums *sums, const supply_report_night *night) {
    if (night->older) {
        sums->left_out++;
        return;
    }
    sums->income_cents += net_of(night->gross_cents);
    sums->staff_cents += night->staff_cents;
    sums->restock_cents += night->restock_cents;
    sums->visitors_milli += night->visitors_milli;
    sums->counted++;
    if (!whole_night(night)) sums->not_whole++;
    if (staff_incomplete(night)) sums->staff_missed++;
    if (staff_unknown(night)) sums->staff_unknown++;
    sums->staff_no_pay += night->staff_no_pay;
}

static void put_no_pay_total(rows *builder, uint32_t no_pay) {
    if (no_pay == 0u) return;
    rows_literal(builder, "; ");
    rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, no_pay);
    rows_literal(builder, no_pay == 1u ? " shift with no pay in this book" : " shifts with no pay in this book");
}

static void put_staff_notes(rows *builder, uint32_t unknown, uint32_t missed, uint32_t no_pay) {
    if (unknown > 0u) {
        rows_literal(builder, " (not known for ");
        rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, unknown);
        rows_literal(builder, unknown == 1u ? " night" : " nights");
    }
    if (missed > 0u) {
        rows_literal(builder, unknown > 0u ? "; may not be complete for " : " (may not be complete for ");
        rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, missed);
        rows_literal(builder, missed == 1u ? " night" : " nights");
        put_no_pay_total(builder, no_pay);
    }
    rows_literal(builder, ")");
}

static void put_staff_total(rows *builder, const supply_report_sums *sums) {
    if (sums->counted > 0u && sums->staff_unknown == sums->counted) {
        rows_literal(builder, ", staff not known (no shift with a person for ");
        rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, sums->staff_unknown);
        rows_literal(builder, sums->staff_unknown == 1u ? " night)" : " nights)");
        return;
    }
    rows_literal(builder, ", staff ");
    supply_report_money(builder, sums->staff_cents);
    if (sums->staff_unknown > 0u || sums->staff_missed > 0u) {
        put_staff_notes(builder, sums->staff_unknown, sums->staff_missed, sums->staff_no_pay);
    }
}

static void put_not_whole(rows *builder, const char *head, uint32_t nights) {
    if (nights == 0u) return;
    rows_literal(builder, head);
    rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, nights);
    rows_literal(builder, nights == 1u ? " night)" : " nights)");
}

static void put_sums(rows *builder, const supply_report_sums *sums) {
    int64_t remains = sums->income_cents - sums->staff_cents - sums->restock_cents;
    bool unknown = sums->staff_unknown > 0u;
    supply_report_note note = {.whole = sums->not_whole == 0u, .staff_part = sums->staff_missed > 0u,
                               .all_unknown = unknown && sums->staff_unknown == sums->counted,
                               .unknown_nights = sums->staff_unknown};
    supply_report_line(builder, "Total of ");
    rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, sums->counted);
    rows_literal(builder, sums->counted == 1u ? " night: net income " : " nights: net income ");
    supply_report_money(builder, sums->income_cents);
    put_staff_total(builder, sums);
    rows_literal(builder, ", restock ");
    supply_report_money(builder, sums->restock_cents);
    put_not_whole(builder, " (not complete for ", sums->not_whole);
    put_remains(builder, remains, &note);
    put_per_visitor(builder, remains, sums->visitors_milli, unknown ? &note : NULL);
    rows_literal(builder, sums->left_out == 0u ? ".\n" : "; nights not available are left out.\n");
}

static void fill_contribution(rows *builder, const void *subject) {
    const supply_report_shown *shown = subject;
    const supply_report_scratch *scratch = shown->run->scratch;
    supply_report_sums sums = {0};
    supply_report_span_head(builder, shown->span, shown->span->one ? 1u : scratch->found, "Contribution");
    for (uint32_t index = 0; index < scratch->night_count && index < SUPPLY_REPORT_NIGHTS_MAX; index++) {
        if (!shown->span->one && !shown_night(&scratch->nights[index])) continue;
        fill_one(builder, &scratch->nights[index]);
        add_night(&sums, &scratch->nights[index]);
    }
    if (!shown->span->one) put_sums(builder, &sums);
}

void supply_report_contribution(const supply_report_run *run) {
    supply_report_span span;
    supply_report_shown shown = {.run = run, .span = &span};
    supply_report_scratch *scratch = run->scratch;
    if (!supply_report_span_read(run, &span, true)) {
        supply_report_say_failure(run);
        return;
    }
    for (int32_t day = span.from; day <= span.until && scratch->night_count < SUPPLY_REPORT_NIGHTS_MAX; day++) {
        if (!fill_night(run, day, &scratch->nights[scratch->night_count])) {
            supply_report_fail_text(run, too_many_text);
            return;
        }
        scratch->night_count++;
    }
    supply_report_reply(run, fill_contribution, &shown, 0);
}
