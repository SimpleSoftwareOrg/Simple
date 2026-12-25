#include <string.h>

#include "tools/design/check/src/designcheck_internal.h"

static bool finish_buf(const core_buf_t *into) {
    return !core_buf_overflow(into);
}

bool designcheck_write_error(const designcheck_state *state, core_buf_t *into) {
    if (state == NULL || into == NULL || state->error_count == 0u) return false;
    designcheck_put_safe(into, state->error.file);
    core_buf_put_char(into, ':');
    core_buf_put_u64(into, state->error.line);
    core_buf_put_str(into, core_str_from_cstr(": "));
    core_buf_put_str(into, core_str_from_cstr(state->error.rule != NULL ? state->error.rule : "error"));
    core_buf_put_str(into, core_str_from_cstr(": "));
    designcheck_put_safe(into, core_str_from_cstr(state->error.message));
    core_buf_put_char(into, '\n');
    return finish_buf(into);
}

static void put_summary(const designcheck_state *state, core_buf_t *into) {
    core_buf_put_str(into, core_str_from_cstr("parts: "));
    core_buf_put_u64(into, state->summary.parts);
    core_buf_put_str(into, core_str_from_cstr("\nevents: "));
    core_buf_put_u64(into, state->summary.events);
    core_buf_put_str(into, core_str_from_cstr("\nexamples: "));
    core_buf_put_u64(into, state->summary.examples);
    core_buf_put_str(into, core_str_from_cstr("\nrules_without_example: "));
    core_buf_put_u64(into, state->summary.rules_without_example);
    core_buf_put_str(into, core_str_from_cstr("\nmodules_without_example: "));
    core_buf_put_u64(into, state->summary.modules_without_example);
    core_buf_put_char(into, '\n');
    if (designcheck_not_shown(state) == 0u) return;
    core_buf_put_str(into, core_str_from_cstr("findings_not_shown: "));
    core_buf_put_u64(into, designcheck_not_shown(state));
    core_buf_put_char(into, '\n');
}

bool designcheck_write_plain(const designcheck_state *state, core_buf_t *into) {
    if (state == NULL || into == NULL) return false;
    uint32_t shown = state->finding_count < DESIGNCHECK_FINDINGS ? state->finding_count : DESIGNCHECK_FINDINGS;
    for (uint32_t index = 0; index < shown; index++) {
        const designcheck_finding *finding = &state->findings[index];
        designcheck_put_safe(into, finding->file);
        core_buf_put_char(into, ':');
        core_buf_put_u64(into, finding->line);
        core_buf_put_str(into, core_str_from_cstr(": "));
        core_buf_put_str(into, core_str_from_cstr(finding->rule));
        core_buf_put_str(into, core_str_from_cstr(": "));
        designcheck_put_safe(into, core_str_from_cstr(finding->message));
        core_buf_put_char(into, '\n');
    }
    put_summary(state, into);
    return finish_buf(into);
}

static void put_json_finding(const designcheck_finding *finding, core_buf_t *into) {
    core_buf_put_str(into, core_str_from_cstr("{\"file\":"));
    designcheck_put_json_str(into, finding->file);
    core_buf_put_str(into, core_str_from_cstr(",\"line\":"));
    core_buf_put_u64(into, finding->line);
    core_buf_put_str(into, core_str_from_cstr(",\"rule\":"));
    designcheck_put_json_str(into, core_str_from_cstr(finding->rule));
    core_buf_put_str(into, core_str_from_cstr(",\"message\":"));
    designcheck_put_json_str(into, core_str_from_cstr(finding->message));
    core_buf_put_str(into, core_str_from_cstr("}\n"));
}

bool designcheck_write_json(const designcheck_state *state, core_buf_t *into) {
    if (state == NULL || into == NULL) return false;
    uint32_t shown = state->finding_count < DESIGNCHECK_FINDINGS ? state->finding_count : DESIGNCHECK_FINDINGS;
    for (uint32_t index = 0; index < shown; index++) put_json_finding(&state->findings[index], into);
    if (designcheck_not_shown(state) > 0u) {
        core_buf_put_str(into, core_str_from_cstr("{\"not_shown\":"));
        core_buf_put_u64(into, designcheck_not_shown(state));
        core_buf_put_str(into, core_str_from_cstr("}\n"));
    }
    return finish_buf(into);
}

static void put_rule_examples(const designcheck_state *state, uint32_t rule_index, core_buf_t *into) {
    bool first = true;
    for (uint32_t index = 0; index < state->example_count; index++) {
        if (state->examples[index].rule_index != rule_index) continue;
        if (!first) core_buf_put_char(into, ',');
        designcheck_put_json_str(into, state->examples[index].code);
        first = false;
    }
}

static void put_one_rule(const designcheck_state *state, uint32_t index, core_buf_t *into) {
    const designcheck_rule_info *rule = &state->rules[index];
    const designcheck_file_info *finfo = &state->files[rule->file_index];
    core_buf_put_str(into, core_str_from_cstr("{\"file\":"));
    designcheck_put_json_str(into, finfo->filename);
    core_buf_put_str(into, core_str_from_cstr(",\"part\":"));
    designcheck_put_json_str(into, finfo->name);
    core_buf_put_str(into, core_str_from_cstr(",\"line\":"));
    core_buf_put_u64(into, rule->line);
    core_buf_put_str(into, core_str_from_cstr(",\"rule\":"));
    designcheck_put_json_str(into, rule->code);
    core_buf_put_str(into, core_str_from_cstr(",\"text\":"));
    designcheck_put_json_str(into, rule->text);
    core_buf_put_str(into, core_str_from_cstr(",\"examples\":["));
    put_rule_examples(state, index, into);
    core_buf_put_str(into, core_str_from_cstr("]}\n"));
}

bool designcheck_write_rules(const designcheck_state *state, core_buf_t *into) {
    if (state == NULL || into == NULL) return false;
    for (uint32_t index = 0; index < state->rule_count; index++) put_one_rule(state, index, into);
    return finish_buf(into);
}

static bool part_less(const designcheck_state *state, uint32_t left, uint32_t right) {
    core_str_t lname = state->files[state->part_files[left]].name;
    core_str_t rname = state->files[state->part_files[right]].name;
    size_t limit = lname.len < rname.len ? lname.len : rname.len;
    int cmp = limit > 0u ? memcmp(lname.ptr, rname.ptr, limit) : 0;
    return cmp != 0 ? cmp < 0 : lname.len < rname.len;
}

static uint32_t pick_next_part(const designcheck_state *state) {
    uint32_t best = DESIGNFIT_NONE;
    for (uint32_t part = 0; part < state->part_count; part++) {
        uint32_t parent = state->parts[part].parent;
        if (state->scratch.placed[part]) continue;
        if (parent != DESIGNFIT_NONE && !state->scratch.placed[parent]) continue;
        if (best == DESIGNFIT_NONE || part_less(state, part, best)) best = part;
    }
    return best;
}

static uint32_t pick_early_part(const designcheck_state *state) {
    uint32_t early = DESIGNFIT_NONE;
    for (uint32_t part = 0; part < state->part_count; part++) {
        const designcheck_file_info *info = &state->files[state->part_files[part]];
        if (!state->last_level[part] || info->risk != DESIGNFORM_RISK_HIGH) continue;
        if (early == DESIGNFIT_NONE || part_less(state, part, early)) early = part;
    }
    return early;
}

void designcheck_compute_tree_order(designcheck_state *state) {
    uint32_t count = 0u;
    uint32_t max_depth = 0u;
    memset(state->scratch.placed, 0, sizeof state->scratch.placed);
    for (uint32_t round = 0; round < state->part_count; round++) {
        uint32_t best = pick_next_part(state);
        if (best == DESIGNFIT_NONE) break;
        state->scratch.placed[best] = true;
        uint32_t parent = state->parts[best].parent;
        uint32_t depth = parent == DESIGNFIT_NONE ? 0u : state->part_depth[parent] + 1u;
        state->part_depth[best] = depth;
        if (depth > max_depth) max_depth = depth;
        state->tree_order[count++] = best;
    }
    state->tree_order_count = count;
    state->max_depth = max_depth;
    state->early_part = pick_early_part(state);
    state->has_tree_order = state->part_count > 0u && count == state->part_count && !state->has_cycle;
}

static void put_part_line(const designcheck_state *state, uint32_t part, core_buf_t *into) {
    const designcheck_file_info *info = &state->files[state->part_files[part]];
    uint32_t parent = state->parts[part].parent;
    core_buf_put_str(into, core_str_from_cstr("part "));
    designcheck_put_safe(into, info->name);
    core_buf_put_char(into, ' ');
    designcheck_put_hex(into, info->hash);
    core_buf_put_str(into, core_str_from_cstr(" parent "));
    designcheck_put_safe(into, parent == DESIGNFIT_NONE ? core_str_from_cstr("none") : state->files[state->part_files[parent]].name);
    core_buf_put_str(into, info->risk == DESIGNFORM_RISK_HIGH ? core_str_from_cstr(" risk high") : core_str_from_cstr(" risk low"));
    core_buf_put_str(into, info->outside != 0u ? core_str_from_cstr(" outside yes") : core_str_from_cstr(" outside no"));
    core_buf_put_str(into, info->screen != 0u ? core_str_from_cstr(" screen yes") : core_str_from_cstr(" screen no"));
    core_buf_put_str(into, info->skeleton != 0u ? core_str_from_cstr(" skeleton yes") : core_str_from_cstr(" skeleton no"));
    core_buf_put_str(into, core_str_from_cstr(" goal "));
    designcheck_put_safe(into, info->goal);
    core_buf_put_char(into, '\n');
}

static uint32_t count_roots(const designcheck_state *state) {
    uint32_t roots = 0u;
    for (uint32_t part = 0; part < state->part_count; part++) {
        if (state->parts[part].parent == DESIGNFIT_NONE) roots++;
    }
    return roots;
}

static void put_tree_header(const designcheck_state *state, core_buf_t *into) {
    const designcheck_file_info *root = &state->files[state->part_files[state->tree_order[0]]];
    core_buf_put_str(into, core_str_from_cstr("form 1\nkind tree\nname "));
    designcheck_put_safe(into, root->name);
    core_buf_put_str(into, core_str_from_cstr("\ngoal "));
    designcheck_put_safe(into, root->goal);
    core_buf_put_str(into, core_str_from_cstr("\nfrom "));
    designcheck_put_hex(into, state->tree_hash);
    core_buf_put_str(into, core_str_from_cstr("\none person "));
    if (state->has_one_no) {
        core_buf_put_str(into, core_str_from_cstr("no "));
        designcheck_put_safe(into, state->files[state->one_no_file].one_reason);
    } else {
        core_buf_put_str(into, core_str_from_cstr("yes"));
    }
    core_buf_put_char(into, '\n');
}

static uint32_t find_second_root(const designcheck_state *state) {
    uint32_t seen = 0u;
    for (uint32_t index = 0; index < state->tree_order_count; index++) {
        uint32_t part = state->tree_order[index];
        if (state->parts[part].parent != DESIGNFIT_NONE) continue;
        seen++;
        if (seen == 2u) return part;
    }
    return DESIGNFIT_NONE;
}

static bool write_notice(core_buf_t *into, designcheck_place where, const char *rule, const char *message) {
    designcheck_put_safe(into, where.file);
    core_buf_put_char(into, ':');
    core_buf_put_u64(into, where.line);
    core_buf_put_str(into, core_str_from_cstr(": "));
    core_buf_put_str(into, core_str_from_cstr(rule));
    core_buf_put_str(into, core_str_from_cstr(": "));
    core_buf_put_str(into, core_str_from_cstr(message));
    core_buf_put_char(into, '\n');
    return finish_buf(into);
}

bool designcheck_write_tree(const designcheck_state *state, core_buf_t *into) {
    if (state == NULL || into == NULL || state->finding_count > 0u || !state->has_tree_order) return false;
    if (count_roots(state) != 1u) return false;
    size_t before = core_buf_len(into);
    put_tree_header(state, into);
    for (uint32_t index = 0; index < state->tree_order_count; index++) put_part_line(state, state->tree_order[index], into);
    if (core_buf_len(into) - before > DESIGNFORM_BYTES) {
        core_buf_truncate(into, before);
        return false;
    }
    return finish_buf(into);
}

static bool write_no_design_notice(const designcheck_state *state, bool for_tree, core_buf_t *into) {
    designcheck_place where = {core_str_from_cstr("."), 0u};
    if (state->file_count > 0u) {
        where.file = state->files[0].filename;
        where.line = state->files[0].name_line > 0u ? state->files[0].name_line : 1u;
    }
    return write_notice(into, where, "no_design", for_tree ? "no design file for --tree" : "no design file for --order");
}

static bool write_multi_root_notice(const designcheck_state *state, core_buf_t *into) {
    uint32_t second = find_second_root(state);
    designcheck_place where = {core_str_from_cstr("."), 0u};
    if (second != DESIGNFIT_NONE) {
        where.file = state->files[state->part_files[second]].filename;
        where.line = state->files[state->part_files[second]].name_line;
    }
    return write_notice(into, where, "multiple_roots", "tree output requires exactly one root design");
}

bool designcheck_write_tree_error(const designcheck_state *state, bool for_tree, core_buf_t *into) {
    if (state == NULL || into == NULL || state->finding_count > 0u) return false;
    if (state->part_count == 0u) return write_no_design_notice(state, for_tree, into);
    if (for_tree && count_roots(state) > 1u) return write_multi_root_notice(state, into);
    if (!state->has_tree_order) return write_notice(into, (designcheck_place){core_str_from_cstr("."), 0u}, "no_tree", "cannot order design parts");
    return false;
}

static void put_order_level(const designcheck_state *state, uint32_t level, core_buf_t *into) {
    for (uint32_t index = 0; index < state->tree_order_count; index++) {
        uint32_t part = state->tree_order[index];
        if (state->part_depth[part] != level) continue;
        const designcheck_file_info *info = &state->files[state->part_files[part]];
        core_buf_put_str(into, core_str_from_cstr("level "));
        core_buf_put_u64(into, level);
        core_buf_put_char(into, ' ');
        designcheck_put_safe(into, info->name);
        core_buf_put_str(into, info->risk == DESIGNFORM_RISK_HIGH ? core_str_from_cstr(" high") : core_str_from_cstr(" low"));
        core_buf_put_str(into, part == state->early_part ? core_str_from_cstr(" early\n") : core_str_from_cstr("\n"));
    }
}

bool designcheck_write_order(const designcheck_state *state, core_buf_t *into) {
    if (state == NULL || into == NULL || !state->has_tree_order) return false;
    if (state->early_part != DESIGNFIT_NONE) {
        core_buf_put_str(into, core_str_from_cstr("early "));
        designcheck_put_safe(into, state->files[state->part_files[state->early_part]].name);
        core_buf_put_char(into, '\n');
    }
    for (uint32_t step = 0; step <= state->max_depth; step++) put_order_level(state, state->max_depth - step, into);
    return finish_buf(into);
}
