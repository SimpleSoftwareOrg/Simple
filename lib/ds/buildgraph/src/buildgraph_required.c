#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"
#include "lib/fmt/sha256/sha256.h"

enum { PAIR_RELEASE, PAIR_SANITIZER, PAIR_FUZZ };

static void put_label(const buildgraph *graph, uint32_t target_index, core_buf_t *buffer) {
    const buildgraph_target *target = &graph->targets[target_index];
    core_buf_put_str(buffer, core_str_from_cstr("//"));
    core_buf_put_str(buffer, buildgraph_text(graph, graph->packages[target->package].path));
    core_buf_put_char(buffer, ':');
    core_buf_put_str(buffer, buildgraph_text(graph, target->name));
}

static void add_required(const buildgraph *graph, uint32_t target_index, buildgraph_list *list) {
    const buildgraph_target *target = &graph->targets[target_index];
    if (list->name_count > 0u) core_buf_put_char(list->names, ' ');
    put_label(graph, target_index, list->names);
    list->name_count++;
    if (target->kind == BUCKREAD_FUZZ) {
        list->pairs[PAIR_FUZZ]++;
        put_label(graph, target_index, list->outside);
        core_buf_put_str(list->outside, core_str_from_cstr(" the search for new cases: it has no end\n"));
        list->outside_count++;
    } else {
        list->pairs[PAIR_RELEASE]++;
        list->pairs[PAIR_SANITIZER]++;
    }
}

bool buildgraph_required(const buildgraph *graph, const buildgraph_set *set, buildgraph_list *list) {
    core_str_t names;
    if (list == NULL || list->names == NULL || list->outside == NULL) return false;
    list->name_count = 0u;
    list->outside_count = 0u;
    memset(list->pairs, 0, sizeof list->pairs);
    memset(list->digest.bytes, 0, sizeof list->digest.bytes);
    for (uint32_t index = 0; index < graph->target_count; index++) {
        if (set != NULL && !set->has[index]) continue;
        add_required(graph, index, list);
    }
    if (core_buf_overflow(list->names) || core_buf_overflow(list->outside)) return false;
    names = core_buf_str(list->names);
    return sha256_of(names.ptr, names.len, list->digest.bytes);
}
