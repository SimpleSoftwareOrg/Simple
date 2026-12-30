#include "tools/screenparts/src/screenparts_internal.h"

static const json_value_t *write_read(const screenparts_job *job, core_arena_t *arena, core_str_t text, const char *name) {
    const json_value_t *root = NULL;
    if (json_parse(arena, text, NULL, (json_output_t){&root, NULL}) == JSON_OK && json_type(root) == JSON_OBJECT) return root;
    screenparts_fail(job, core_str_from_cstr(name), (core_str_t){0}, "is no JSON object, or is too long");
    return NULL;
}

bool screenparts_write(const screenparts_input *input, core_buf_t *source, core_buf_t *fault) {
    screenparts_job job = {.source = source, .fault = fault};
    job.basic = write_read(&job, input->arena, input->basic, "basic schema");
    job.extra = write_read(&job, input->arena, input->extra, "extra schema");
    job.form = write_read(&job, input->arena, input->form, "form schema");
    job.chart = write_read(&job, input->arena, input->chart, "chart schema");
    job.selection = write_read(&job, input->arena, input->selection, "selection");
    if (job.basic == NULL || job.extra == NULL || job.form == NULL || job.chart == NULL || job.selection == NULL) return false;
    return screenparts_icons_known(&job) && screenparts_print(&job);
}
