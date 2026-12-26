#include "tools/lake/placegrow/tests/placegrow_kit.h"

#include <stdlib.h>
#include <string.h>

static placereplay_machines kit_machines_store;
static placereplay_classes kit_classes_store;
static placereplay_jobs kit_jobs_store;
static placereplay_input kit_input_store;
static placegrow_choices kit_choices_store;
static placegrow kit_work_store;

void placegrow_kit_require(bool holds) {
    if (!holds) abort();
}

placereplay_machines *placegrow_kit_machines(const char *machines_text) {
    uint32_t line = placereplay_read_machines(core_str_from_cstr(machines_text), &kit_machines_store);
    placegrow_kit_require(line == 0);
    return &kit_machines_store;
}

placereplay_input *placegrow_kit_load(const char *machines_text, const char *classes_text, const char *jobs_text, uint32_t seeds) {
    placereplay_places places = {&kit_machines_store, &kit_classes_store};
    placegrow_kit_require(placereplay_read_machines(core_str_from_cstr(machines_text), &kit_machines_store) == 0);
    placegrow_kit_require(placereplay_read_classes(core_str_from_cstr(classes_text), &kit_classes_store) == 0);
    placegrow_kit_require(placereplay_read_jobs(core_str_from_cstr(jobs_text), &places, &kit_jobs_store) == 0);
    kit_input_store = (placereplay_input){&kit_machines_store, &kit_classes_store, &kit_jobs_store, 1, seeds};
    return &kit_input_store;
}

placegrow_choices *placegrow_kit_choices(void) {
    return &kit_choices_store;
}

placegrow *placegrow_kit_work(void) {
    return &kit_work_store;
}

static bool append_output(void *context, const char *text, size_t length) {
    placegrow_kit_out *buffer = context;
    if (length >= buffer->limit - buffer->length) return false;
    memcpy(buffer->text + buffer->length, text, length);
    buffer->length += length;
    buffer->text[buffer->length] = '\0';
    return true;
}

placereplay_out placegrow_kit_writer(placegrow_kit_out *buffer) {
    buffer->length = 0;
    buffer->text[0] = '\0';
    buffer->limit = sizeof buffer->text;
    return (placereplay_out){buffer, append_output};
}

bool placegrow_kit_find_verdict(const placegrow_choices *choices, const placegrow *work, const char *name,
                                placegrow_verdict *verdict) {
    core_str_t wanted = core_str_from_cstr(name);
    for (uint32_t index = 0; index < choices->choice_count; index++) {
        if (!core_str_eq(choices->names[index], wanted)) continue;
        *verdict = work->verdicts[index];
        return true;
    }
    return false;
}

const placegrow_row *placegrow_kit_find_row(const placegrow_choices *choices, const placegrow *work, const char *name,
                                            uint32_t load_index) {
    core_str_t wanted = core_str_from_cstr(name);
    for (uint32_t index = 0; index < choices->choice_count; index++) {
        if (core_str_eq(choices->names[index], wanted)) return &work->rows[index][load_index];
    }
    return NULL;
}
