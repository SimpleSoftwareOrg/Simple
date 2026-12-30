#include <string.h>

#include "lib/ds/stepkey/src/stepkey_internal.h"

typedef struct reader {
    core_str_t rest;
    stepkey_refusal refusal;
} reader;

static void stop(reader *from, stepkey_refusal refusal) {
    if (from->refusal == STEPKEY_FINE) from->refusal = refusal;
    from->rest = (core_str_t){0};
}

static core_str_t take(reader *from, uint64_t length) {
    core_str_t bytes = from->rest;
    if (length > from->rest.len) {
        stop(from, STEPKEY_BROKEN);
        return (core_str_t){0};
    }
    if (length == 0) return (core_str_t){0};
    bytes.len = length;
    from->rest.ptr += length;
    from->rest.len -= length;
    return bytes;
}

static uint64_t take_number(reader *from) {
    core_str_t bytes = take(from, STEPKEY_NUMBER_BYTES);
    uint64_t number = 0;
    for (size_t index = 0; index < bytes.len; index++) {
        number |= (uint64_t)(unsigned char)bytes.ptr[index] << (index * STEPKEY_BYTE_BITS);
    }
    return number;
}

static core_str_t take_text(reader *from) {
    uint64_t length = take_number(from);
    return take(from, length);
}

static stepkey_digest take_digest(reader *from) {
    stepkey_digest digest = {0};
    core_str_t bytes = take(from, sizeof digest.bytes);
    if (bytes.len != 0) memcpy(digest.bytes, bytes.ptr, bytes.len);
    return digest;
}

static size_t take_count(reader *from, size_t room) {
    uint64_t count = take_number(from);
    if (count > from->rest.len / STEPKEY_NUMBER_BYTES) {
        stop(from, STEPKEY_BROKEN);
        return 0;
    }
    if (count > room) {
        stop(from, STEPKEY_NO_ROOM);
        return 0;
    }
    return count;
}

static size_t take_texts(reader *from, core_str_t *texts, size_t room) {
    size_t count = take_count(from, room);
    for (size_t index = 0; index < count; index++) texts[index] = take_text(from);
    return count;
}

static size_t take_pairs(reader *from, stepkey_pair *pairs, size_t room) {
    size_t count = take_count(from, room);
    for (size_t index = 0; index < count; index++) {
        pairs[index].name = take_text(from);
        pairs[index].value = take_text(from);
    }
    return count;
}

static size_t take_files(reader *from, stepkey_file *files, size_t room) {
    size_t count = take_count(from, room);
    for (size_t index = 0; index < count; index++) {
        files[index].path = take_text(from);
        files[index].mode = take_number(from);
        files[index].digest = take_digest(from);
    }
    return count;
}

static boxargs_limits take_limits(reader *from) {
    boxargs_limits limits;
    limits.cpu_ms = take_number(from);
    limits.wall_ms = take_number(from);
    limits.memory_bytes = take_number(from);
    limits.processes = take_number(from);
    limits.open_files = take_number(from);
    return limits;
}

static void take_head(reader *from, stepkey_step *step) {
    if (!core_str_eq(take_text(from), core_str_from_cstr("step"))) stop(from, STEPKEY_BROKEN);
    step->form = take_number(from);
    if (step->form != STEPKEY_FORM) stop(from, STEPKEY_OTHER_FORM);
    step->kind = take_number(from);
}

stepkey_refusal stepkey_read(core_str_t bytes, stepkey_step *step) {
    reader from = {.rest = bytes};
    take_head(&from, step);
    step->argument_count = take_texts(&from, step->arguments, step->argument_count);
    step->environment_count = take_pairs(&from, step->environment, step->environment_count);
    step->input_count = take_files(&from, step->inputs, step->input_count);
    step->output_count = take_texts(&from, step->outputs, step->output_count);
    step->box = take_digest(&from);
    step->filter = take_digest(&from);
    step->tools = take_digest(&from);
    step->limits = take_limits(&from);
    if (from.rest.len != 0) stop(&from, STEPKEY_BROKEN);
    if (from.refusal == STEPKEY_FINE) from.refusal = stepkey_check(step);
    if (from.refusal != STEPKEY_FINE) *step = (stepkey_step){0};
    return from.refusal;
}
