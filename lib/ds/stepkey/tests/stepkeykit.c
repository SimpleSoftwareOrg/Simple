#include "lib/ds/stepkey/tests/stepkeykit.h"

#include <string.h>

stepkey_digest stepkeykit_digest(uint8_t byte) {
    stepkey_digest digest;
    memset(digest.bytes, byte, sizeof digest.bytes);
    return digest;
}

stepkey_file stepkeykit_file(const char *path, treerows_mode mode, uint8_t byte) {
    return (stepkey_file){core_str_from_cstr(path), mode, stepkeykit_digest(byte)};
}

void stepkeykit_empty(stepkeykit_step *into) {
    memset(into, 0, sizeof *into);
    into->step = (stepkey_step){
        .arguments = into->arguments,
        .argument_count = STEPKEYKIT_ROWS,
        .environment = into->environment,
        .environment_count = STEPKEYKIT_ROWS,
        .inputs = into->inputs,
        .input_count = STEPKEYKIT_ROWS,
        .outputs = into->outputs,
        .output_count = STEPKEYKIT_ROWS,
    };
}

static void lay_rows(stepkeykit_step *into) {
    into->arguments[0] = core_str_from_cstr("clang");
    into->arguments[1] = core_str_from_cstr("-c");
    into->arguments[2] = core_str_from_cstr("lib/a.c");
    into->environment[0] = (stepkey_pair){core_str_from_cstr("HOME"), core_str_from_cstr("/tmp")};
    into->environment[1] = (stepkey_pair){core_str_from_cstr("LANG"), core_str_from_cstr("")};
    into->inputs[0] = stepkeykit_file("lib/a.c", TREEROWS_PLAIN, 1);
    into->inputs[1] = stepkeykit_file("lib/a.h", TREEROWS_PLAIN, 2);
    into->inputs[2] = stepkeykit_file("tools/look", TREEROWS_EXECUTABLE, 3);
    into->outputs[0] = core_str_from_cstr("out/a.d");
    into->outputs[1] = core_str_from_cstr("out/a.o");
}

void stepkeykit_compile(stepkeykit_step *into) {
    stepkeykit_empty(into);
    lay_rows(into);
    into->step.form = STEPKEY_FORM;
    into->step.kind = 7;
    into->step.argument_count = 3;
    into->step.environment_count = 2;
    into->step.input_count = 3;
    into->step.output_count = 2;
    into->step.box = stepkeykit_digest(4);
    into->step.filter = stepkeykit_digest(5);
    into->step.tools = stepkeykit_digest(6);
    into->step.limits = (boxargs_limits){60000, 90000, 2147483648u, 256, 1024};
}

stepkey_store *stepkeykit_open(stepkeykit_store *store) {
    store->store = (stepkey_store){.room = store->room, .room_bytes = sizeof store->room};
    return &store->store;
}

stepkey_digest stepkeykit_key(const stepkey_step *step) {
    static stepkeykit_store store;
    stepkey_digest key;
    return stepkey_make(step, stepkeykit_open(&store), &key) == STEPKEY_FINE ? key : stepkeykit_digest(0);
}

bool stepkeykit_same_digest(const stepkey_digest *left, const stepkey_digest *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

bool stepkeykit_no_digest(const stepkey_digest *digest) {
    static const stepkey_digest nothing;
    return stepkeykit_same_digest(digest, &nothing);
}

static bool same_texts(const core_str_t *left, const core_str_t *right, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!core_str_eq(left[index], right[index])) return false;
    }
    return true;
}

static bool same_pairs(const stepkey_pair *left, const stepkey_pair *right, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!core_str_eq(left[index].name, right[index].name)) return false;
        if (!core_str_eq(left[index].value, right[index].value)) return false;
    }
    return true;
}

static bool same_files(const stepkey_file *left, const stepkey_file *right, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!core_str_eq(left[index].path, right[index].path) || left[index].mode != right[index].mode) return false;
        if (!stepkeykit_same_digest(&left[index].digest, &right[index].digest)) return false;
    }
    return true;
}

static bool same_counts(const stepkey_step *left, const stepkey_step *right) {
    return left->argument_count == right->argument_count && left->environment_count == right->environment_count &&
           left->input_count == right->input_count && left->output_count == right->output_count;
}

static bool same_single(const stepkey_step *left, const stepkey_step *right) {
    return left->form == right->form && left->kind == right->kind && stepkeykit_same_digest(&left->box, &right->box) &&
           stepkeykit_same_digest(&left->filter, &right->filter) && stepkeykit_same_digest(&left->tools, &right->tools) &&
           memcmp(&left->limits, &right->limits, sizeof left->limits) == 0;
}

bool stepkeykit_same_step(const stepkey_step *left, const stepkey_step *right) {
    return same_counts(left, right) && same_single(left, right) &&
           same_texts(left->arguments, right->arguments, left->argument_count) &&
           same_pairs(left->environment, right->environment, left->environment_count) &&
           same_files(left->inputs, right->inputs, left->input_count) &&
           same_texts(left->outputs, right->outputs, left->output_count);
}
