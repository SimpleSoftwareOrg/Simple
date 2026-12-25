#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/rulesteps/src/rulesteps_internal.h"

static bool same_cstr(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

uint32_t rulesteps_outside_of(const buildgraph *graph, const buildgraph_use *use) {
    if (same_cstr(buildgraph_text(graph, use->cell), "gate") &&
        same_cstr(buildgraph_text(graph, use->package), "third_party/mbedtls") &&
        same_cstr(buildgraph_text(graph, use->name), "mbedtls")) {
        return RULESTEPS_MBEDTLS;
    }
    return BUILDGRAPH_NONE;
}

const buildgraph_setting *rulesteps_find_setting(const buildgraph *graph, uint32_t target, const char *name) {
    const buildgraph_target *row = &graph->targets[target];
    for (uint32_t offset = 0; offset < row->setting_count; offset++) {
        const buildgraph_setting *setting = &graph->settings[row->first_setting + offset];
        if (same_cstr(buildgraph_text(graph, setting->name), name)) return setting;
    }
    return NULL;
}

bool rulesteps_has_setting(const buildgraph *graph, uint32_t target, const char *name) {
    return rulesteps_find_setting(graph, target, name) != NULL;
}

static bool setting_allowed(const buildgraph *graph, uint32_t kind, const buildgraph_setting *setting) {
    core_str_t name = buildgraph_text(graph, setting->name);
    if (kind == BUCKREAD_LIBRARY) {
        if (same_cstr(name, "visibility")) return true;
        if (same_cstr(name, "system_libs")) {
            return setting->sort == BUCKREAD_TEXT && same_cstr(buildgraph_text(graph, setting->text), "pthread");
        }
        return false;
    }
    if (kind == BUCKREAD_EMBED) {
        return same_cstr(name, "symbol") || same_cstr(name, "max_bytes") ||
               same_cstr(name, "nul") || same_cstr(name, "visibility");
    }
    return false;
}

static rulesteps_why refuse_with(rulesteps_reason reason, core_str_t word) {
    rulesteps_why why = {0};
    why.reason = reason;
    why.word = word;
    return why;
}

static rulesteps_why check_settings(const buildgraph *graph, const buildgraph_target *target) {
    for (uint32_t offset = 0; offset < target->setting_count; offset++) {
        const buildgraph_setting *setting = &graph->settings[target->first_setting + offset];
        if (!setting_allowed(graph, target->kind, setting)) {
            return refuse_with(RULESTEPS_OTHER_ARGUMENT, buildgraph_text(graph, setting->name));
        }
    }
    return refuse_with(RULESTEPS_FINE, (core_str_t){0});
}

static rulesteps_why check_parts_and_uses(const buildgraph *graph, const buildgraph_target *target) {
    for (uint32_t offset = 0; offset < target->part_count; offset++) {
        if (target->kind != BUCKREAD_LIBRARY && graph->parts[target->first_part + offset].field == BUCKREAD_HEADERS) {
            return refuse_with(RULESTEPS_OTHER_ARGUMENT, core_str_from_cstr("headers"));
        }
    }
    for (uint32_t offset = 0; offset < target->use_count; offset++) {
        if (target->kind != BUCKREAD_LIBRARY && graph->uses[target->first_use + offset].exported != 0u) {
            return refuse_with(RULESTEPS_OTHER_ARGUMENT, core_str_from_cstr("exported_deps"));
        }
    }
    if (target->kind == BUCKREAD_EMBED && target->use_count != 0u) {
        return refuse_with(RULESTEPS_OTHER_ARGUMENT, core_str_from_cstr("deps"));
    }
    return refuse_with(RULESTEPS_FINE, (core_str_t){0});
}

static rulesteps_why check_target_own(const buildgraph *graph, const buildgraph_target *target) {
    rulesteps_why why;
    if (target->kind > BUCKREAD_BINARY) {
        return refuse_with(RULESTEPS_OTHER_KIND, buildgraph_text(graph, target->name));
    }
    if ((target->unsure & (BUILDGRAPH_NAME_MISSING | BUILDGRAPH_IN_CIRCLE)) != 0u) {
        return refuse_with(RULESTEPS_FAULTY, buildgraph_text(graph, target->name));
    }
    why = check_settings(graph, target);
    if (why.reason != RULESTEPS_FINE) return why;
    why = check_parts_and_uses(graph, target);
    if (why.reason != RULESTEPS_FINE) return why;
    for (uint32_t offset = 0; offset < target->use_count; offset++) {
        const buildgraph_use *use = &graph->uses[target->first_use + offset];
        if (use->cell != 0u && rulesteps_outside_of(graph, use) == BUILDGRAPH_NONE) {
            return refuse_with(RULESTEPS_OUTSIDE, buildgraph_text(graph, use->name));
        }
    }
    return refuse_with(RULESTEPS_FINE, (core_str_t){0});
}

static bool mark_below(rulesteps *steps, uint32_t target) {
    const buildgraph *graph = steps->ask.graph;
    const buildgraph_target *row = &graph->targets[target];
    for (uint32_t offset = 0; offset < row->use_count; offset++) {
        uint32_t used = graph->uses[row->first_use + offset].target;
        if (used == BUILDGRAPH_NONE) continue;
        if (steps->why[used].reason == RULESTEPS_FINE) continue;
        steps->why[target].reason = RULESTEPS_BELOW;
        steps->why[target].below = used;
        return true;
    }
    return false;
}

void rulesteps_why_all(rulesteps *steps) {
    const buildgraph *graph = steps->ask.graph;
    const buildgraph_set *set = steps->ask.set;
    bool changed = true;
    for (uint32_t target = 0; target < graph->target_count; target++) {
        if (set->has[target]) steps->why[target] = check_target_own(graph, &graph->targets[target]);
    }
    while (changed) {
        changed = false;
        for (uint32_t target = 0; target < graph->target_count; target++) {
            if (!set->has[target] || steps->why[target].reason != RULESTEPS_FINE) continue;
            if (mark_below(steps, target)) changed = true;
        }
    }
}
