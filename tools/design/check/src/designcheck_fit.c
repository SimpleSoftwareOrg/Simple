#include "tools/design/check/src/designcheck_internal.h"

typedef struct fit_names {
    core_str_t event;
    core_str_t partner;
    core_str_t part;
} fit_names;

static core_str_t part_name(const designcheck_state *state, uint32_t part) {
    return part == DESIGNFIT_NONE ? (core_str_t){0} : state->files[state->part_files[part]].name;
}

static const char *say_partner(const designcheck_state *state, const designfit_finding *finding) {
    bool comes = finding->rule == DESIGNFIT_NO_SENDER;
    uint32_t parent = state->parts[finding->part].parent;
    if (finding->other == DESIGNFIT_NONE) {
        return comes ? "the event @e comes in here from @p, but the folder has no part @p"
                     : "the event @e goes out here to @p, but the folder has no part @p";
    }
    if (finding->other != parent && state->parts[finding->other].parent != parent) {
        return comes ? "the event @e comes in here from @p, which is neither the parent of @a nor a part beside it"
                     : "the event @e goes out here to @p, which is neither the parent of @a nor a part beside it";
    }
    return comes ? "the event @e comes in here from @p, but @p does not send it here"
                 : "the event @e goes out here to @p, but @p does not take it from here";
}

static const char *say_sender(const designfit_finding *finding, const designcheck_line_ref *row) {
    if (finding->rule == DESIGNFIT_NO_CHILD_SENDS && row != NULL && row->way == (uint8_t)DESIGNFIT_RECORDED) {
        return "the event @e is recorded here, but no part below @a records it or sends it to @a";
    }
    if (finding->rule == DESIGNFIT_SECOND_SENDER && finding->other == DESIGNFIT_NONE) {
        return "the event @e is sent here, but it also comes in from outside";
    }
    return designcheck_say_fit(finding->rule).text;
}

static const char *say_finding(const designcheck_state *state, const designfit_finding *finding, const designcheck_line_ref *row) {
    if (finding->rule == DESIGNFIT_NO_SENDER || finding->rule == DESIGNFIT_NO_RECEIVER) return say_partner(state, finding);
    if (finding->rule == DESIGNFIT_EMPTY && !state->parts[finding->part].last && state->last_level[finding->part]) {
        return "the part @a has neither a module nor a child in this folder";
    }
    return say_sender(finding, row);
}

static void put_named(core_buf_t *into, const char *text, const fit_names *names) {
    for (size_t index = 0; text[index] != '\0'; index++) {
        if (text[index] != '@') {
            core_buf_put_char(into, text[index]);
            continue;
        }
        index++;
        if (text[index] == 'e') core_buf_put_str(into, names->event);
        else core_buf_put_str(into, text[index] == 'p' ? names->partner : names->part);
    }
}

static void record_fit(designcheck_state *state, const designfit_finding *finding, const designcheck_line_ref *row) {
    core_buf_t msg;
    if (!core_buf_init(&msg, state->scratch.work_text, sizeof state->scratch.work_text)) return;
    fit_names names = {.partner = part_name(state, finding->other), .part = part_name(state, finding->part)};
    if (finding->event != DESIGNFIT_NONE) names.event = state->events[finding->event];
    if (finding->other == DESIGNFIT_NONE && row != NULL) names.partner = row->partner_name;
    put_named(&msg, say_finding(state, finding, row), &names);
    if (finding->rule == DESIGNFIT_OWN_ANCESTOR) state->has_cycle = true;
    designcheck_add_finding(state, designcheck_place_of(state, finding, row), designcheck_say_fit(finding->rule).rule, core_buf_str(&msg));
}

static bool is_same(const designfit_finding *left, const designfit_finding *right) {
    return left->rule == right->rule && left->part == right->part && left->event == right->event && left->other == right->other;
}

static void record_report(designcheck_state *state, const designfit_report *report) {
    uint32_t shown = report->count < DESIGNFIT_FINDINGS ? report->count : DESIGNFIT_FINDINGS;
    uint32_t before = 0u;
    state->fit_cut = report->count - shown;
    for (uint32_t index = 0; index < shown; index++) {
        const designfit_finding *finding = &report->findings[index];
        before = index > 0u && is_same(finding, &report->findings[index - 1u]) ? before + 1u : 0u;
        record_fit(state, finding, designcheck_find_row(state, finding, before));
    }
}

static void record_merged(designcheck_state *state) {
    for (uint32_t index = 0; index < state->line_count; index++) {
        const designcheck_line_ref *row = &state->line_refs[index];
        if (!row->merged || state->parts[row->part].parent == DESIGNFIT_NONE) continue;
        designfit_rule rule = row->way == (uint8_t)DESIGNFIT_IN ? DESIGNFIT_NO_SENDER : DESIGNFIT_NO_RECEIVER;
        designfit_finding finding = {rule, row->part, row->event, DESIGNFIT_NONE};
        record_fit(state, &finding, row);
    }
}

void designcheck_check_fit(designcheck_state *state, const designfit_tree *tree) {
    designfit_report *report = &state->scratch.fit_report;
    if (!designfit_check(tree, &state->scratch.fit_room, report)) {
        designcheck_add_finding_text(state, (designcheck_place){core_str_from_cstr("."), 0u}, "invalid_tree", "design tree could not be checked");
        return;
    }
    record_report(state, report);
    if (!state->has_cycle) record_merged(state);
}
