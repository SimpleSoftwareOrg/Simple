#include <string.h>

#include "tools/design/check/src/designcheck_internal.h"

static void check_one_person_unknown(designcheck_state *state) {
    for (uint32_t index = 0; index < state->file_count; index++) {
        const designcheck_file_info *info = &state->files[index];
        if (info->one_answer == DESIGNFORM_UNKNOWN) {
            designcheck_add_finding_text(state, (designcheck_place){info->filename, info->one_line}, "one_person_unknown",
                                         "one person must be decided before building");
        }
    }
}

static void record_path_finding(designcheck_state *state, const designcheck_example_info *info, const designpath_answer *answer) {
    const designcheck_file_info *finfo = &state->files[info->file_index];
    const char *rule = "path_stuck";
    const char *text = "example cannot reach an expected event";
    if (answer->verdict == DESIGNPATH_UNKNOWN) {
        rule = "path_unknown";
        text = "example uses an event or field missing from the design";
    } else if (answer->verdict == DESIGNPATH_UNFINISHED) {
        rule = "path_unfinished";
        text = "example exceeded maximum trace steps";
    }
    designcheck_add_finding_text(state, (designcheck_place){finfo->filename, info->line}, rule, text);
}

static void check_paths(designcheck_state *state, const designfit_tree *tree) {
    if (state->has_cycle || state->part_count == 0u) return;
    designpath_design design = {.tree = tree, .fields = state->event_fields, .field_count = state->event_field_count};
    for (uint32_t index = 0; index < state->example_count; index++) {
        designpath_answer *answer = &state->scratch.path_answer;
        if (!designpath_follow(&design, &state->path_examples[index], &state->scratch.path_room, answer)) continue;
        if (answer->verdict != DESIGNPATH_POSSIBLE) record_path_finding(state, &state->examples[index], answer);
    }
    designpath_set set = {
        .examples = state->path_examples,
        .rules = state->rule_ids,
        .example_count = state->example_count,
        .rule_count = state->rule_count,
    };
    if (designpath_find_gaps(&design, &set, &state->scratch.path_room, &state->scratch.path_gaps)) {
        state->summary.modules_without_example = state->scratch.path_gaps.modules.count;
    }
}

static bool is_defined(const designcheck_state *state, uint32_t event) {
    for (uint32_t index = 0; index < state->line_count; index++) {
        if (state->line_refs[index].event == event) return true;
    }
    for (uint32_t index = 0; index < state->draft_count; index++) {
        if (state->drafts[index].event == event) return true;
    }
    return false;
}

static uint32_t count_events(const designcheck_state *state) {
    uint32_t count = 0u;
    for (uint32_t event = 0; event < state->event_count; event++) count += is_defined(state, event) ? 1u : 0u;
    return count;
}

static void fill_summary(designcheck_state *state) {
    uint32_t without = 0u;
    for (uint32_t index = 0; index < state->rule_count; index++) {
        if (!state->rules[index].has_example) without++;
    }
    state->summary.parts = state->part_count;
    state->summary.events = count_events(state);
    state->summary.examples = state->example_count;
    state->summary.rules_without_example = without;
}

void designcheck_run_checks(designcheck_state *state) {
    designfit_tree tree = {
        .parts = state->parts,
        .lines = state->lines,
        .gives = state->gives,
        .part_count = state->part_count,
        .line_count = state->fit_line_count,
        .give_count = state->give_count,
    };
    check_one_person_unknown(state);
    if (state->part_count > 0u) designcheck_check_fit(state, &tree);
    designcheck_compute_tree_order(state);
    check_paths(state, &tree);
    fill_summary(state);
}

void designcheck_reset(designcheck_state *state) {
    memset(state, 0, sizeof *state);
}

int designcheck_run(const designcheck_input_file *files, uint32_t file_count, const designcheck_options *options, designcheck_state *state) {
    if (state == NULL) return 2;
    if (files == NULL && file_count > 0u) {
        designcheck_set_error(state, (designcheck_place){core_str_from_cstr("."), 0u}, "bad_argument", core_str_from_cstr("missing file list"));
        return 2;
    }
    if (!designcheck_load_all(files, file_count, state)) return 2;
    designcheck_resolve_tree(state);
    designcheck_check_plans(state, options);
    designcheck_run_checks(state);
    return state->finding_count > 0u ? 1 : 0;
}
