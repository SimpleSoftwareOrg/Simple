#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/ds/stepkey/src/stepkey_internal.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert((int)STEPKEY_DIGEST_BYTES == (int)SHA256_BYTES, "a digest is a SHA-256");

static void put_number(core_buf_t *into, uint64_t number) {
    unsigned char bytes[STEPKEY_NUMBER_BYTES];
    for (size_t index = 0; index < sizeof bytes; index++) {
        bytes[index] = (number >> (index * STEPKEY_BYTE_BITS)) & STEPKEY_BYTE_MASK;
    }
    core_buf_put(into, bytes, sizeof bytes);
}

static void put_text(core_buf_t *into, core_str_t text) {
    put_number(into, text.len);
    core_buf_put_str(into, text);
}

static void put_digest(core_buf_t *into, const stepkey_digest *digest) {
    core_buf_put(into, digest->bytes, sizeof digest->bytes);
}

static void put_texts(core_buf_t *into, const core_str_t *texts, size_t count) {
    put_number(into, count);
    for (size_t index = 0; index < count; index++) put_text(into, texts[index]);
}

static void put_pairs(core_buf_t *into, const stepkey_pair *pairs, size_t count) {
    put_number(into, count);
    for (size_t index = 0; index < count; index++) {
        put_text(into, pairs[index].name);
        put_text(into, pairs[index].value);
    }
}

static void put_files(core_buf_t *into, const stepkey_file *files, size_t count) {
    put_number(into, count);
    for (size_t index = 0; index < count; index++) {
        put_text(into, files[index].path);
        put_number(into, files[index].mode);
        put_digest(into, &files[index].digest);
    }
}

static void put_limits(core_buf_t *into, const boxargs_limits *limits) {
    put_number(into, limits->cpu_ms);
    put_number(into, limits->wall_ms);
    put_number(into, limits->memory_bytes);
    put_number(into, limits->processes);
    put_number(into, limits->open_files);
}

static void put_step(core_buf_t *into, const stepkey_step *step) {
    put_text(into, core_str_from_cstr("step"));
    put_number(into, step->form);
    put_number(into, step->kind);
    put_texts(into, step->arguments, step->argument_count);
    put_pairs(into, step->environment, step->environment_count);
    put_files(into, step->inputs, step->input_count);
    put_texts(into, step->outputs, step->output_count);
    put_digest(into, &step->box);
    put_digest(into, &step->filter);
    put_digest(into, &step->tools);
    put_limits(into, &step->limits);
}

static void put_result(core_buf_t *into, const stepkey_result *result) {
    put_text(into, core_str_from_cstr("result"));
    put_number(into, STEPKEY_FORM);
    put_files(into, result->outputs, result->output_count);
    put_number(into, result->exit_code);
    put_digest(into, &result->texts);
}

static bool begin(core_buf_t *into, stepkey_store *store, stepkey_digest *digest) {
    store->bytes = (core_str_t){0};
    memset(digest, 0, sizeof *digest);
    return core_buf_init(into, store->room, store->room_bytes);
}

static stepkey_refusal finish(const core_buf_t *into, stepkey_store *store, stepkey_digest *digest) {
    core_str_t bytes = core_buf_str(into);
    if (core_buf_overflow(into)) return STEPKEY_NO_ROOM;
    if (!sha256_of(bytes.ptr, bytes.len, digest->bytes)) return STEPKEY_NO_HASH;
    store->bytes = bytes;
    return STEPKEY_FINE;
}

stepkey_refusal stepkey_make(const stepkey_step *step, stepkey_store *store, stepkey_digest *key) {
    core_buf_t into;
    stepkey_refusal refusal = stepkey_check(step);
    if (!begin(&into, store, key)) return STEPKEY_NO_ROOM;
    if (refusal != STEPKEY_FINE) return refusal;
    put_step(&into, step);
    return finish(&into, store, key);
}

stepkey_refusal stepkey_result_digest(const stepkey_result *result, stepkey_store *store, stepkey_digest *digest) {
    core_buf_t into;
    stepkey_refusal refusal = stepkey_result_check(result);
    if (!begin(&into, store, digest)) return STEPKEY_NO_ROOM;
    if (refusal != STEPKEY_FINE) return refusal;
    put_result(&into, result);
    return finish(&into, store, digest);
}

void stepkey_sort(stepkey_step *step) {
    stepkey_table environment = stepkey_pairs_table(step->environment, step->environment_count);
    stepkey_table inputs = stepkey_files_table(step->inputs, step->input_count);
    stepkey_table outputs = stepkey_names_table(step->outputs, step->output_count);
    stepkey_table_sort(&environment);
    stepkey_table_sort(&inputs);
    stepkey_table_sort(&outputs);
}

void stepkey_result_sort(stepkey_result *result) {
    stepkey_table outputs = stepkey_files_table(result->outputs, result->output_count);
    stepkey_table_sort(&outputs);
}
