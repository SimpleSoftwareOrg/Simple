#include "lib/fmt/jdom/jdom.h"
#include "lib/view/argday/argday.h"
#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

enum { NIGHT_KEYS = 2, RANGE_KEYS = 4, PRODUCT_KEYS = 1, HOUR_LAST = 23 };

static const char *const night_names[NIGHT_KEYS] = {"date", "hour"};
static const char *const range_names[RANGE_KEYS] = {"from_date", "to_date", "from", "to"};
static const char *const product_names[PRODUCT_KEYS] = {"products"};

static const args_field date_field = {.name = "date", .missing = "date: required.", .wrong = "date: give a night as YYYY-MM-DD."};
static const args_field hour_field = {.name = "hour", .wrong = "hour: give a whole number from 0 to 23.", .low = 0,
                                      .high = HOUR_LAST};
static const args_field from_field = {.name = "from_date", .missing = "from_date: required.",
                                      .wrong = "from_date: give a night as YYYY-MM-DD."};
static const args_field until_field = {.name = "to_date", .missing = "to_date: required.",
                                       .wrong = "to_date: give a night as YYYY-MM-DD."};

static bool known(const mix_attend_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ", .after = "."};
    args_known(run->reader, &keys);
    return !args_failing(run->reader);
}

bool mix_attend_parse_night(mix_attend_run *run) {
    int32_t night = 0;
    if (!known(run, night_names, NIGHT_KEYS)) return false;
    if (argday_day_2000(run->reader, &date_field, &night) == ARGS_FAILED) return false;
    if (args_u64(run->reader, &hour_field, &run->query.hour) == ARGS_GIVEN) run->query.hour_given = 1;
    run->query.first = night;
    run->query.last = night;
    return !args_failing(run->reader);
}

bool mix_attend_parse_range(mix_attend_run *run) {
    args_field first;
    args_field last;
    if (!known(run, range_names, RANGE_KEYS)) return false;
    first = args_old_spelling(run->reader, &from_field, "from");
    last = args_old_spelling(run->reader, &until_field, "to");
    if (argday_day_2000(run->reader, &first, &run->query.first) == ARGS_FAILED) return false;
    if (argday_day_2000(run->reader, &last, &run->query.last) == ARGS_FAILED) return false;
    if (run->query.first > run->query.last) args_fail(run->reader, "from_date: must not be after to_date.");
    else if (run->query.last - run->query.first >= MIX_ATTEND_NIGHTS_MAX) args_fail(run->reader, "from_date and to_date: at most 62 nights.");
    return !args_failing(run->reader);
}

static bool read_product(mix_attend_run *run, const json_value_t *value, uint8_t place) {
    uint64_t number = 0;
    if (!json_get_u64(value, &number) || number == 0u || number > UINT32_MAX) {
        args_fail(run->reader, "products: each must be a whole number from 1 to 4294967295.");
        return false;
    }
    for (uint8_t other = 0; other < place; other++) {
        if (run->wanted.pos_ids[other] != number) continue;
        args_fail(run->reader, "products: give each product once.");
        return false;
    }
    run->wanted.pos_ids[place] = number & UINT32_MAX;
    return true;
}

bool mix_attend_parse_products(mix_attend_run *run) {
    const json_value_t *list = NULL;
    if (!known(run, product_names, PRODUCT_KEYS)) return false;
    list = args_value(run->reader, "products");
    if (list == NULL) args_fail(run->reader, "products: required.");
    else if (json_type(list) != JSON_ARRAY || json_len(list) > MIX_ENTRIES_MAX) {
        args_fail(run->reader, "products: give a list of at most 8 product numbers.");
    }
    if (args_failing(run->reader)) return false;
    for (uint8_t place = 0; place < json_len(list); place++) {
        if (!read_product(run, json_at(list, place), place)) return false;
        run->wanted.count++;
    }
    return true;
}
