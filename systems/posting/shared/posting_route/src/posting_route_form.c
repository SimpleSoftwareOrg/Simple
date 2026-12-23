#include <string.h>

#include "systems/posting/shared/posting_route/posting_route.h"

bool posting_route_take_form(posting_route_table *table, const posting_route_form *form) {
    posting_route_form *slot;
    if (form->route_id < 1 || form->route_id > POSTING_ROUTE_ROUTES) return false;
    slot = &table->forms[form->route_id - 1u];
    if (form->enabled == 0) memset(slot, 0, sizeof *slot);
    else *slot = *form;
    return true;
}

static bool form_is_for(const posting_route_form *form, uint8_t channel) {
    return form->enabled != 0 && form->channel == channel;
}

bool posting_route_form_of(const posting_route_table *table, uint16_t route_id, uint8_t channel, posting_route_form *dest) {
    memset(dest, 0, sizeof *dest);
    if (route_id < 1 || route_id > POSTING_ROUTE_ROUTES || !form_is_for(&table->forms[route_id - 1u], channel)) return false;
    *dest = table->forms[route_id - 1u];
    return true;
}

static const posting_route_row *row_after(const posting_route_table *table, const posting_route_change *change, uint32_t index) {
    bool changed = change != NULL && change->route != NULL && change->route->route_id == index + 1u;
    return changed ? change->route : &table->routes[index];
}

static const posting_route_form *form_after(const posting_route_table *table, const posting_route_change *change, uint32_t index) {
    bool changed = change != NULL && change->form != NULL && change->form->route_id == index + 1u;
    return changed ? change->form : &table->forms[index];
}

bool posting_route_form_for(const posting_route_table *table, const posting_route_subject *subject,
                            const posting_route_change *change, posting_route_form *dest) {
    memset(dest, 0, sizeof *dest);
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        const posting_route_form *form = form_after(table, change, index);
        if (!form_is_for(form, subject->channel)) continue;
        if (!posting_route_matches(row_after(table, change, index), subject)) continue;
        *dest = *form;
        return true;
    }
    return false;
}
