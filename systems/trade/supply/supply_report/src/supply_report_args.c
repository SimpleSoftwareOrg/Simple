#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argday/argday.h"
#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

enum { EIK_SHORT = 9, EIK_LONG = 13, KNOWN_KEYS = 5 };

static const args_field date_field = {.name = "date", .wrong = "date must be a day such as 2026-12-05"};
static const args_field from_field = {.name = "from_date", .missing = "from_date is required with to_date",
                                      .wrong = "from_date must be a day such as 2026-12-01"};
static const args_field to_field = {.name = "to_date", .missing = "to_date is required with from_date",
                                    .wrong = "to_date must be a day such as 2026-12-07"};
static const args_field supplier_field = {.name = "supplier", .missing = "supplier is required: the supplier's EIK",
                                          .wrong = "supplier must be an EIK of 9 or 13 digits"};

static void known(const supply_report_run *run, bool dated) {
    static const char *const dated_keys[KNOWN_KEYS] = {"date", "from_date", "to_date", "from", "to"};
    static const char *const supplier_keys[KNOWN_KEYS] = {"supplier", "from_date", "to_date", "from", "to"};
    args_keys keys = {.names = dated ? dated_keys : supplier_keys, .count = KNOWN_KEYS, .echo = ARGS_ECHO_MARK_CUT,
                      .before = "unknown argument: ", .after = "."};
    args_known(run->reader, &keys);
}

static void read_range(const supply_report_run *run, supply_report_span *span) {
    args_field first = args_old_spelling(run->reader, &from_field, "from");
    args_field last = args_old_spelling(run->reader, &to_field, "to");
    if (argday_day_2000(run->reader, &first, &span->from) == ARGS_FAILED) return;
    if (argday_day_2000(run->reader, &last, &span->until) == ARGS_FAILED) return;
    if (span->until < span->from) {
        args_fail(run->reader, "to_date must not be before from_date");
    } else if (span->until - span->from >= SUPPLY_REPORT_NIGHTS_MAX) {
        args_fail(run->reader, "from_date to to_date spans at most 62 nights");
    }
}

static void read_date(const supply_report_run *run, supply_report_span *span) {
    if (argday_day_2000(run->reader, &date_field, &span->from) == ARGS_FAILED) return;
    span->until = span->from;
    span->one = true;
}

static bool is_ranged(const args_reader *reader) {
    return args_value(reader, "from_date") != NULL || args_value(reader, "to_date") != NULL || args_value(reader, "from") != NULL ||
           args_value(reader, "to") != NULL;
}

bool supply_report_span_read(const supply_report_run *run, supply_report_span *span, bool dated) {
    bool has_date = args_value(run->reader, "date") != NULL;
    bool ranged = is_ranged(run->reader);
    memset(span, 0, sizeof *span);
    known(run, dated);
    if (args_failing(run->reader)) return false;
    if (has_date && ranged) {
        args_fail(run->reader, "give date, or from_date and to_date, not both");
    } else if (has_date) {
        read_date(run, span);
    } else if (ranged) {
        read_range(run, span);
    } else {
        args_fail(run->reader, dated ? "date, or from_date and to_date, is required"
                               : "from_date and to_date are required: the first and last night");
    }
    return !args_failing(run->reader);
}

static bool all_digits(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char digit = (unsigned char)text.ptr[index];
        if (digit < '0' || digit > '9') return false;
    }
    return text.len == EIK_SHORT || text.len == EIK_LONG;
}

const supply_supplier *supply_report_supplier_read(const supply_report_run *run) {
    char eik[SUPPLY_EIK_BYTES] = {0};
    core_str_t text = {0};
    const supply_supplier *found;
    if (args_string(run->reader, &supplier_field, &text) != ARGS_GIVEN) return NULL;
    if (!all_digits(text)) {
        args_fail_named(run->reader, "supplier", " must be an EIK of 9 or 13 digits.");
        return NULL;
    }
    memcpy(eik, text.ptr, text.len);
    found = supply_book_supplier(run->books->supply, eik);
    if (found == NULL) args_fail_named(run->reader, "supplier", " is not a kept supplier; see list_suppliers.");
    return found;
}
