#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageserve/felt/pageserve_felt.h"
#include "lib/drv/pageserve/src/pageserve_internal.h"

static const char PAGESERVE_TELLING[] = "POST";

uint16_t pageserve_receipt_head(const pageserve_slot *slot, const webhead_fields *fields) {
    size_t length = 0;
    if (slot->number == 0) return PAGESERVE_NOT_FOUND;
    if (!webhead_equal(fields->method, core_str_from_cstr(PAGESERVE_TELLING))) return PAGESERVE_METHOD;
    return fields->field[WEBHEAD_FIELD_LENGTH].count == 0 ? 0 : webhead_length_check(fields, 0, true, &length);
}

uint64_t pageserve_number_told(const pageserve_slot *slot, pageserve_route route) {
    bool page = route == PAGESERVE_ROUTE_LOOK || route == PAGESERVE_ROUTE_PRESS;
    return page && slot->signed_in && !pageserve_viewing(slot) ? slot->number : 0;
}

void pageserve_number_given(pageserve_given *given, const pageserve_slot *slot) {
    if (slot->number == 0 || slot->person.standing != PAGESERVE_KNOWN) return;
    given->numbers[given->next] = slot->number;
    given->persons[given->next] = slot->person.number;
    given->next = (given->next + 1u) % PAGESERVE_NUMBERS;
}

static bool pageserve_was_given(const pageserve_given *given, uint64_t number, uint32_t person) {
    for (uint32_t back = 1; back <= PAGESERVE_NUMBERS; back++) {
        uint32_t place = (given->next + PAGESERVE_NUMBERS - back) % PAGESERVE_NUMBERS;
        if (given->numbers[place] == number) return given->persons[place] == person;
        if (given->numbers[place] == 0) return false;
    }
    return false;
}

static void pageserve_own_numbers(const pageserve_given *given, uint32_t person, timetap *tap) {
    for (uint32_t index = 0; index < TIMETAP_REQUESTS; index++) {
        if (tap->numbers[index] != 0 && !pageserve_was_given(given, (uint64_t)tap->numbers[index], person)) tap->numbers[index] = 0;
    }
}

void pageserve_felt_keep(const pageserve *driver, const pageserve_slot *slot, const webhead_fields *fields) {
    const webhead_field *told = &fields->field[WEBHEAD_FIELD_FELT];
    pageserve_felt felt;
    if (told->count != 1 || slot->number == 0) return;
    pageserve_felt_read(told->value, &felt);
    for (uint32_t index = 0; index < felt.count; index++) {
        pageserve_own_numbers(&driver->given, slot->person.number, &felt.taps[index]);
        plis_tap(driver->config.listener, &felt.taps[index]);
    }
}
