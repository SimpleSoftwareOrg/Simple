#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhandback/src/evhandback_internal.h"

typedef struct evhandback_step_call {
    const evhandback_program *program;
    evhandback_side side;
    evhandback_phase push_phase;
    evhandback_phase run_phase;
    uint32_t input_index;
    const evhandback_config *config;
} evhandback_step_call;

typedef struct evhandback_open_call {
    const evhandback_program *program;
    const evhandback_open_args *args;
    evhandback_side side;
    evhandback_phase phase;
} evhandback_open_call;

static bool program_valid(const evhandback_program *program) {
    if (program == NULL) return false;
    return program->open != NULL && program->push != NULL && program->run != NULL &&
           program->look != NULL && program->close != NULL;
}

static bool file_ops_valid(const evhandback_config *config) {
    const ports_kfs_ops_t *source_ops = config->source_files.ops;
    const ports_kfs_ops_t *work_ops = config->work_files.ops;
    if (source_ops == NULL || work_ops == NULL) return false;
    if (source_ops->read_all == NULL || source_ops->read_at == NULL) return false;
    if (work_ops->read_all == NULL || work_ops->read_at == NULL) return false;
    return work_ops->replace != NULL && work_ops->append_sync != NULL;
}

static bool names_collide(core_str_t left, core_str_t right) {
    if (evhandback_same_name(left, right)) return true;
    return evhandback_is_poison_mark(left, right) || evhandback_is_poison_mark(right, left);
}

static bool file_names_valid(const evhandback_config *config) {
    if (!evhandback_valid_name(config->source_name) || !evhandback_valid_name(config->work_name)) return false;
    if (config->source_files.ctx != config->work_files.ctx) return true;
    return !names_collide(config->source_name, config->work_name);
}

static bool buffer_valid(const evhandback_config *config) {
    rawfile_cursor probe;
    if (config->buffer_bytes < EVHANDBACK_MIN_BUFFER_BYTES) return false;
    return rawfile_cursor_init(&probe, config->buffer, config->buffer_bytes, 0);
}

static bool input_lists_valid(const evhandback_config *config) {
    if (config->input_count > 0 && config->inputs == NULL) return false;
    if (config->again_count > config->input_count) return false;
    return config->skip_kind_count == 0 || config->skip_kinds != NULL;
}

static bool query_lists_valid(const evhandback_config *config, const evhandback_answers *saved_answers) {
    if (config->question_count > EVHANDBACK_MAX_QUESTIONS) return false;
    if (config->question_count == 0) return true;
    return config->questions != NULL && saved_answers != NULL;
}

static bool config_valid(const evhandback_config *config, const evhandback_answers *saved_answers) {
    if (config == NULL) return false;
    if (!program_valid(config->new_program) || !program_valid(config->old_program)) return false;
    if (!file_ops_valid(config) || !file_names_valid(config)) return false;
    if (!buffer_valid(config) || !input_lists_valid(config)) return false;
    return query_lists_valid(config, saved_answers);
}

static evhandback_verdict fail_at(evhandback_report *report, evhandback_verdict verdict,
                                  evhandback_side side, evhandback_phase phase) {
    report->verdict = verdict;
    report->failed_side = side;
    report->phase = phase;
    return verdict;
}

static void copy_open_details(evhandback_report *report, const evhandback_open_result *opened) {
    uint16_t count = opened->skipped_kind_count;
    report->host_result = opened->result;
    report->skipped = opened->skipped;
    report->future_systems = opened->future_systems;
    report->ahead_catalogs = opened->ahead_catalogs;
    report->system = opened->system;
    report->seq = opened->seq;
    report->offset = opened->offset;
    report->more_skipped_kinds = opened->more_skipped_kinds;
    if (count > EVHOST_MAX_SKIPPED_KINDS) {
        count = EVHOST_MAX_SKIPPED_KINDS;
        report->more_skipped_kinds = true;
    }
    if (count > 0 && opened->skipped_kinds != NULL) {
        memcpy(report->skipped_kinds, opened->skipped_kinds, (size_t)count * sizeof report->skipped_kinds[0]);
        report->skipped_kind_count = count;
    }
}

static evhandback_verdict fail_step(const evhandback_step_call *call, evhandback_verdict verdict,
                                    evhandback_phase phase, evhandback_report *report) {
    report->input_index = call->input_index;
    return fail_at(report, verdict, call->side, phase);
}

static bool searches_for_ever(const evhandback_config *config, uint64_t searches) {
    ports_kfs_t files = config->work_files;
    size_t bytes = 0;
    ports_kfs_err_t result;
    if (searches <= EVHANDBACK_MAX_RUN_CALLS) return false;
    result = files.ops->read_all(files.ctx, config->work_name, (ports_room_t){NULL, 0}, &bytes);
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) return true;
    return searches - EVHANDBACK_MAX_RUN_CALLS > evhost_search_runs(bytes);
}

static evhandback_verdict drain_runs(const evhandback_step_call *call, bool *stepped, evhandback_report *report) {
    const evhandback_program *program = call->program;
    evhost_ran ran;
    uint32_t groups = 0;
    uint64_t searches = 0;
    while (groups < EVHANDBACK_MAX_RUN_CALLS && !searches_for_ever(call->config, searches)) {
        evhost_rc result;
        memset(&ran, 0, sizeof ran);
        result = program->run(program->context, &ran);
        if (result == EVHOST_IDLE) return EVHANDBACK_CAN_GO_BACK;
        if (result != EVHOST_OK) {
            report->host_result = result;
            return fail_step(call, EVHANDBACK_CANNOT_OPEN, call->run_phase, report);
        }
        if (ran.steps > 0) groups++;
        else searches++;
        *stepped = groups > 0;
    }
    return fail_step(call, EVHANDBACK_IO, call->run_phase, report);
}

static evhandback_verdict feed_one(const evhandback_step_call *call, const evhost_input *input,
                                   evhandback_report *report) {
    bool stepped = false;
    evhandback_verdict verdict;
    evhost_rc pushed = call->program->push(call->program->context, input);
    if (pushed != EVHOST_OK) {
        report->host_result = pushed;
        return fail_step(call, EVHANDBACK_CANNOT_OPEN, call->push_phase, report);
    }
    verdict = drain_runs(call, &stepped, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) return verdict;
    if (!stepped) {
        report->host_result = EVHOST_IDLE;
        return fail_step(call, EVHANDBACK_NOT_PROVEN, call->run_phase, report);
    }
    return EVHANDBACK_CAN_GO_BACK;
}

static evhandback_verdict feed_inputs(const evhandback_config *config, uint32_t start,
                                      evhandback_side side, evhandback_report *report) {
    bool is_new = side == EVHANDBACK_SIDE_NEW;
    evhandback_step_call call = {.program = is_new ? config->new_program : config->old_program, .side = side,
                                 .push_phase = is_new ? EVHANDBACK_PHASE_NEW_PUSH : EVHANDBACK_PHASE_OLD_PUSH,
                                 .run_phase = is_new ? EVHANDBACK_PHASE_NEW_RUN : EVHANDBACK_PHASE_OLD_RUN,
                                 .input_index = start,
                                 .config = config};
    bool stepped = false;
    evhandback_verdict verdict = drain_runs(&call, &stepped, report);
    while (verdict == EVHANDBACK_CAN_GO_BACK && call.input_index < config->input_count) {
        verdict = feed_one(&call, &config->inputs[call.input_index], report);
        call.input_index++;
    }
    return verdict;
}

static evhandback_verdict ask_new(const evhandback_config *config, evhandback_answers *saved_answers,
                                  evhandback_report *report) {
    const evhandback_program *program = config->new_program;
    for (uint16_t index = 0; index < config->question_count; index++) {
        evhandback_answer *slot = &saved_answers->items[index];
        memset(slot, 0, sizeof *slot);
        if (!program->look(program->context, config->questions[index], slot) ||
            slot->bytes > EVHANDBACK_ANSWER_BYTES) {
            report->question = config->questions[index];
            return fail_at(report, EVHANDBACK_IO, EVHANDBACK_SIDE_NEW, EVHANDBACK_PHASE_NEW_LOOK);
        }
    }
    return EVHANDBACK_CAN_GO_BACK;
}

static bool answers_equal(const evhandback_answer *left, const evhandback_answer *right) {
    if (left->value != right->value || left->bytes != right->bytes) return false;
    if (left->bytes == 0) return true;
    return memcmp(left->data, right->data, left->bytes) == 0;
}

static evhandback_verdict compare_one(const evhandback_program *program, uint16_t question,
                                      const evhandback_answer *expected, evhandback_report *report) {
    evhandback_answer actual;
    memset(&actual, 0, sizeof actual);
    if (!program->look(program->context, question, &actual) || actual.bytes > EVHANDBACK_ANSWER_BYTES) {
        report->question = question;
        return fail_at(report, EVHANDBACK_IO, EVHANDBACK_SIDE_OLD, EVHANDBACK_PHASE_OLD_LOOK);
    }
    if (!answers_equal(expected, &actual)) {
        report->question = question;
        report->new_value = expected->value;
        report->old_value = actual.value;
        report->new_bytes = expected->bytes;
        report->old_bytes = actual.bytes;
        return fail_at(report, EVHANDBACK_DIFFERENT, EVHANDBACK_SIDE_OLD, EVHANDBACK_PHASE_OLD_LOOK);
    }
    return EVHANDBACK_CAN_GO_BACK;
}

static evhandback_verdict ask_and_compare(const evhandback_config *config, const evhandback_answers *saved_answers,
                                          evhandback_report *report) {
    for (uint16_t index = 0; index < config->question_count; index++) {
        evhandback_verdict verdict = compare_one(config->old_program, config->questions[index],
                                                 &saved_answers->items[index], report);
        if (verdict != EVHANDBACK_CAN_GO_BACK) return verdict;
    }
    return EVHANDBACK_CAN_GO_BACK;
}

static evhandback_verdict finish_open(const evhandback_open_call *call, const evhandback_open_result *opened,
                                      evhandback_report *report) {
    if (opened->result == EVHOST_OK) return EVHANDBACK_CAN_GO_BACK;
    if (call->side == EVHANDBACK_SIDE_OLD && opened->result == EVHOST_UNREAD) {
        return fail_at(report, EVHANDBACK_CANNOT_READ, call->side, call->phase);
    }
    report->system = opened->system;
    report->seq = opened->seq;
    report->offset = opened->offset;
    return fail_at(report, EVHANDBACK_CANNOT_OPEN, call->side, call->phase);
}

static evhandback_verdict open_program(const evhandback_open_call *call, evhandback_report *report) {
    const evhandback_program *program = call->program;
    evhandback_open_result opened;
    memset(&opened, 0, sizeof opened);
    opened.system = EVHOST_NONE;
    opened.result = program->open(program->context, call->args, &opened);
    if (call->side == EVHANDBACK_SIDE_OLD) {
        if (opened.skipped_kind_count > 0 && opened.skipped_kinds == NULL) {
            report->host_result = opened.result;
            if (opened.result == EVHOST_OK) program->close(program->context);
            return fail_at(report, EVHANDBACK_IO, call->side, call->phase);
        }
        copy_open_details(report, &opened);
    } else {
        report->host_result = opened.result;
    }
    return finish_open(call, &opened, report);
}

static evhandback_verdict run_new_half(const evhandback_config *config, evhandback_answers *saved_answers,
                                       evhandback_report *report) {
    evhandback_open_args args = {.files = config->work_files, .file_name = config->work_name,
                                 .skip_rule = EVHOST_SKIP_NONE, .skip_kinds = NULL, .skip_kind_count = 0};
    evhandback_open_call call = {.program = config->new_program, .args = &args,
                                 .side = EVHANDBACK_SIDE_NEW, .phase = EVHANDBACK_PHASE_NEW_OPEN};
    evhandback_verdict verdict = open_program(&call, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) return verdict;
    verdict = feed_inputs(config, 0, EVHANDBACK_SIDE_NEW, report);
    if (verdict == EVHANDBACK_CAN_GO_BACK) verdict = ask_new(config, saved_answers, report);
    config->new_program->close(config->new_program->context);
    return verdict;
}

static evhandback_verdict run_old_half(const evhandback_config *config, const evhandback_answers *saved_answers,
                                       evhandback_report *report) {
    evhandback_open_args args = {.files = config->work_files, .file_name = config->work_name,
                                 .skip_rule = EVHOST_SKIP_LISTED, .skip_kinds = config->skip_kinds,
                                 .skip_kind_count = config->skip_kind_count};
    evhandback_open_call call = {.program = config->old_program, .args = &args,
                                 .side = EVHANDBACK_SIDE_OLD, .phase = EVHANDBACK_PHASE_OLD_OPEN};
    uint32_t start = config->input_count - config->again_count;
    evhandback_verdict verdict = open_program(&call, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) return verdict;
    verdict = feed_inputs(config, start, EVHANDBACK_SIDE_OLD, report);
    if (verdict == EVHANDBACK_CAN_GO_BACK) verdict = ask_and_compare(config, saved_answers, report);
    config->old_program->close(config->old_program->context);
    return verdict;
}

static evhandback_verdict scan_source(const evhandback_config *config, evhandback_report *report) {
    evhandback_scan_args args = {.files = config->source_files, .name = config->source_name,
                                 .buffer = config->buffer, .buffer_bytes = config->buffer_bytes,
                                 .max_reason = config->old_program->max_reason,
                                 .record_count = &report->source_records};
    evhandback_verdict verdict = evhandback_scan_file(&args, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) {
        return fail_at(report, verdict, EVHANDBACK_SIDE_NONE, EVHANDBACK_PHASE_SCAN_SOURCE);
    }
    return EVHANDBACK_CAN_GO_BACK;
}

static evhandback_verdict scan_work(const evhandback_config *config, evhandback_report *report) {
    evhandback_scan_args args = {.files = config->work_files, .name = config->work_name,
                                 .buffer = config->buffer, .buffer_bytes = config->buffer_bytes,
                                 .max_reason = config->old_program->max_reason,
                                 .record_count = &report->work_records};
    evhandback_verdict verdict = evhandback_scan_file(&args, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) {
        return fail_at(report, verdict, EVHANDBACK_SIDE_NEW, EVHANDBACK_PHASE_SCAN_WORK);
    }
    return EVHANDBACK_CAN_GO_BACK;
}

static evhandback_verdict run_sequence(const evhandback_config *config, evhandback_answers *saved_answers,
                                       evhandback_report *report) {
    evhandback_verdict verdict = scan_source(config, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) return verdict;
    if (config->input_count == 0 || config->input_count < config->min_inputs ||
        report->source_records < config->min_source_records) {
        return fail_at(report, EVHANDBACK_NOT_PROVEN, EVHANDBACK_SIDE_NONE, EVHANDBACK_PHASE_INPUTS);
    }
    verdict = evhandback_copy_file(config, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) return fail_at(report, verdict, EVHANDBACK_SIDE_NONE, EVHANDBACK_PHASE_COPY);
    verdict = run_new_half(config, saved_answers, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) return verdict;
    verdict = scan_work(config, report);
    if (verdict != EVHANDBACK_CAN_GO_BACK) return verdict;
    return run_old_half(config, saved_answers, report);
}

evhandback_verdict evhandback_check(const evhandback_config *config, evhandback_answers *saved_answers,
                                    evhandback_report *report) {
    if (report == NULL) return EVHANDBACK_ARG;
    memset(report, 0, sizeof *report);
    report->system = EVHOST_NONE;
    if (!config_valid(config, saved_answers)) return fail_at(report, EVHANDBACK_ARG, EVHANDBACK_SIDE_NONE, EVHANDBACK_PHASE_ARGS);
    report->verdict = run_sequence(config, saved_answers, report);
    return report->verdict;
}

const char *evhandback_verdict_name(evhandback_verdict verdict) {
    switch (verdict) {
    case EVHANDBACK_CAN_GO_BACK:
        return "can go back";
    case EVHANDBACK_NOT_PROVEN:
        return "not proven";
    case EVHANDBACK_CANNOT_OPEN:
        return "cannot open";
    case EVHANDBACK_CANNOT_READ:
        return "cannot read";
    case EVHANDBACK_DIFFERENT:
        return "different";
    case EVHANDBACK_ARG:
        return "bad argument";
    case EVHANDBACK_IO:
        return "io error";
    }
    return "unknown";
}
