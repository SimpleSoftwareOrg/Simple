#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evhost/src/evhost_internal.h"

static bool same_ranges(const ev_field *left, const ev_field *right, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        if (left[index].bounded != right[index].bounded || left[index].low != right[index].low || left[index].high != right[index].high) return false;
    }
    return true;
}

static bool same_values(const ev_entry *left, const ev_entry *right) {
    if (left->border != right->border || left->use != right->use) return false;
    if (left->field_count != right->field_count || left->tail_field_count != right->tail_field_count) return false;
    return same_ranges(left->fields, right->fields, left->field_count) && same_ranges(left->tail_fields, right->tail_fields, left->tail_field_count);
}

static bool same_uses(const ev_catalog *left, const ev_catalog *right) {
    for (uint16_t index = 0; index < left->entry_count; index++) {
        if (!same_values(left->entries[index], right->entries[index])) return false;
    }
    return true;
}

static bool same_catalog(const ev_catalog *left, const ev_catalog *right) {
    uint8_t left_head[EVCAT_HASH_BYTES];
    uint8_t right_head[EVCAT_HASH_BYTES];
    if (left == NULL || right == NULL) return left == right;
    if (left->scope != right->scope || left->entry_count != right->entry_count || strcmp(left->name, right->name) != 0) return false;
    if (!evcat_head(left, left->entry_count, left_head) || !evcat_head(right, right->entry_count, right_head)) return false;
    return memcmp(left_head, right_head, sizeof left_head) == 0 && same_uses(left, right);
}

bool evhost_same_catalogs(const ev_system *left, const ev_system *right) {
    if (left->subsystem_count != right->subsystem_count || !same_catalog(left->foreign, right->foreign)) return false;
    for (uint16_t index = 0; index < left->subsystem_count; index++) {
        if (!same_catalog(left->subsystems[index].catalog, right->subsystems[index].catalog)) return false;
    }
    return true;
}

static bool same_kinds(const ev_kind_ref *left, const ev_kind_ref *right, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        if (left[index].kind != right[index].kind) return false;
    }
    return true;
}

bool evhost_same_edges(const ev_system *left, const ev_system *right) {
    if (left->input_count != right->input_count || left->outlet_count != right->outlet_count) return false;
    if (left->inbox_bytes != right->inbox_bytes || left->inbox_inputs != right->inbox_inputs) return false;
    return same_kinds(left->inputs, right->inputs, left->input_count) && same_kinds(left->outlets, right->outlets, left->outlet_count);
}

static bool same_route(const ev_route *left, const ev_route *right) {
    if (left->from != right->from || left->from_kind != right->from_kind || left->backfill != right->backfill) return false;
    return left->into == right->into && left->into_kind == right->into_kind;
}

static bool same_rows(const ev_route *left, const ev_route *right, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        if (!same_route(&left[index], &right[index])) return false;
    }
    return true;
}

bool evhost_same_routes(const ev_application *left, const ev_application *right) {
    if (left->route_count != right->route_count || left->retired_count != right->retired_count) return false;
    return same_rows(left->routes, right->routes, left->route_count) && same_rows(left->retired, right->retired, left->retired_count);
}
