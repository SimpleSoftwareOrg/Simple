#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

bool buildgraph_refuse(buildgraph_maker *maker, buildgraph_code code, core_str_t path) {
    maker->answer.code = code;
    maker->answer.path = path;
    return false;
}

static void sum_parts(buildgraph_maker *maker, const buildgraph_target *target) {
    const buildgraph *graph = maker->graph;
    buildgraph_sum *sum = &maker->work->sum;
    buildgraph_sum_number(sum, target->part_count);
    for (uint32_t offset = 0; offset < target->part_count; offset++) {
        const buildgraph_part *part = &graph->parts[target->first_part + offset];
        buildgraph_sum_number(sum, part->field);
        buildgraph_sum_number(sum, part->sort);
        buildgraph_sum_number(sum, part->glob);
        buildgraph_sum_text(sum, buildgraph_text(graph, part->text));
    }
}

static void sum_uses(buildgraph_maker *maker, const buildgraph_target *target) {
    const buildgraph *graph = maker->graph;
    buildgraph_sum *sum = &maker->work->sum;
    buildgraph_sum_number(sum, target->use_count);
    for (uint32_t offset = 0; offset < target->use_count; offset++) {
        const buildgraph_use *use = &graph->uses[target->first_use + offset];
        buildgraph_sum_number(sum, use->exported);
        buildgraph_sum_text(sum, buildgraph_text(graph, use->cell));
        buildgraph_sum_text(sum, buildgraph_text(graph, use->package));
        buildgraph_sum_text(sum, buildgraph_text(graph, use->name));
    }
}

static void sum_settings(buildgraph_maker *maker, const buildgraph_target *target) {
    const buildgraph *graph = maker->graph;
    buildgraph_sum *sum = &maker->work->sum;
    buildgraph_sum_number(sum, target->setting_count);
    for (uint32_t offset = 0; offset < target->setting_count; offset++) {
        const buildgraph_setting *setting = &graph->settings[target->first_setting + offset];
        buildgraph_sum_text(sum, buildgraph_text(graph, setting->name));
        buildgraph_sum_number(sum, setting->sort);
        buildgraph_sum_number(sum, setting->number);
        buildgraph_sum_text(sum, buildgraph_text(graph, setting->text));
    }
}

bool buildgraph_declare_target(buildgraph_maker *maker, buildgraph_target *target) {
    buildgraph_sum *sum = &maker->work->sum;
    buildgraph_sum_start(sum);
    buildgraph_sum_number(sum, target->kind);
    buildgraph_sum_text(sum, buildgraph_text(maker->graph, target->name));
    sum_parts(maker, target);
    sum_uses(maker, target);
    sum_settings(maker, target);
    if (!buildgraph_sum_end(sum, &target->declared)) {
        return buildgraph_refuse(maker, BUILDGRAPH_NO_HASH, (core_str_t){0});
    }
    return true;
}

static void clear_tables(buildgraph_maker *maker) {
    memset(maker->graph, 0, sizeof *maker->graph);
    memset(maker->work, 0, sizeof *maker->work);
    maker->graph->form = BUILDGRAPH_FORM;
    maker->graph->rules = maker->source->rules;
    maker->graph->text_bytes = BUILDGRAPH_LENGTH_BYTES;
    maker->text_count = 1u;
}

buildgraph_answer buildgraph_make(buildgraph *graph, const buildgraph *old, const buildgraph_source *source,
                                  buildgraph_work *work) {
    buildgraph_maker maker = {0};
    uint32_t order_count = 0;
    bool made;
    maker.graph = graph;
    maker.old = (old != NULL && old->form == BUILDGRAPH_FORM) ? old : NULL;
    maker.source = source;
    maker.work = work;
    clear_tables(&maker);
    made = buildgraph_read_files(&maker) && buildgraph_read_packages(&maker) && buildgraph_link(&maker);
    if (made) {
        buildgraph_order(&maker, &order_count);
        made = buildgraph_digests(&maker, order_count);
    }
    if (!made) memset(graph, 0, sizeof *graph);
    return maker.answer;
}
