#include <string.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argpick/argpick.h"
#include "systems/trade/mix/mix_views/src/mix_views_part.h"

enum { RECEIPT_KEYS = 4, RANGE_KEYS = 6, PLAIN_RANGE_KEYS = 5, NIGHT_KEYS = 1, REGISTERS = 3, HOUR_LAST = 23 };

static const char *const receipt_names[RECEIPT_KEYS] = {"date", "register", "hour", "offset"};
static const char *const range_names[RANGE_KEYS] = {"date", "from_date", "to_date", "from", "to", "category"};
static const char *const night_names[NIGHT_KEYS] = {"date"};
static const char *const register_words[REGISTERS] = {"door", "bar", "other"};
static const uint8_t register_codes[REGISTERS] = {MIX_REG_DOOR, MIX_REG_BAR, MIX_REG_OTHER};

static const args_keys registers = {.names = register_words, .count = REGISTERS};

static const args_field date_required = {.name = "date", .missing = "date: required.",
                                         .wrong = "date: give a night as YYYY-MM-DD."};
static const args_field date_field = {.name = "date", .wrong = "date: give a night as YYYY-MM-DD."};
static const args_field from_field = {.name = "from_date", .wrong = "from_date: give a night as YYYY-MM-DD."};
static const args_field to_field = {.name = "to_date", .wrong = "to_date: give a night as YYYY-MM-DD."};
static const args_field register_field = {.name = "register", .wrong = "register: give door, bar or other."};
static const args_field hour_field = {.name = "hour", .wrong = "hour: give a whole number from 0 to 23.", .low = 0,
                                      .high = HOUR_LAST};
static const args_field offset_field = {.name = "offset", .wrong = "offset: give a whole number from 0 to 16384.",
                                        .low = 0, .high = MIX_VIEWS_OFFSET_MAX};
static const args_field category_field = {.name = "category", .wrong = "category: give a category name."};

static bool known(const mix_views_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ", .after = "."};
    args_known(run->reader, &keys);
    return !args_failing(run->reader);
}

static void read_register(mix_views_run *run) {
    argpick_choice choice = {.words = &registers};
    if (argpick_exact_word(run->reader, &register_field, &choice) != ARGS_GIVEN) return;
    if (choice.choice < REGISTERS) run->query.reg = register_codes[choice.choice];
}

static void read_hour(mix_views_run *run) {
    if (args_u64(run->reader, &hour_field, &run->query.hour) == ARGS_GIVEN) run->query.hour_given = 1;
}

static void read_offset(mix_views_run *run) {
    run->query.offset = args_u64_or(run->reader, &offset_field, run->query.offset);
}

bool mix_views_parse_receipts(mix_views_run *run) {
    int32_t night = 0;
    if (!known(run, receipt_names, RECEIPT_KEYS)) return false;
    if (argday_day_2000(run->reader, &date_required, &night) == ARGS_FAILED) return false;
    read_register(run);
    read_hour(run);
    read_offset(run);
    run->query.first = night;
    run->query.last = night;
    return !args_failing(run->reader);
}

bool mix_views_parse_night(mix_views_run *run) {
    int32_t night = 0;
    if (!known(run, night_names, NIGHT_KEYS)) return false;
    if (argday_day_2000(run->reader, &date_required, &night) == ARGS_FAILED) return false;
    run->query.first = night;
    run->query.last = night;
    return !args_failing(run->reader);
}

static bool named(const char *name, core_str_t wanted) {
    size_t length = mix_views_length(name, MIX_SALES_NAME_BYTES);
    return length == wanted.len && length > 0u && memcmp(name, wanted.ptr, length) == 0;
}

static void read_category(mix_views_run *run) {
    core_str_t wanted = {NULL, 0};
    if (args_string(run->reader, &category_field, &wanted) != ARGS_GIVEN) return;
    for (uint32_t slot = 0; slot < run->book->category_count && slot < MIX_SALES_CATEGORIES; slot++) {
        if (named(run->book->categories[slot].name, wanted)) {
            run->query.category = slot + 1u;
            return;
        }
    }
    args_fail(run->reader, "category: no category has that name; list_sales_categories shows them.");
}

static void check_range(mix_views_run *run, args_rc date, args_rc from_rc, args_rc to_rc) {
    if (args_failing(run->reader)) return;
    if (date == ARGS_GIVEN && (from_rc == ARGS_GIVEN || to_rc == ARGS_GIVEN)) args_fail(run->reader, "give date, or from_date and to_date, not both.");
    else if (date != ARGS_GIVEN && (from_rc != ARGS_GIVEN || to_rc != ARGS_GIVEN)) args_fail(run->reader, "give date, or from_date and to_date.");
    else if (run->query.first > run->query.last) args_fail(run->reader, "from_date: must not be after to_date.");
    else if (run->query.last - run->query.first >= MIX_VIEWS_NIGHTS_MAX) args_fail(run->reader, "from_date and to_date: at most 62 nights.");
}

bool mix_views_parse_range(mix_views_run *run, bool with_category) {
    int32_t night = 0;
    args_rc date;
    args_rc from_rc;
    args_rc to_rc;
    if (!known(run, range_names, with_category ? RANGE_KEYS : PLAIN_RANGE_KEYS)) return false;
    date = argday_day_2000(run->reader, &date_field, &night);
    args_field first = args_old_spelling(run->reader, &from_field, "from");
    args_field last = args_old_spelling(run->reader, &to_field, "to");
    from_rc = argday_day_2000(run->reader, &first, &run->query.first);
    to_rc = argday_day_2000(run->reader, &last, &run->query.last);
    if (date == ARGS_GIVEN) {
        run->query.first = night;
        run->query.last = night;
    }
    if (with_category) read_category(run);
    check_range(run, date, from_rc, to_rc);
    return !args_failing(run->reader);
}
