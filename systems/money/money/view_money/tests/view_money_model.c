#include "systems/money/money/view_money/tests/view_money_model.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/sim/testfit/testfit.h"

enum { LAST_DAY = 84005, DAY_S = 86400 };

static const char *const weekdays[7] = {"Thursday", "Friday", "Saturday", "Sunday", "Monday", "Tuesday", "Wednesday"};

void vm_put_bytes(vm_result *result, const char *bytes, size_t length) {
    if (result->used + length > VM_TEXT_MAX) length = VM_TEXT_MAX - result->used;
    memcpy(result->text + result->used, bytes, length);
    result->used += length;
}

void view_money_vm_put(vm_result *result, const char *literal) {
    vm_put_bytes(result, literal, strlen(literal));
}

void vm_put_u64(vm_result *result, uint64_t value) {
    char digits[24];
    int length = snprintf(digits, sizeof digits, "%llu", (unsigned long long)value);
    vm_put_bytes(result, digits, (size_t)length);
}

int64_t vm_add(int64_t left, int64_t right) {
    if (right > 0 && left > INT64_MAX - right) return INT64_MAX;
    if (right < 0 && left < INT64_MIN - right) return INT64_MIN;
    return left + right;
}

int64_t vm_sub(int64_t left, int64_t right) {
    if (right < 0 && left > INT64_MAX + right) return INT64_MAX;
    if (right > 0 && left < INT64_MIN + right) return INT64_MIN;
    return left - right;
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static void put_magnitude(vm_result *result, uint64_t cents) {
    char digits[40];
    int length = snprintf(digits, sizeof digits, "%llu.%02u", (unsigned long long)(cents / 100u), testfit_u32(cents % 100u));
    vm_put_bytes(result, digits, (size_t)length);
}

void vm_put_cents(vm_result *result, int64_t cents) {
    if (cents < 0) view_money_vm_put(result, "-");
    put_magnitude(result, magnitude(cents));
}

void vm_put_signed(vm_result *result, int64_t cents) {
    view_money_vm_put(result, cents < 0 ? "-" : "+");
    put_magnitude(result, magnitude(cents));
}

static uint64_t tenths_of(uint64_t part, uint64_t whole) {
    uint64_t quotient;
    uint64_t rest;
    uint64_t tenths;
    while (whole > ((uint64_t)1 << 53) - 1u) {
        part /= 2u;
        whole /= 2u;
    }
    quotient = part / whole;
    rest = part % whole;
    if (quotient >= UINT64_MAX / 1000u - 1u) return UINT64_MAX / 100u;
    tenths = quotient * 1000u + rest * 1000u / whole;
    if ((rest * 1000u % whole) * 2u >= whole) tenths++;
    return tenths;
}

void vm_put_percent(vm_result *result, int64_t difference, int64_t expected) {
    char digits[48];
    uint64_t tenths;
    int length;
    if (expected <= 0) {
        view_money_vm_put(result, "n/a");
        return;
    }
    tenths = tenths_of(magnitude(difference), (uint64_t)expected);
    length = snprintf(digits, sizeof digits, "%c%llu.%u%%", difference < 0 ? '-' : '+', (unsigned long long)(tenths / 10u),
                      testfit_u32(tenths % 10u));
    vm_put_bytes(result, digits, (size_t)length);
}

static int32_t clamped_day(int32_t night) {
    if (night < 0) return 0;
    return night > LAST_DAY ? LAST_DAY : night;
}

void vm_put_date(vm_result *result, int32_t night) {
    char day[EUTIME_DAY_TEXT_BYTES + 1];
    size_t length = eutime_day_to_text(clamped_day(night), day, EUTIME_DAY_TEXT_BYTES);
    vm_put_bytes(result, day, length);
}

void vm_put_weekday(vm_result *result, int32_t night, bool full_name) {
    const char *name = weekdays[(clamped_day(night) % 7 + 7) % 7];
    vm_put_bytes(result, name, full_name ? strlen(name) : 3u);
}

void vm_put_time(vm_result *result, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : utc;
    int32_t day;
    int64_t second;
    char clock[16];
    if (clamped > (int64_t)LAST_DAY * DAY_S) clamped = (int64_t)LAST_DAY * DAY_S;
    day = eutime_local_day(clamped, VM_OFFSET_S);
    second = clamped + eutime_offset_s(clamped, VM_OFFSET_S) - (int64_t)day * DAY_S;
    vm_put_date(result, day);
    (void)snprintf(clock, sizeof clock, " %02d:%02d", testfit_signed_i32(second / 3600), testfit_signed_i32(second % 3600 / 60));
    view_money_vm_put(result, clock);
}

static void put_part(vm_result *result, const char *label, int64_t cents, bool *first) {
    if (!*first) view_money_vm_put(result, ", ");
    *first = false;
    view_money_vm_put(result, label);
    vm_put_cents(result, cents);
}

static void put_parts(vm_result *result, const forecast_record *forecast) {
    bool first = true;
    bool range = (forecast->has & 3u) != 0u;
    bool parts = (forecast->has & 12u) != 0u;
    if (!range && !parts) return;
    view_money_vm_put(result, " (");
    if ((forecast->has & 1u) != 0u) put_part(result, "low ", forecast->low_cents, &first);
    if ((forecast->has & 2u) != 0u) put_part(result, "high ", forecast->high_cents, &first);
    if (range && parts) view_money_vm_put(result, "; ");
    first = true;
    if ((forecast->has & 4u) != 0u) put_part(result, "bar ", forecast->bar_cents, &first);
    if ((forecast->has & 8u) != 0u) put_part(result, "door ", forecast->door_cents, &first);
    view_money_vm_put(result, ")");
}

void vm_put_forecast(vm_result *result, const forecast_record *forecast) {
    vm_put_cents(result, forecast->expected_cents);
    view_money_vm_put(result, " EUR");
    put_parts(result, forecast);
    view_money_vm_put(result, ", made ");
    vm_put_time(result, forecast->made_utc);
    view_money_vm_put(result, forecast->source == 2 ? " by hand" : " by import");
}

void vm_put_event_name(vm_result *result, const money_venue_event *event) {
    size_t length = 0;
    while (length < sizeof event->name && event->name[length] != '\0') length++;
    if (length == 0) {
        view_money_vm_put(result, "(no name)");
        return;
    }
    vm_put_bytes(result, event->name, length);
}

void vm_put_count(vm_result *result, uint64_t count, const char *one, const char *many) {
    vm_put_u64(result, count);
    view_money_vm_put(result, " ");
    view_money_vm_put(result, count == 1u ? one : many);
}

void vm_put_versus(vm_result *result, int64_t actual, int64_t expected) {
    int64_t difference = vm_sub(actual, expected);
    vm_put_signed(result, difference);
    view_money_vm_put(result, " (");
    vm_put_percent(result, difference, expected);
    view_money_vm_put(result, ")");
}

int64_t vm_income(const money_sales_shared_night *record) {
    if (record == NULL) return 0;
    return vm_add(vm_add(record->bar_cents, record->door_cents), record->other_reg_cents);
}

size_t vm_shown_bytes(const vm_result *result) {
    return result->used;
}

static const money_sales_shared_night *find_night(const money_sales_shared_sales *sales, int32_t night) {
    uint32_t count = sales->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP ? sales->n_nights : MONEY_SALES_SHARED_NIGHTS_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if (sales->nights[index].night == night) return &sales->nights[index];
    }
    return NULL;
}

static const forecast_record *find_forecast(const forecast_nights *table, int32_t night) {
    uint32_t count = table->n_nights < FORECAST_CAP ? table->n_nights : FORECAST_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if (table->record[index].night == night) return &table->record[index];
    }
    return NULL;
}

static bool before(const money_venue_event *left, const money_venue_event *right) {
    if (left->core.start_utc != right->core.start_utc) return left->core.start_utc < right->core.start_utc;
    return memcmp(left->core.event_id, right->core.event_id, 16) < 0;
}

static bool overlaps(const money_venue_event *entry, int64_t from, int64_t until) {
    int32_t first;
    int32_t last;
    if (entry->used == 0 || entry->core.brand == 0) return false;
    first = eutime_night(entry->core.start_utc, VM_OFFSET_S);
    last = entry->core.end_utc <= entry->core.start_utc ? first : eutime_night(entry->core.end_utc - 1, VM_OFFSET_S);
    return eutime_night_start_utc(first, VM_OFFSET_S) < until && eutime_night_start_utc(last + 1, VM_OFFSET_S) > from;
}

static size_t count_events(const vm_input *input, const vm_night *view) {
    size_t count = 0;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        if (overlaps(&input->venue->calendar.events[index], view->start_utc, view->end_utc)) count++;
    }
    return count;
}

static void pick_events(const vm_input *input, vm_night *view) {
    static bool taken[MONEY_VENUE_EVENTS_CAP];
    memset(taken, 0, sizeof taken);
    view->event_count = count_events(input, view);
    for (size_t place = 0; place < VM_EVENTS; place++) {
        const money_venue_event *best = NULL;
        size_t best_index = 0;
        for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
            const money_venue_event *entry = &input->venue->calendar.events[index];
            if (taken[index] || !overlaps(entry, view->start_utc, view->end_utc)) continue;
            if (best == NULL || before(entry, best)) {
                best = entry;
                best_index = index;
            }
        }
        if (best == NULL) return;
        taken[best_index] = true;
        view->events[place] = best;
    }
}

static vm_night_state state_of(const vm_input *input, const vm_night *view) {
    if (view->record != NULL && view->record->source == MONEY_SOURCE_TOTALS) return VM_IMPORTED;
    if (view->final) return view->record != NULL ? VM_FINAL : VM_FINAL_EMPTY;
    if (!view->started && view->record == NULL) return VM_NOT_STARTED;
    return input->sales->taken_up_to_utc == 0 ? VM_NOTHING_TAKEN : VM_RUNNING;
}

void vm_night_of(const vm_input *input, int32_t night, vm_night *view) {
    int64_t now = input->time_us == INT64_MIN ? 0 : input->time_us / 1000000;
    view->night = night;
    view->start_utc = eutime_night_start_utc(night, VM_OFFSET_S);
    view->end_utc = eutime_night_start_utc(night + 1, VM_OFFSET_S);
    view->stored = find_night(input->sales, night);
    view->record = view->stored != NULL && view->stored->source != 0 ? view->stored : NULL;
    view->forecast = find_forecast(input->forecasts, night);
    view->final = (view->record != NULL && view->record->source == MONEY_SOURCE_TOTALS) ||
                  input->sales->taken_up_to_utc >= view->end_utc;
    view->started = now >= view->start_utc;
    pick_events(input, view);
    view->state = state_of(input, view);
}

bool vm_listed(const vm_night *view) {
    return view->record != NULL || view->forecast != NULL || view->event_count > 0;
}

static void put_set(vm_result *result, const money_answered_money *answered) {
    if (answered->replaced == 0) {
        view_money_vm_put(result, "Set.\n");
        return;
    }
    view_money_vm_put(result, "Set; it replaces the forecast made ");
    vm_put_time(result, answered->replaced_made_utc);
    view_money_vm_put(result, answered->replaced_source == 2 ? " by hand" : " by import");
    view_money_vm_put(result, " (expected ");
    vm_put_cents(result, answered->replaced_expected_cents);
    view_money_vm_put(result, " EUR).\n");
}

static void put_refused(vm_result *result, const vm_input *input) {
    const money_answered_money *answered = input->answered;
    const forecast_record *stored = find_forecast(input->forecasts, answered->night);
    if (answered->reason == 4) {
        view_money_vm_put(result, "Refused: the stored forecast of ");
        vm_put_date(result, answered->night);
        view_money_vm_put(result, " was made later (");
        vm_put_time(result, stored == NULL ? 0 : stored->made_utc);
        view_money_vm_put(result, ") than this call; nothing changed.\n");
    } else if (answered->reason == 5) {
        view_money_vm_put(result, "Refused: the forecast table is full (1024 nights); nothing changed.\n");
    } else {
        view_money_vm_put(result, "Refused: the forecast is not valid (reason ");
        vm_put_u64(result, answered->reason);
        view_money_vm_put(result, "); nothing changed.\n");
    }
}

static void put_set_answer(vm_result *result, const vm_input *input) {
    const money_answered_money *answered = input->answered;
    const forecast_record *now = find_forecast(input->forecasts, answered->night);
    if (answered->outcome == MONEY_OUTCOME_CHANGED) put_set(result, answered);
    if (answered->outcome == MONEY_OUTCOME_UNCHANGED) view_money_vm_put(result, "Unchanged.\n");
    if (answered->outcome == MONEY_OUTCOME_REFUSED) put_refused(result, input);
    view_money_vm_put(result, "Forecast for night ");
    vm_put_date(result, answered->night);
    view_money_vm_put(result, " (");
    vm_put_weekday(result, answered->night, true);
    if (now == NULL) {
        view_money_vm_put(result, "): none.\n");
        return;
    }
    view_money_vm_put(result, "): ");
    vm_put_forecast(result, now);
    view_money_vm_put(result, ", gross (VAT included).\n");
}

static bool night_in(int32_t night) {
    return night >= MONEY_NIGHT_MIN && night <= MONEY_NIGHT_MAX;
}

static bool range_in(const money_answered_money *answered) {
    int64_t nights = (int64_t)answered->last_night - (int64_t)answered->first_night + 1;
    return night_in(answered->first_night) && night_in(answered->last_night) && nights >= 1 && nights <= 62 &&
           answered->offset <= 62;
}

_Static_assert(MONEY_TOOLS == 25, "the model knows the tools up to 24");

static bool costs_tool(uint16_t tool) {
    return tool >= 12 && tool <= 24;
}

static bool costs_broken(const money_answered_money *answered) {
    if (answered->outcome == MONEY_OUTCOME_BAD_ARGUMENTS) return false;
    return answered->text_bytes == 0 || answered->outcome < MONEY_OUTCOME_READ || answered->outcome > MONEY_OUTCOME_REFUSED;
}

static bool unknown_tool(uint16_t tool) {
    return tool >= 3 && tool != 11;
}

static bool broken(const vm_input *input) {
    const money_answered_money *answered = input->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (answered->text_bytes != input->tail_bytes) return true;
    if (costs_tool(tool)) return costs_broken(answered);
    if (unknown_tool(tool)) return true;
    if (answered->outcome == MONEY_OUTCOME_BAD_ARGUMENTS) return false;
    if (answered->outcome == MONEY_OUTCOME_READ) {
        if (tool == 0) return !night_in(answered->night);
        return tool != 1 || !range_in(answered);
    }
    return tool != 2 || answered->outcome < MONEY_OUTCOME_CHANGED || answered->outcome > MONEY_OUTCOME_REFUSED;
}

static void put_figures(vm_result *result, const char *before, const int64_t cents[2], uint32_t visitors) {
    view_money_vm_put(result, before);
    vm_put_cents(result, cents[0]);
    view_money_vm_put(result, ", door ");
    vm_put_cents(result, cents[1]);
    if (visitors == 0) return;
    view_money_vm_put(result, ", visitors ");
    vm_put_u64(result, visitors);
}

static void put_income_refusal(vm_result *result, const money_answered_income *answered) {
    if (answered->reason == 4 || answered->reason == 6) {
        view_money_vm_put(result, "Refused: the night of ");
        vm_put_date(result, answered->night);
    }
    if (answered->reason == 4) {
        view_money_vm_put(result, " is not over; it ends ");
        vm_put_time(result, eutime_night_start_utc(answered->night + 1, VM_OFFSET_S));
        view_money_vm_put(result, "; nothing changed.\n");
    } else if (answered->reason == 6) {
        view_money_vm_put(result, " has POS receipts, and receipts always count; nothing changed.\n");
    } else if (answered->reason == 7) {
        view_money_vm_put(result, "Refused: the income table is full (1024 nights); nothing changed.\n");
    } else {
        view_money_vm_put(result, "Refused: the income is not valid (reason ");
        vm_put_u64(result, answered->reason);
        view_money_vm_put(result, "); nothing changed.\n");
    }
}

static void put_income_now(vm_result *result, const vm_income_input *input) {
    const money_sales_shared_night *now = find_night(input->sales, input->answered->night);
    view_money_vm_put(result, "Income of night ");
    vm_put_date(result, input->answered->night);
    view_money_vm_put(result, " (");
    vm_put_weekday(result, input->answered->night, true);
    if (now == NULL || now->source != 2) {
        view_money_vm_put(result, "): none set by hand.\n");
        return;
    }
    view_money_vm_put(result, "): ");
    vm_put_cents(result, vm_add(now->bar_cents, now->door_cents));
    put_figures(result, " EUR = bar ", (const int64_t[2]){now->bar_cents, now->door_cents}, now->visitors);
    view_money_vm_put(result, ", gross (VAT included).\n");
}

static void put_income_outcome(vm_result *result, const money_answered_income *answered) {
    const int64_t before[2] = {answered->before_bar_cents, answered->before_door_cents};
    if (answered->outcome == 3) {
        view_money_vm_put(result, "Unchanged.\n");
    } else if (answered->before_source != 2) {
        view_money_vm_put(result, "Set.\n");
    } else {
        put_figures(result, "Set; before it was bar ", before, answered->before_visitors);
        view_money_vm_put(result, ".\n");
    }
}

void vm_income_answer(vm_result *result, const vm_income_input *input) {
    const money_answered_income *answered = input->answered;
    result->used = 0;
    result->is_error = true;
    if (answered->call.ticket.tool != 11 || !night_in(answered->night) || answered->outcome < 2 || answered->outcome > 4) {
        view_money_vm_put(result, "the money data is not available.\n");
        return;
    }
    if (answered->outcome == 4) {
        put_income_refusal(result, answered);
        return;
    }
    result->is_error = false;
    put_income_outcome(result, answered);
    put_income_now(result, input);
}

void view_money_vm_compute(vm_result *result, const vm_input *input) {
    const money_answered_money *answered = input->answered;
    result->used = 0;
    result->is_error = true;
    if (broken(input)) {
        view_money_vm_put(result, "the money data is not available.\n");
    } else if (answered->outcome == MONEY_OUTCOME_BAD_ARGUMENTS || costs_tool(answered->call.ticket.tool)) {
        result->is_error = answered->outcome != MONEY_OUTCOME_READ && answered->outcome != MONEY_OUTCOME_CHANGED &&
                           answered->outcome != MONEY_OUTCOME_UNCHANGED;
        vm_put_bytes(result, (const char *)input->tail, input->tail_bytes);
        view_money_vm_put(result, "\n");
    } else if (answered->outcome == MONEY_OUTCOME_READ) {
        result->is_error = false;
        if (answered->call.ticket.tool == 0) vm_get(result, input);
        if (answered->call.ticket.tool == 1) view_money_vm_list(result, input);
    } else {
        result->is_error = answered->outcome == MONEY_OUTCOME_REFUSED;
        put_set_answer(result, input);
    }
}
