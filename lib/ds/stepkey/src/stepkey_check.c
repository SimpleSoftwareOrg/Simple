#include <string.h>

#include "lib/ds/stepkey/src/stepkey_internal.h"

static const core_str_t zero_byte = {"\0", 1};
static const core_str_t equal_sign = {"=", 1};

static bool is_named(const stepkey_digest *digest) {
    static const stepkey_digest nothing;
    return memcmp(digest->bytes, nothing.bytes, sizeof nothing.bytes) != 0;
}

static bool is_limited(const boxargs_limits *limits) {
    return limits->cpu_ms != 0 && limits->wall_ms != 0 && limits->memory_bytes != 0 && limits->processes != 0 &&
           limits->open_files != 0;
}

static bool is_text(core_str_t text) {
    return core_str_find(text, zero_byte) == CORE_NPOS;
}

static stepkey_refusal single_check(const stepkey_step *step) {
    if (step->form != STEPKEY_FORM) return STEPKEY_OTHER_FORM;
    if (step->kind == 0) return STEPKEY_NO_KIND;
    if (!is_limited(&step->limits)) return STEPKEY_NO_LIMIT;
    return is_named(&step->box) && is_named(&step->tools) ? STEPKEY_FINE : STEPKEY_NO_DIGEST;
}

static stepkey_refusal arguments_check(const stepkey_step *step) {
    for (size_t index = 0; index < step->argument_count; index++) {
        if (!is_text(step->arguments[index])) return STEPKEY_BAD_TEXT;
    }
    return STEPKEY_FINE;
}

static stepkey_refusal environment_check(const stepkey_step *step) {
    stepkey_table table = stepkey_pairs_table(step->environment, step->environment_count);
    for (size_t index = 0; index < step->environment_count; index++) {
        const stepkey_pair *pair = &step->environment[index];
        if (pair->name.len == 0 || core_str_find(pair->name, equal_sign) != CORE_NPOS) return STEPKEY_BAD_NAME;
        if (!is_text(pair->name) || !is_text(pair->value)) return STEPKEY_BAD_TEXT;
    }
    return stepkey_table_check(&table);
}

static stepkey_refusal files_check(stepkey_file *files, size_t count) {
    stepkey_table table = stepkey_files_table(files, count);
    for (size_t index = 0; index < count; index++) {
        const stepkey_file *file = &files[index];
        if (!treerows_path_ok(file->path)) return STEPKEY_BAD_PATH;
        if (file->mode < TREEROWS_PLAIN || file->mode > TREEROWS_LINK) return STEPKEY_BAD_MODE;
        if (!is_named(&file->digest)) return STEPKEY_NO_DIGEST;
    }
    return stepkey_table_check(&table);
}

static stepkey_refusal outputs_check(const stepkey_step *step) {
    stepkey_table table = stepkey_names_table(step->outputs, step->output_count);
    for (size_t index = 0; index < step->output_count; index++) {
        if (!treerows_path_ok(step->outputs[index])) return STEPKEY_BAD_PATH;
    }
    return stepkey_table_check(&table);
}

stepkey_refusal stepkey_check(const stepkey_step *step) {
    stepkey_refusal refusal = single_check(step);
    if (refusal == STEPKEY_FINE) refusal = arguments_check(step);
    if (refusal == STEPKEY_FINE) refusal = environment_check(step);
    if (refusal == STEPKEY_FINE) refusal = files_check(step->inputs, step->input_count);
    return refusal == STEPKEY_FINE ? outputs_check(step) : refusal;
}

stepkey_refusal stepkey_result_check(const stepkey_result *result) {
    if (!is_named(&result->texts)) return STEPKEY_NO_DIGEST;
    return files_check(result->outputs, result->output_count);
}
