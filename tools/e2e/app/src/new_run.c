#include "tools/e2e/app/src/new_internal.h"

static e2e_rc add_action(e2e_runner *runner, core_str_t action, new_ask *ask) {
    core_buf_t arguments;
    if (!core_buf_init(&arguments, runner->arguments, sizeof runner->arguments) ||
        !new_with_action(action, ask->arguments, &arguments)) {
        return E2E_E_FULL;
    }
    ask->arguments = core_buf_str(&arguments);
    return E2E_OK;
}

static e2e_rc call_arguments(e2e_runner *runner, const case_call *call, new_ask *ask) {
    core_buf_t substituted;
    core_str_t action = case_text(runner->file, call->action);
    bool resolved = call->form == CASE_FORM_ACTION;
    if (!core_buf_init(&substituted, runner->substituted, sizeof runner->substituted) ||
        !case_substitute(runner->file, &runner->values, call->arguments, &substituted)) {
        return E2E_E_FULL;
    }
    ask->name = case_text(runner->file, resolved ? call->family : call->tool);
    ask->arguments = core_buf_str(&substituted);
    if (!resolved) {
        resolved = new_resolve_tool(ask->name, &ask->name, &action);
    }
    return resolved ? add_action(runner, action, ask) : E2E_OK;
}

static e2e_rc ask_step(e2e_runner *runner, const case_step *step, bool *is_error) {
    new_ask ask = {NEW_ASK_CALL, step->call.credential, case_text(runner->file, step->call.who), {NULL, 0}, {NULL, 0}};
    e2e_rc result = E2E_OK;
    if (step->kind == CASE_CALL) {
        result = call_arguments(runner, &step->call, &ask);
    } else {
        ask.kind = step->kind == CASE_TOOLS_LIST ? NEW_ASK_TOOLS_LIST : NEW_ASK_INITIALIZE;
    }
    return result == E2E_OK ? new_ask_server(runner, &ask, is_error) : result;
}

static void queue_following(e2e_runner *runner, uint32_t index) {
    const case_file *file = runner->file;
    uint32_t next = index + 1u > runner->queued_until ? index + 1u : runner->queued_until;
    while (next < file->step_count && file->step[next].kind == CASE_ANSWER &&
           file->step[next].time == file->step[index].time && new_outside_answer(runner, &file->step[next], next)) {
        next++;
        runner->queued_until = next;
    }
}

static e2e_rc answer_step(e2e_runner *runner, const case_step *step, uint32_t index) {
    if (index < runner->queued_until) {
        return E2E_OK;
    }
    return new_outside_answer(runner, step, index) ? runner->failure : new_queue_answer(runner, step);
}

static e2e_rc quiet_step(e2e_runner *runner, uint32_t index) {
    const case_step *step = &runner->file->step[index];
    e2e_rc result;
    if (step->kind == CASE_TICKS) {
        return new_ticks(runner, step->ticks);
    }
    if (step->kind == CASE_CRASH) {
        return new_restart(runner);
    }
    result = answer_step(runner, step, index);
    return result == E2E_OK ? new_settle(runner) : result;
}

static void capture_step(e2e_runner *runner, uint32_t index, core_buf_t *transcript) {
    uint32_t slot = runner->file->step[index].capture.slot;
    bool found = case_capture_take(runner->file, index, core_buf_str(&runner->text), &runner->values);
    core_str_t value = {runner->values.value[slot % CASE_CAPTURES], runner->values.len[slot % CASE_CAPTURES]};
    case_put_line(transcript, index + 1u, !found, found ? value : (core_str_t){NULL, 0});
}

static bool asks_the_server(const case_step *step) {
    return step->kind == CASE_CALL || step->kind == CASE_TOOLS_LIST || step->kind == CASE_INITIALIZE;
}

static e2e_rc ask_and_put(e2e_runner *runner, uint32_t index, core_buf_t *transcript) {
    bool is_error = false;
    e2e_rc result;
    result = ask_step(runner, &runner->file->step[index], &is_error);
    if (result == E2E_OK) {
        case_put_line(transcript, index + 1u, is_error, core_buf_str(&runner->text));
    }
    return result;
}

static e2e_rc run_step(e2e_runner *runner, uint32_t index, core_buf_t *transcript) {
    const case_step *step = &runner->file->step[index];
    e2e_rc result = new_move_clock(runner, step->time);
    if (result != E2E_OK) return result;
    runner->step_number = index + 1u;
    if (step->kind == CASE_CAPTURE) {
        capture_step(runner, index, transcript);
        return E2E_OK;
    }
    if (asks_the_server(step)) {
        queue_following(runner, index);
        return ask_and_put(runner, index, transcript);
    }
    result = quiet_step(runner, index);
    case_put_line(transcript, index + 1u, false, (core_str_t){NULL, 0});
    return result;
}

static bool runnable(const e2e_runner *runner, const case_file *file, const core_buf_t *transcript) {
    return runner != NULL && runner->files.ops != NULL && file != NULL && transcript != NULL && file->step_count > 0 &&
           file->step_count <= CASE_STEPS;
}

static void begin_run(e2e_runner *runner, const case_file *file) {
    runner->file = file;
    runner->step_number = 0;
    runner->queued_until = 0;
    runner->settle_count = 0;
    runner->failure = E2E_OK;
    e2e_outside_queue_clear(&runner->outside_queue);
    case_values_clear(&runner->values);
}

e2e_rc e2e_run(e2e_runner *runner, const case_file *file, core_buf_t *transcript) {
    e2e_rc result;
    if (!runnable(runner, file, transcript) || !core_buf_init(&runner->text, runner->text_room, sizeof runner->text_room)) {
        return E2E_E_ARG;
    }
    begin_run(runner, file);
    result = new_start(runner, file->step[0].time);
    case_put_head(transcript, case_text(file, file->case_id));
    for (uint32_t index = 0; index < file->step_count && result == E2E_OK; index++) {
        result = run_step(runner, index, transcript);
        if (result == E2E_OK) result = runner->failure;
    }
    if (result == E2E_OK && core_buf_overflow(transcript)) {
        return E2E_E_FULL;
    }
    return result == E2E_OK ? new_stop(runner) : result;
}

const char *e2e_rc_text(e2e_rc result) {
    static const char *const texts[] = {"ok",
                                        "a null or empty argument",
                                        "the new host did not start",
                                        "a token name the key fixture does not hold",
                                        "a scripted answer's body could not be read",
                                        "the new host stopped during a step",
                                        "the new host did not come to rest, or Front's declarations were not complete 30 ticks after a start",
                                        "a request, a reply or the transcript did not fit"};
    size_t index = (size_t)result;
    return index < sizeof texts / sizeof texts[0] ? texts[index] : "unknown result";
}
