#include <string.h>

#include "lib/ds/designpath/src/designpath_internal.h"

static void add_name(designpath_names *names, uint32_t name) {
    uint32_t place = names->count < DESIGNPATH_NAMED ? names->count : DESIGNPATH_NAMED;
    names->count++;
    for (; place > 0 && names->named[place - 1u] > name; place--) {
        if (place < DESIGNPATH_NAMED) names->named[place] = names->named[place - 1u];
    }
    if (place < DESIGNPATH_NAMED) names->named[place] = name;
}

static bool has_rule(const designpath_set *set, uint32_t rule, uint32_t count) {
    for (uint32_t place = 0; place < count; place++) {
        if (set->rules[place] == rule) return true;
    }
    return false;
}

static bool has_example(const designpath_set *set, uint32_t rule) {
    for (uint32_t place = 0; place < set->example_count; place++) {
        if (set->examples[place].rule == rule) return true;
    }
    return false;
}

static bool counts_valid(const designpath_set *set) {
    if (set == NULL || set->example_count > DESIGNPATH_EXAMPLES || set->rule_count > DESIGNPATH_RULES) return false;
    return (set->examples != NULL || set->example_count == 0) && (set->rules != NULL || set->rule_count == 0);
}

static bool set_valid(const designpath_set *set) {
    if (!counts_valid(set)) return false;
    for (uint32_t place = 0; place < set->rule_count; place++) {
        if (has_rule(set, set->rules[place], place)) return false;
    }
    for (uint32_t place = 0; place < set->example_count; place++) {
        if (!designpath_example_valid(&set->examples[place]) || !has_rule(set, set->examples[place].rule, set->rule_count)) return false;
    }
    return true;
}

static bool only_sends(const designfit_tree *tree, uint32_t part, uint32_t now) {
    bool sends = false;
    for (uint32_t place = 0; place < tree->line_count; place++) {
        const designfit_line *line = &tree->lines[place];
        if (line->part != part) continue;
        if (line->way == DESIGNFIT_IN) return false;
        if (line->event == now) sends = true;
    }
    return sends;
}

static void pass(const designfit_tree *tree, uint32_t now, const designpath_room *room, bool passed[DESIGNFIT_PARTS]) {
    for (uint32_t stop = 1; stop < room->stop_count; stop++) passed[room->stops[stop].part] = true;
    for (uint32_t part = 0; part < tree->part_count; part++) {
        if (only_sends(tree, part, now)) passed[part] = true;
    }
}

static void add_modules(const designfit_tree *tree, const bool passed[DESIGNFIT_PARTS], designpath_names *modules) {
    for (uint32_t part = 0; part < tree->part_count; part++) {
        if (!passed[part] && designpath_is_module(tree, part)) add_name(modules, tree->parts[part].name);
    }
}

static void add_rules(const designpath_set *set, designpath_names *rules) {
    for (uint32_t place = 0; place < set->rule_count; place++) {
        if (!has_example(set, set->rules[place])) add_name(rules, set->rules[place]);
    }
}

bool designpath_find_gaps(const designpath_design *design, const designpath_set *set, designpath_room *room, designpath_gaps *gaps) {
    bool passed[DESIGNFIT_PARTS] = {false};
    if (gaps == NULL) return false;
    memset(gaps, 0, sizeof *gaps);
    if (room == NULL || !designpath_design_valid(design) || !set_valid(set)) return false;
    for (uint32_t place = 0; place < set->example_count; place++) {
        designpath_verdict verdict = designpath_walk(design, &set->examples[place], room);
        if (verdict == DESIGNPATH_UNKNOWN || verdict == DESIGNPATH_UNFINISHED) gaps->left_out++;
        else pass(design->tree, designpath_event_now(&set->examples[place]), room, passed);
    }
    add_modules(design->tree, passed, &gaps->modules);
    add_rules(set, &gaps->rules);
    return true;
}
