#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "tools/design/step/src/designstep_internal.h"

void designstep_reset(designstep_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
}

designstep_check designstep_parse_check(const char *word) {
    if (word == NULL) return DESIGNSTEP_CHECK_UNKNOWN;
    if (strcmp(word, "rules") == 0) return DESIGNSTEP_CHECK_RULES;
    if (strcmp(word, "examples") == 0) return DESIGNSTEP_CHECK_EXAMPLES;
    return DESIGNSTEP_CHECK_UNKNOWN;
}

static void put_framed(core_buf_t *into, const char *name, core_str_t data) {
    core_buf_put_str(into, core_str_from_cstr(name));
    core_buf_put_char(into, '\n');
    core_buf_put_u64(into, data.len);
    core_buf_put_char(into, '\n');
    core_buf_put_str(into, data);
    core_buf_put_char(into, '\n');
}

bool designstep_hash_inputs(designstep_state *state, designstep_check check, const designstep_inputs *inputs) {
    core_buf_t buf;
    if (!core_buf_init(&buf, state->hash_buf, sizeof state->hash_buf)) return false;
    put_framed(&buf, "agreed.design", inputs->agreed);
    put_framed(&buf, "result.design", inputs->result);
    if (check == DESIGNSTEP_CHECK_EXAMPLES) put_framed(&buf, "examples.txt", inputs->examples);
    if (core_buf_overflow(&buf)) return false;
    core_str_t framed = core_buf_str(&buf);
    return sha256_of(framed.ptr, framed.len, state->report.input);
}

static bool load_agreed(designstep_state *state, core_str_t text) {
    designform_refusal refusal = {0};
    if (!designform_read(text, &state->agreed, &refusal)) {
        designstep_set_error(&state->error, (designstep_where){"agreed.design", refusal.line},
                             designstep_form_rule(refusal.reason), "agreed.design is not a valid design form");
        return false;
    }
    if (state->agreed.kind != DESIGNFORM_DESIGN && state->agreed.kind != DESIGNFORM_ANALYSIS) {
        designstep_set_error(&state->error, (designstep_where){"agreed.design", 2u}, "bad_kind",
                             "agreed.design must be kind design or analysis");
        return false;
    }
    if (!designform_hash(text, state->agreed_hash)) {
        designstep_set_error(&state->error, (designstep_where){"agreed.design", 0u}, "hash_failed", "cannot hash agreed.design");
        return false;
    }
    return true;
}

static bool load_result(designstep_state *state, core_str_t text) {
    designform_refusal refusal = {0};
    if (!designform_read(text, &state->result, &refusal)) {
        designstep_set_error(&state->error, (designstep_where){"result.design", refusal.line},
                             designstep_form_rule(refusal.reason), "result.design is not a valid result form");
        return false;
    }
    if (state->result.kind != DESIGNFORM_RESULT) {
        designstep_set_error(&state->error, (designstep_where){"result.design", 2u}, "bad_kind",
                             "result.design must be kind result");
        return false;
    }
    return true;
}

int designstep_run(designstep_check check, const designstep_inputs *inputs, designstep_state *state) {
    if (state == NULL || inputs == NULL) return 2;
    if (check != DESIGNSTEP_CHECK_RULES && check != DESIGNSTEP_CHECK_EXAMPLES) {
        designstep_set_error(&state->error, (designstep_where){"check", 0u}, "unknown_check", "not a check of this version");
        return 2;
    }
    if (!load_agreed(state, inputs->agreed) || !load_result(state, inputs->result)) return 2;
    if (!designstep_hash_inputs(state, check, inputs)) {
        designstep_set_error(&state->error, (designstep_where){"input", 0u}, "hash_failed", "cannot hash input files");
        return 2;
    }
    state->report.check = core_str_from_cstr(check == DESIGNSTEP_CHECK_RULES ? "rules" : "examples");
    state->report.tool = core_str_from_cstr("designstep 1");
    state->report.protected_by = CHECKREPORT_PROTECTED_NOT_SAID;
    designstep_check_from(state);
    if (check == DESIGNSTEP_CHECK_RULES) designstep_check_rules(state);
    else designstep_check_examples(state, inputs->examples);
    return 0;
}

int designstep_run_folder(designstep_check check, const char *folder, designstep_state *state) {
    if (state == NULL) return 2;
    if (check != DESIGNSTEP_CHECK_RULES && check != DESIGNSTEP_CHECK_EXAMPLES) {
        designstep_set_error(&state->error, (designstep_where){"check", 0u}, "unknown_check", "not a check of this version");
        return 2;
    }
    if (!designstep_read_file(state, folder, (designstep_file_slot){"agreed.design", state->agreed_raw, &state->agreed_len})) return 2;
    if (!designstep_read_file(state, folder, (designstep_file_slot){"result.design", state->result_raw, &state->result_len})) return 2;
    if (check == DESIGNSTEP_CHECK_EXAMPLES) {
        designstep_file_slot slot = {"examples.txt", state->examples_raw, &state->examples_len};
        if (!designstep_read_file(state, folder, slot)) return 2;
    }
    designstep_inputs inputs = {
        .agreed = {state->agreed_raw, state->agreed_len},
        .result = {state->result_raw, state->result_len},
        .examples = {state->examples_raw, state->examples_len},
    };
    return designstep_run(check, &inputs, state);
}
