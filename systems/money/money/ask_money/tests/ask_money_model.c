#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/money/money/ask_money/tests/ask_money_model.h"

typedef struct model_result {
    money_answered_money answered;
    money_forecast_put put;
    money_sales_night_income income;
    char text[MODEL_TEXT_CAP];
    bool failed;
} model_result;

typedef struct model_time {
    int64_t start_utc;
    int32_t night;
} model_time;

static const model_time time_nights[MODEL_TIMES] = {
    {INT64_MIN, INT32_MIN}, {-1, INT32_MIN},          {0, INT32_MIN},          {946720799, INT32_MIN},
    {946720800, 10957},     {1796403600, 20791},      {1796490000, 20792},     {1783673940, 20643},
    {1783674000, 20644},    {4102480799, 47481},      {4102480800, INT32_MIN}, {INT64_MAX, INT32_MIN},
};

const int64_t model_times[MODEL_TIMES] = {INT64_MIN, -1,         0,          946720799,  946720800,  1796403600,
                                          1796490000, 1783673940, 1783674000, 4102480799, 4102480800, INT64_MAX};

static const char night_rest[] = ": give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
static const char euro_rest[] = ": give euro as a number from 0 to 1000000 with at most two decimals.";

static void fail(model_result *result, const char *text) {
    if (result->failed) return;
    result->failed = true;
    snprintf(result->text, sizeof result->text, "%s", text);
}

static void fail_named(model_result *result, const char *name, const char *rest) {
    if (result->failed) return;
    result->failed = true;
    snprintf(result->text, sizeof result->text, "%s%s", name, rest);
}

static void fail_range(model_result *result, int64_t nights) {
    if (result->failed) return;
    result->failed = true;
    snprintf(result->text, sizeof result->text, "from_date, to_date: the range holds %lld nights; at most 62.",
             (long long)nights);
}

int32_t model_night_of(int64_t start_utc) {
    for (size_t index = 0; index < MODEL_TIMES; index++) {
        if (time_nights[index].start_utc == start_utc) return time_nights[index].night;
    }
    abort();
}

void model_event_id(uint8_t identity[16], uint32_t number) {
    memset(identity, 0, 16);
    identity[0] = 0x0d;
    identity[6] = 0x40;
    identity[8] = 0x80;
    identity[15] = testfit_u8(number);
}

static int hex_digit(char symbol) {
    if (symbol >= '0' && symbol <= '9') return symbol - '0';
    if (symbol >= 'a' && symbol <= 'f') return symbol - 'a' + 10;
    if (symbol >= 'A' && symbol <= 'F') return symbol - 'A' + 10;
    return -1;
}

static void uuid_of_json(const char *json, uint8_t identity[16]) {
    size_t place = 1;
    for (size_t index = 0; index < 16u; index++) {
        if (place == 9u || place == 14u || place == 19u || place == 24u) place++;
        identity[index] = testfit_signed_u8(hex_digit(json[place]) * 16 + hex_digit(json[place + 1u]));
        place += 2u;
    }
}

static const money_venue_event *event_of(const money_venue_venue *venue, const uint8_t identity[16]) {
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *entry = &venue->calendar.events[index];
        if (entry->used != 0u && memcmp(entry->core.event_id, identity, 16) == 0) return entry;
    }
    return NULL;
}

static void event_night(const model_call *call, const money_venue_venue *venue, model_result *result) {
    uint8_t identity[16];
    const money_venue_event *entry = NULL;
    int32_t night = 0;
    if (call->event->shape == MODEL_WRONG) {
        fail(result, "event_id: not a UUID.");
        return;
    }
    uuid_of_json(call->event->json, identity);
    entry = event_of(venue, identity);
    if (entry == NULL || entry->core.brand == 0u) {
        fail(result, "event_id: no event with this id in the calendar.");
        return;
    }
    night = model_night_of(entry->core.start_utc);
    if (night == MODEL_NO_NIGHT) fail(result, "event_id: the event's night is not between 2000-01-01 and 2099-12-31.");
    result->answered.night = night;
}

static void get(const model_call *call, const money_venue_venue *venue, model_result *result) {
    bool dated = call->date->shape != MODEL_ABSENT;
    bool by_event = call->event->shape != MODEL_ABSENT;
    if (dated == by_event) {
        fail(result, "give either date or event_id.");
    } else if (by_event) {
        event_night(call, venue, result);
    } else if (call->date->shape == MODEL_WRONG) {
        fail_named(result, "date", night_rest);
    }
    if (dated && !by_event) result->answered.night = testfit_signed_i32(call->date->number);
}

static void night_of(const model_pick *pick, const char *name, model_result *result) {
    if (pick->shape == MODEL_ABSENT) fail_named(result, name, ": required.");
    if (pick->shape == MODEL_WRONG) fail_named(result, name, night_rest);
}

static void list(const model_call *call, model_result *result) {
    int64_t nights = call->until->number - call->from->number + 1;
    night_of(call->from, "from_date", result);
    night_of(call->until, "to_date", result);
    if (call->until->number < call->from->number) fail(result, "to_date: must not be before from_date.");
    if (nights > 62) fail_range(result, nights);
    if (call->offset->shape == MODEL_WRONG) fail(result, "offset: give a whole number from 0 to 62.");
    result->answered.first_night = testfit_signed_i32(call->from->number);
    result->answered.last_night = testfit_signed_i32(call->until->number);
    if (call->offset->shape == MODEL_GOOD) result->answered.offset = testfit_signed_u16(call->offset->number);
}

static void part(const model_pick *pick, const char *name, uint8_t has, model_result *result) {
    if (pick->shape == MODEL_WRONG) fail_named(result, name, euro_rest);
    if (pick->shape != MODEL_GOOD) return;
    result->put.has = result->put.has | has;
    if (has == 1u) result->put.low_cents = pick->number;
    if (has == 2u) result->put.high_cents = pick->number;
    if (has == 4u) result->put.bar_cents = pick->number;
    if (has == 8u) result->put.door_cents = pick->number;
}

static void set(const model_call *call, model_result *result) {
    money_forecast_put *put = &result->put;
    night_of(call->date, "date", result);
    if (call->expected->shape == MODEL_ABSENT) fail(result, "expected: required.");
    if (call->expected->shape == MODEL_WRONG) fail_named(result, "expected", euro_rest);
    put->night = testfit_signed_i32(call->date->number);
    put->expected_cents = call->expected->number;
    part(call->low, "low", 1, result);
    part(call->high, "high", 2, result);
    part(call->bar, "bar", 4, result);
    part(call->door, "door", 8, result);
    if ((put->has & 1u) != 0u && put->low_cents > put->expected_cents) fail(result, "low: must not be above expected.");
    if ((put->has & 2u) != 0u && put->high_cents < put->expected_cents) fail(result, "high: must not be below expected.");
    if (put->bar_cents + put->door_cents > put->expected_cents) fail(result, "bar, door: together must not be above expected.");
}

static void required_euro(const model_pick *pick, const char *name, int64_t *cents, model_result *result) {
    if (pick->shape == MODEL_ABSENT) fail_named(result, name, ": required.");
    if (pick->shape == MODEL_WRONG) fail_named(result, name, euro_rest);
    *cents = pick->number;
}

static void income(const model_call *call, model_result *result) {
    night_of(call->date, "date", result);
    required_euro(call->bar, "bar", &result->income.bar_cents, result);
    required_euro(call->door, "door", &result->income.door_cents, result);
    if (call->visitors->shape == MODEL_WRONG) fail(result, "visitors: give a whole number from 1 to 100000.");
    memcpy(&result->income.night, &call->date->number, sizeof result->income.night);
    memcpy(&result->income.visitors, &call->visitors->number, sizeof result->income.visitors);
}

static void write_failure(const model_result *result, const call_request *prefix, model_expect *want) {
    money_answered_money answered;
    size_t length = strlen(result->text);
    memset(&answered, 0, sizeof answered);
    answered.call = *prefix;
    answered.outcome = MONEY_OUTCOME_BAD_ARGUMENTS;
    answered.text_bytes = testfit_u16(length);
    want->kind = MONEY_ANSWERED_MONEY;
    memcpy(want->payload, &answered, sizeof answered);
    memcpy(want->payload + sizeof answered, result->text, length);
    want->bytes = testfit_u32(sizeof answered + length);
}

static void write_income(model_result *result, const call_request *prefix, model_expect *want) {
    result->income.call = *prefix;
    want->kind = MONEY_SALES_PUT_NIGHT_INCOME;
    memcpy(want->payload, &result->income, sizeof result->income);
    want->bytes = sizeof result->income;
}

static void write_success(const model_call *call, model_result *result, const call_request *prefix, model_expect *want) {
    if (call->tool == MODEL_SET) {
        result->put.call = *prefix;
        want->kind = MONEY_FORECAST_PUT;
        memcpy(want->payload, &result->put, sizeof result->put);
        want->bytes = sizeof result->put;
        return;
    }
    if (call->tool == MODEL_INCOME) {
        write_income(result, prefix, want);
        return;
    }
    result->answered.call = *prefix;
    result->answered.outcome = MONEY_OUTCOME_READ;
    want->kind = MONEY_ANSWERED_MONEY;
    memcpy(want->payload, &result->answered, sizeof result->answered);
    want->bytes = sizeof result->answered;
}

void ask_money_model_expect_of(const model_call *call, const call_request *prefix, const money_venue_venue *venue,
                     model_expect *want) {
    static model_result result;
    memset(&result, 0, sizeof result);
    memset(want, 0, sizeof *want);
    if (call->unknown != NULL) fail_named(&result, "unknown argument: ", call->unknown->shown);
    if (result.failed) strcat(result.text, ".");
    if (call->tool == MODEL_GET) get(call, venue, &result);
    if (call->tool == MODEL_LIST) list(call, &result);
    if (call->tool == MODEL_SET) set(call, &result);
    if (call->tool == MODEL_INCOME) income(call, &result);
    if (result.failed) write_failure(&result, prefix, want);
    else write_success(call, &result, prefix, want);
}
