#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

static buckread_sort sort_from_u32(uint32_t value) {
    switch (value) {
        case BUCKREAD_PATTERN:
            return BUCKREAD_PATTERN;
        case BUCKREAD_LEFT_OUT:
            return BUCKREAD_LEFT_OUT;
        case BUCKREAD_LABEL:
            return BUCKREAD_LABEL;
        case BUCKREAD_NUMBER:
            return BUCKREAD_NUMBER;
        case BUCKREAD_TRUTH:
            return BUCKREAD_TRUTH;
        default:
            return BUCKREAD_TEXT;
    }
}

static bool add_part(buildgraph_maker *maker, buildgraph_target *target, const buckread_item *item, uint32_t field) {
    buildgraph *graph = maker->graph;
    buildgraph_part *part;
    if (graph->part_count >= BUILDGRAPH_PARTS) return buildgraph_refuse(maker, BUILDGRAPH_FULL, (core_str_t){0});
    part = &graph->parts[graph->part_count];
    part->text = buildgraph_put_text(maker, item->text);
    if (maker->answer.code != BUILDGRAPH_MADE) return false;
    part->glob = item->glob;
    part->sort = (uint32_t)item->sort;
    part->field = field;
    graph->part_count++;
    target->part_count++;
    return true;
}

static bool add_use(buildgraph_maker *maker, buildgraph_target *target, const buckread_item *item, uint32_t exported) {
    buildgraph *graph = maker->graph;
    buildgraph_use *use;
    if (graph->use_count >= BUILDGRAPH_USES) return buildgraph_refuse(maker, BUILDGRAPH_FULL, (core_str_t){0});
    use = &graph->uses[graph->use_count];
    use->cell = buildgraph_put_text(maker, item->cell);
    use->package = buildgraph_put_text(maker, item->package);
    use->name = buildgraph_put_text(maker, item->text);
    if (maker->answer.code != BUILDGRAPH_MADE) return false;
    use->exported = exported;
    use->target = BUILDGRAPH_NONE;
    graph->use_count++;
    target->use_count++;
    return true;
}

static bool add_setting(buildgraph_maker *maker, buildgraph_target *target, core_str_t name,
                        const buckread_item *item) {
    buildgraph *graph = maker->graph;
    buildgraph_setting *setting;
    if (graph->setting_count >= BUILDGRAPH_SETTINGS) return buildgraph_refuse(maker, BUILDGRAPH_FULL, (core_str_t){0});
    setting = &graph->settings[graph->setting_count];
    setting->number = item->number;
    setting->name = buildgraph_put_text(maker, name);
    setting->text = buildgraph_put_text(maker, item->text);
    if (maker->answer.code != BUILDGRAPH_MADE) return false;
    setting->sort = (uint32_t)item->sort;
    setting->zero = 0u;
    graph->setting_count++;
    target->setting_count++;
    return true;
}

static bool keep_parts(buildgraph_maker *maker, buildgraph_target *target, const buildgraph_target *old_target) {
    const buildgraph *old = maker->old;
    target->first_part = maker->graph->part_count;
    for (uint32_t offset = 0; offset < old_target->part_count; offset++) {
        const buildgraph_part *row = &old->parts[old_target->first_part + offset];
        buckread_item item = {.text = buildgraph_text(old, row->text), .glob = row->glob, .sort = sort_from_u32(row->sort)};
        if (!add_part(maker, target, &item, row->field)) return false;
    }
    return true;
}

static bool keep_uses(buildgraph_maker *maker, buildgraph_target *target, const buildgraph_target *old_target) {
    const buildgraph *old = maker->old;
    target->first_use = maker->graph->use_count;
    for (uint32_t offset = 0; offset < old_target->use_count; offset++) {
        const buildgraph_use *row = &old->uses[old_target->first_use + offset];
        buckread_item item = {.cell = buildgraph_text(old, row->cell), .package = buildgraph_text(old, row->package),
                              .text = buildgraph_text(old, row->name)};
        if (!add_use(maker, target, &item, row->exported)) return false;
    }
    return true;
}

static bool keep_settings(buildgraph_maker *maker, buildgraph_target *target, const buildgraph_target *old_target) {
    const buildgraph *old = maker->old;
    target->first_setting = maker->graph->setting_count;
    for (uint32_t offset = 0; offset < old_target->setting_count; offset++) {
        const buildgraph_setting *row = &old->settings[old_target->first_setting + offset];
        buckread_item item = {.text = buildgraph_text(old, row->text), .number = row->number, .sort = sort_from_u32(row->sort)};
        if (!add_setting(maker, target, buildgraph_text(old, row->name), &item)) return false;
    }
    return true;
}

static bool keep_one_target(buildgraph_maker *maker, uint32_t new_package, const buildgraph_target *old_target) {
    buildgraph_target *target;
    if (maker->graph->target_count >= BUILDGRAPH_TARGETS) {
        return buildgraph_refuse(maker, BUILDGRAPH_FULL, (core_str_t){0});
    }
    target = &maker->graph->targets[maker->graph->target_count];
    target->name = buildgraph_put_text(maker, buildgraph_text(maker->old, old_target->name));
    if (maker->answer.code != BUILDGRAPH_MADE) return false;
    target->package = new_package;
    target->kind = old_target->kind;
    if (!keep_parts(maker, target, old_target) || !keep_uses(maker, target, old_target)) return false;
    if (!keep_settings(maker, target, old_target) || !buildgraph_declare_target(maker, target)) return false;
    maker->graph->target_count++;
    maker->graph->packages[new_package].target_count++;
    return true;
}

bool buildgraph_keep_package(buildgraph_maker *maker, uint32_t old_package, uint32_t new_package) {
    const buildgraph_package *from = &maker->old->packages[old_package];
    for (uint32_t offset = 0; offset < from->target_count; offset++) {
        if (!keep_one_target(maker, new_package, &maker->old->targets[from->first_target + offset])) return false;
    }
    return true;
}

static bool is_part_arg(const buckread_target *raw, const buckread_argument *arg) {
    if (arg->field == BUCKREAD_SRCS || arg->field == BUCKREAD_HEADERS) return true;
    return raw->kind == BUCKREAD_EMBED && core_str_eq(arg->name, core_str_from_cstr("src"));
}

static bool is_use_arg(const buckread_argument *arg) {
    return arg->field == BUCKREAD_DEPS || arg->field == BUCKREAD_EXPORTED_DEPS;
}

static bool is_setting_arg(const buckread_target *raw, const buckread_argument *arg) {
    if (is_part_arg(raw, arg) || is_use_arg(arg)) return false;
    return !core_str_eq(arg->name, core_str_from_cstr("name"));
}

typedef enum raw_pass { PASS_PARTS, PASS_USES, PASS_SETTINGS } raw_pass;

static bool add_raw_arg_items(buildgraph_maker *maker, buildgraph_target *target, const buckread_argument *arg,
                              raw_pass pass) {
    for (uint32_t index = 0; index < arg->item_count; index++) {
        const buckread_item *item = &maker->work->items[arg->first_item + index];
        if (pass == PASS_PARTS) {
            uint32_t field = arg->field == BUCKREAD_HEADERS ? BUCKREAD_HEADERS : BUCKREAD_SRCS;
            if (!add_part(maker, target, item, field)) return false;
        } else if (pass == PASS_USES) {
            uint32_t exported = arg->field == BUCKREAD_EXPORTED_DEPS ? 1u : 0u;
            if (!add_use(maker, target, item, exported)) return false;
        } else if (!add_setting(maker, target, arg->name, item)) {
            return false;
        }
    }
    return true;
}

static bool add_raw_pass(buildgraph_maker *maker, buildgraph_target *target, const buckread_target *raw, raw_pass pass) {
    for (uint32_t offset = 0; offset < raw->argument_count; offset++) {
        const buckread_argument *arg = &maker->work->arguments[raw->first_argument + offset];
        bool wanted = pass == PASS_PARTS ? is_part_arg(raw, arg) : (pass == PASS_USES ? is_use_arg(arg) : is_setting_arg(raw, arg));
        if (wanted && !add_raw_arg_items(maker, target, arg, pass)) return false;
    }
    return true;
}

static bool fill_raw_rows(buildgraph_maker *maker, buildgraph_target *target, const buckread_target *raw) {
    target->first_part = maker->graph->part_count;
    if (!add_raw_pass(maker, target, raw, PASS_PARTS)) return false;
    target->first_use = maker->graph->use_count;
    if (!add_raw_pass(maker, target, raw, PASS_USES)) return false;
    target->first_setting = maker->graph->setting_count;
    return add_raw_pass(maker, target, raw, PASS_SETTINGS) && buildgraph_declare_target(maker, target);
}

static bool add_raw_target(buildgraph_maker *maker, uint32_t package_index, const buckread_target *raw,
                           core_str_t buck_path) {
    buildgraph_target *target;
    if (buildgraph_bad_name(raw->name)) return buildgraph_refuse(maker, BUILDGRAPH_BAD_PACKAGE, buck_path);
    if (maker->graph->target_count >= BUILDGRAPH_TARGETS) return buildgraph_refuse(maker, BUILDGRAPH_FULL, buck_path);
    target = &maker->graph->targets[maker->graph->target_count];
    target->name = buildgraph_put_text(maker, raw->name);
    if (maker->answer.code != BUILDGRAPH_MADE) return false;
    target->package = package_index;
    target->kind = (uint32_t)raw->kind;
    if (!fill_raw_rows(maker, target, raw)) return false;
    maker->graph->target_count++;
    maker->graph->packages[package_index].target_count++;
    return true;
}

static void sort_raw_targets(buildgraph_maker *maker, uint32_t count) {
    uint32_t *order = maker->work->order;
    for (uint32_t index = 0; index < count; index++) order[index] = index;
    for (uint32_t index = 1; index < count; index++) {
        uint32_t held = order[index];
        core_str_t name = maker->work->targets[held].name;
        uint32_t place = index;
        while (place > 0 && buildgraph_compare(maker->work->targets[order[place - 1u]].name, name) == BUILDGRAPH_BEHIND) {
            order[place] = order[place - 1u];
            place--;
        }
        order[place] = held;
    }
}

static bool add_sorted_targets(buildgraph_maker *maker, uint32_t package_index, uint32_t count, core_str_t buck_path) {
    sort_raw_targets(maker, count);
    for (uint32_t index = 0; index < count; index++) {
        if (!add_raw_target(maker, package_index, &maker->work->targets[maker->work->order[index]], buck_path)) {
            return false;
        }
    }
    return true;
}

static bool read_one_package(buildgraph_maker *maker, uint32_t package_index, core_str_t buck_path, core_str_t folder) {
    core_str_t text = {0};
    buckread_memory memory = {maker->work->targets, maker->work->arguments, maker->work->items, maker->work->names,
                              BUCKREAD_TARGETS, BUILDGRAPH_ARGUMENTS, BUILDGRAPH_ITEMS, BUILDGRAPH_NAMES};
    buckread_answer said;
    if (maker->source->read == NULL || !maker->source->read(maker->source->context, buck_path, &text)) {
        return buildgraph_refuse(maker, BUILDGRAPH_GONE, buck_path);
    }
    maker->answer.read++;
    said = buckread_read(text, folder, &memory);
    if (said.code != BUCKREAD_READ) {
        maker->answer.said = said;
        return buildgraph_refuse(maker, BUILDGRAPH_BAD_PACKAGE, buck_path);
    }
    return add_sorted_targets(maker, package_index, said.targets, buck_path);
}

static void sort_package_files(buildgraph_maker *maker, uint32_t count) {
    uint32_t *line = maker->work->line;
    for (uint32_t index = 1; index < count; index++) {
        uint32_t held = line[index];
        core_str_t folder = buildgraph_folder_of(buildgraph_text(maker->graph, maker->graph->files[held].path));
        uint32_t place = index;
        while (place > 0) {
            core_str_t prev = buildgraph_folder_of(buildgraph_text(maker->graph, maker->graph->files[line[place - 1u]].path));
            if (buildgraph_label_order(prev, folder) != BUILDGRAPH_BEHIND) break;
            line[place] = line[place - 1u];
            place--;
        }
        line[place] = held;
    }
}

static bool can_keep_package(const buildgraph_maker *maker, uint32_t file_index, uint32_t *old_package) {
    core_str_t buck_path = maker->source->files[file_index].path;
    core_str_t folder = buildgraph_folder_of(buck_path);
    uint32_t old_file;
    if (maker->old == NULL) return false;
    *old_package = buildgraph_package_at(maker->old, folder);
    old_file = buildgraph_file_at(maker->old, buck_path);
    if (*old_package == BUILDGRAPH_NONE || old_file == BUILDGRAPH_NONE) return false;
    return memcmp(maker->old->files[old_file].content.bytes, maker->graph->files[file_index].content.bytes,
                  BUILDGRAPH_DIGEST_BYTES) == 0;
}

static bool load_package(buildgraph_maker *maker, uint32_t package_index, uint32_t file_index) {
    buildgraph *graph = maker->graph;
    core_str_t buck_path = maker->source->files[file_index].path;
    core_str_t folder = buildgraph_folder_of(buck_path);
    uint32_t old_package = BUILDGRAPH_NONE;
    buildgraph_package *package = &graph->packages[package_index];
    if (buildgraph_bad_name(folder)) return buildgraph_refuse(maker, BUILDGRAPH_BAD_PACKAGE, buck_path);
    package->path = buildgraph_put_text(maker, folder);
    if (maker->answer.code != BUILDGRAPH_MADE) return false;
    package->first_target = graph->target_count;
    package->target_count = 0u;
    graph->package_count++;
    if (can_keep_package(maker, file_index, &old_package)) {
        return buildgraph_keep_package(maker, old_package, package_index);
    }
    return read_one_package(maker, package_index, buck_path, folder);
}

bool buildgraph_read_packages(buildgraph_maker *maker) {
    buildgraph *graph = maker->graph;
    uint32_t count = 0;
    for (uint32_t index = 0; index < graph->file_count; index++) {
        core_str_t path = maker->source->files[index].path;
        if (!buildgraph_is_buck(path)) continue;
        if (count >= BUILDGRAPH_PACKAGES) return buildgraph_refuse(maker, BUILDGRAPH_FULL, path);
        maker->work->line[count] = index;
        count++;
    }
    sort_package_files(maker, count);
    for (uint32_t index = 0; index < count; index++) {
        if (!load_package(maker, index, maker->work->line[index])) return false;
    }
    return true;
}
