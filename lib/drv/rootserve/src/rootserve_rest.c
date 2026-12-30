#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

static bool drivers_hold(const root_memory *memory) {
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(memory, &count);
    for (uint8_t index = 0; index < count; index++) {
        const root_driver_spec *spec = &drivers[index];
        if (spec->inlet != NULL && drv_inlet_holding(spec->inlet(memory))) return true;
    }
    return false;
}

static bool page_holds(const root_pages *pages) {
    const root_club_page *page = pages->page;
    return pages->served && page != NULL && page->under_way != NULL && page->under_way(page->presses.context);
}

bool root_calm(const root_memory *memory, drv_patience patience) {
    if (evhost_searching(&memory->host) || drv_inlet_holding(&memory->issuer_inlet) || drv_inlet_holding(&memory->keys.gone)) return false;
    return !root_settings_holding(memory) && !drivers_hold(memory) && !page_holds(&memory->pages) && drvloop_calm(&memory->loop, patience);
}

bool root_rests(const root_memory *memory) {
    return root_calm(memory, DRV_WAITS) && drvloop_rests(&memory->loop);
}
