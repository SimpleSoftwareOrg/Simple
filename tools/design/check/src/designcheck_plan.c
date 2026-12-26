#include "tools/design/check/src/designcheck_internal.h"

static uint32_t plan_line_to_file_line(const designcheck_file_info *info, uint32_t plan_line) {
    if (plan_line >= 1u && plan_line <= info->release_count) return info->release_lines[plan_line - 1u];
    return info->release_count > 0u ? info->release_lines[0] : 1u;
}

static bool join_release_lines(designcheck_state *state, const designcheck_file_info *info, core_str_t *joined) {
    core_buf_t buf;
    if (!core_buf_init(&buf, state->scratch.release_buf, sizeof state->scratch.release_buf)) return false;
    for (uint32_t index = 0; index < info->release_count; index++) {
        core_buf_put_str(&buf, info->release_text[index]);
        core_buf_put_char(&buf, '\n');
    }
    if (core_buf_overflow(&buf)) return false;
    *joined = core_buf_str(&buf);
    return true;
}

static void record_plan_finding(designcheck_state *state, const designcheck_file_info *info, const relplan_refusal *why) {
    core_buf_t msg;
    designcheck_said said = designcheck_say_plan(why->reason);
    uint32_t file_line = plan_line_to_file_line(info, why->line);
    if (!core_buf_init(&msg, state->scratch.work_text, sizeof state->scratch.work_text)) return;
    core_buf_put_str(&msg, core_str_from_cstr(said.text));
    if (why->word.len > 0u && why->word.len <= DESIGNFORM_NAME_BYTES) {
        core_buf_put_str(&msg, core_str_from_cstr(": "));
        designcheck_put_safe(&msg, why->word);
    }
    designcheck_add_finding(state, (designcheck_place){info->filename, file_line}, said.rule, core_buf_str(&msg));
}

static void check_one_plan(designcheck_state *state, uint32_t file_index, const designcheck_options *options) {
    const designcheck_file_info *info = &state->files[file_index];
    if (info->kind != DESIGNFORM_ANALYSIS || info->release_count == 0u) return;
    core_str_t joined = {0};
    if (!join_release_lines(state, info, &joined)) {
        designcheck_add_finding_text(state, (designcheck_place){info->filename, info->release_lines[0]}, "plan_bad_size",
                                     "release lines exceed limit");
        return;
    }
    const char *start = info->one_answer == DESIGNFORM_NO ? "step shadow\nstep copy\n" : "step shadow\nstep person\n";
    relplan_request request = {.way = RELPLAN_FILE, .beginning = core_str_from_cstr(start), .lines = joined};
    relplan_refusal why = {0};
    if (!relplan_after(&request, &state->scratch.plan, &why)) {
        record_plan_finding(state, info, &why);
        return;
    }
    relplan_names names = {.names = options != NULL ? options->figures : NULL, .count = options != NULL ? options->figure_count : 0u};
    if (!relplan_check(&state->scratch.plan, &names, &why)) record_plan_finding(state, info, &why);
}

void designcheck_check_plans(designcheck_state *state, const designcheck_options *options) {
    for (uint32_t index = 0; index < state->file_count; index++) check_one_plan(state, index, options);
}
