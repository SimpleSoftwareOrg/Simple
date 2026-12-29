#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static const args_field ask_cash_from_field = {
    .name = "from_date", .missing = NULL,
    .wrong = "from_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field ask_cash_to_field = {
    .name = "to_date", .missing = NULL,
    .wrong = "to_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field ask_cash_from_needed = {
    .name = "from_date", .missing = "from_date: required.",
    .wrong = "from_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field ask_cash_to_needed = {
    .name = "to_date", .missing = "to_date: required.",
    .wrong = "to_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

bool ask_cash_keys(const ask_cash_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_KEEP_CONTROL, .before = "unknown argument: ",
                      .after = "."};
    args_known(run->reader, &keys);
    return !args_failing(run->reader);
}

static args_rc ask_cash_number(const ask_cash_run *run, const args_field *field, uint32_t *number) {
    uint64_t value = 0;
    args_rc got = args_u64(run->reader, field, &value);
    if (got != ARGS_GIVEN || core_narrow_u32(value, number)) return got;
    args_fail(run->reader, field->wrong);
    return ARGS_FAILED;
}

args_rc ask_cash_cents(const ask_cash_run *run, const args_field *field, int32_t *cents) {
    int64_t value = 0;
    args_rc got = argnum_euro_7(run->reader, field, &value);
    if (got != ARGS_GIVEN || core_narrow_i32(value, cents)) return got;
    args_fail(run->reader, field->wrong);
    return ARGS_FAILED;
}

bool ask_cash_offset(const ask_cash_run *run, const args_field *field, uint32_t *offset) {
    return ask_cash_number(run, field, offset) != ARGS_FAILED;
}

static bool ask_cash_range_fits(const ask_cash_run *run, int32_t from_night, int32_t to_night) {
    char storage[ASK_CASH_LINE_BYTES];
    core_buf_t line;
    int64_t nights = (int64_t)to_night - from_night + 1;
    if (to_night < from_night) {
        args_fail(run->reader, "to_date: must not be before from_date.");
        return false;
    }
    if (nights <= ASK_CASH_RANGE_NIGHTS) return true;
    CORE_BUF_START(&line, storage);
    ask_cash_put(&line, "from_date, to_date: the range holds ");
    core_buf_put_u64(&line, (uint64_t)nights);
    ask_cash_put(&line, " nights; at most 366.");
    ask_cash_fail_line(run, &line);
    return false;
}

bool ask_cash_range(const ask_cash_run *run, int32_t span, money_answered_cash_books *answered) {
    int32_t from_night = 0;
    int32_t to_night = 0;
    args_rc from_got = argday_day_2000(run->reader, &ask_cash_from_field, &from_night);
    args_rc to_got = argday_day_2000(run->reader, &ask_cash_to_field, &to_night);
    if (from_got == ARGS_FAILED || to_got == ARGS_FAILED) return false;
    if (to_got == ARGS_ABSENT) to_night = ask_cash_listing_night(run->tonight);
    if (from_got == ARGS_ABSENT) from_night = ask_cash_listing_night(to_night - span);
    answered->first_night = from_night;
    answered->last_night = to_night;
    return ask_cash_range_fits(run, from_night, to_night);
}

bool ask_cash_range_required(const ask_cash_run *run, money_answered_cash_books *answered) {
    if (argday_day_2000(run->reader, &ask_cash_from_needed, &answered->first_night) != ARGS_GIVEN) return false;
    if (argday_day_2000(run->reader, &ask_cash_to_needed, &answered->last_night) != ARGS_GIVEN) return false;
    return ask_cash_range_fits(run, answered->first_night, answered->last_night);
}

args_rc ask_cash_entry_id(const ask_cash_run *run, const args_field *field, uint32_t *entry) {
    char storage[ASK_CASH_LINE_BYTES];
    core_buf_t line;
    args_rc got = ask_cash_number(run, field, entry);
    if (got != ARGS_GIVEN) return got;
    if (money_ledger_shared_entry(run->ledger, *entry) != NULL) return ARGS_GIVEN;
    CORE_BUF_START(&line, storage);
    ask_cash_put(&line, field->name);
    ask_cash_put(&line, ": no entry ");
    core_buf_put_u64(&line, *entry);
    ask_cash_put(&line, " in the cash ledger.");
    ask_cash_fail_line(run, &line);
    return ARGS_FAILED;
}

args_rc ask_cash_write_date(const ask_cash_run *run, const char *missing, int32_t *night) {
    args_field field = {.name = "date", .missing = missing, .wrong = run->late, .bad = NULL, .low = 0, .high = 0};
    return argday_day_2000(run->reader, &field, night);
}

bool ask_cash_write_night_ok(const ask_cash_run *run, int32_t night) {
    if (night >= MONEY_NIGHT_MIN && night <= MONEY_NIGHT_MAX && night <= run->tonight) return true;
    args_fail(run->reader, run->late);
    return false;
}

bool ask_cash_flag(const ask_cash_run *run, const args_field *field, bool *value) {
    return args_bool(run->reader, field, value) != ARGS_FAILED;
}
