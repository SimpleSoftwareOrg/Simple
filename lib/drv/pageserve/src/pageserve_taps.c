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

void pageserve_felt_keep(const pageserve *driver, const pageserve_slot *slot, const webhead_fields *fields) {
    const webhead_field *told = &fields->field[WEBHEAD_FIELD_FELT];
    const webhead_field *links = &fields->field[WEBHEAD_FIELD_FELT_LINKS];
    pageserve_felt felt;
    if (told->count != 1 || slot->number == 0) return;
    pageserve_felt_read(told->value, &felt);
    if (links->count == 1) pageserve_felt_links(links->value, &felt);
    for (uint32_t index = 0; index < felt.count; index++) {
        pageserve_given_own(&driver->given, slot->person.number, &felt.taps[index]);
        plis_tap(driver->config.listener, &felt.taps[index]);
    }
}
