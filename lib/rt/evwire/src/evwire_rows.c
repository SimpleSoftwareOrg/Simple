#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

typedef struct row_group {
    evwire_row_form form;
    uint16_t group;
    uint16_t count;
} row_group;

static uint16_t kind_at(const ev_module *module, const row_group *rows, uint16_t index) {
    if (rows->form == EVWIRE_ROW_HANDLER) return module->handlers[index].kind;
    if (rows->form == EVWIRE_ROW_EMIT) return module->handlers[rows->group].emits[index].kind;
    return module->selectors[rows->group].folds[index].kind;
}

static void row_at(const ev_module *module, const row_group *rows, uint16_t index, evwire_row *row) {
    if (rows->form == EVWIRE_ROW_HANDLER) {
        evwire_handler_row(module, index, row);
    } else if (rows->form == EVWIRE_ROW_EMIT) {
        evwire_emit_row(module, rows->group, index, row);
    } else {
        evwire_fold_row(module, rows->group, index, row);
    }
}

static bool row_has_kind(const evwire_walk *walk, const evwire_row *row, uint16_t kind) {
    uint16_t count = evwire_row_kind_count(walk, row);
    for (uint16_t nth = 0; nth < count; nth++) {
        if (evwire_row_kind(walk, row, nth) == kind) return true;
    }
    return false;
}

static uint16_t kind_in_both(const evwire_walk *walk, const evwire_row *earlier, const evwire_row *later) {
    uint16_t count = evwire_row_kind_count(walk, later);
    for (uint16_t nth = 0; nth < count; nth++) {
        uint16_t kind = evwire_row_kind(walk, later, nth);
        if (row_has_kind(walk, earlier, kind)) return kind;
    }
    return EVWIRE_NONE;
}

static uint16_t shared_kind(const evwire_walk *walk, const row_group *rows, uint16_t earlier, const evwire_row *later) {
    const uint16_t kind = kind_at(walk->module, rows, earlier);
    evwire_row row;
    if (!evwire_is_slot(kind) && !evwire_is_slot(later->kind)) return kind == later->kind ? kind : EVWIRE_NONE;
    row_at(walk->module, rows, earlier, &row);
    return kind_in_both(walk, &row, later);
}

static evwire_finding group_twice(evwire_walk *walk, const row_group *rows) {
    for (uint16_t later = 1; later < rows->count; later++) {
        evwire_row late_row;
        row_at(walk->module, rows, later, &late_row);
        for (uint16_t earlier = 0; earlier < later; earlier++) {
            uint16_t kind = shared_kind(walk, rows, earlier, &late_row);
            if (kind != EVWIRE_NONE) return evwire_fail(walk, EVWIRE_HANDLER_TWICE, kind, late_row.number);
        }
    }
    return EVWIRE_OK;
}

static evwire_finding instance_twice(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_module *module = walk->module;
    row_group rows = {.form = EVWIRE_ROW_HANDLER, .group = 0, .count = module->handler_count};
    evwire_finding finding = group_twice(walk, &rows);
    for (uint16_t handler = 0; finding == EVWIRE_OK && handler < module->handler_count; handler++) {
        rows = (row_group){EVWIRE_ROW_EMIT, handler, module->handlers[handler].emit_count};
        finding = group_twice(walk, &rows);
    }
    for (uint16_t selector = 0; finding == EVWIRE_OK && selector < module->selector_count; selector++) {
        rows = (row_group){EVWIRE_ROW_FOLD, selector, module->selectors[selector].fold_count};
        finding = group_twice(walk, &rows);
    }
    return finding;
}

evwire_finding evwire_find_handler_twice(evwire_walk *walk) {
    return evwire_each_instance(walk, instance_twice);
}

static bool crosses(const evwire_walk *walk, const evwire_row *row, uint16_t kind) {
    const ev_entry *entry = evwire_system_entry(walk->system_decl, kind);
    (void)row;
    return entry != NULL && entry->border == EV_INTERNAL && evwire_scope_of(kind) != walk->scope;
}

evwire_finding evwire_crossing_row(evwire_walk *walk, const evwire_row *row) {
    uint16_t kind = evwire_row_first(walk, row, crosses);
    if (kind == EVWIRE_NONE) return EVWIRE_OK;
    return evwire_fail(walk, EVWIRE_INTERNAL_CROSSES, kind, row->number);
}

static evwire_finding crossing_route(evwire_walk *walk, const ev_route *route, uint16_t index) {
    (void)index;
    if (route->entry->border != EV_INTERNAL) return EVWIRE_OK;
    return evwire_route_fail(walk, EVWIRE_INTERNAL_CROSSES, route->from, route->from_kind);
}

evwire_finding evwire_find_internal_crosses(evwire_walk *walk) {
    evwire_finding finding = evwire_each_row(walk, EVWIRE_CHECK_CROSSING);
    if (finding == EVWIRE_OK) finding = evwire_each_route(walk, crossing_route);
    return finding;
}
