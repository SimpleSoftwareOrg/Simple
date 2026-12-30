#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/linematch/src/linematch_internal.h"

static bool look_only(uint32_t kind) {
    return kind >= LINEMATCH_STEP_MARK && kind < LINEMATCH_STEP_FOUND;
}

static void fill_prefix(linematch_program *program) {
    for (uint32_t place = 0; program->prefix_length < LINEMATCH_PREFIX; place++) {
        const linematch_step *step = &program->steps[place];
        if (step->kind == LINEMATCH_STEP_BYTE && step->value <= UINT8_MAX) {
            unsigned char byte = step->value & UINT8_MAX;
            memcpy(&program->prefix[program->prefix_length], &byte, 1);
            program->prefix_length++;
        } else if (!look_only(step->kind)) {
            return;
        }
    }
}

static bool begin(linematch_reader *reader) {
    const linematch_options *options = reader->options;
    linematch_kind kind = options->whole_line ? LINEMATCH_STEP_LINE_BEGIN : LINEMATCH_STEP_NO_WORD_BEFORE;
    bool good = linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_MARK, .value = 0});
    if (options->whole_line || options->whole_word) {
        good = good && linematch_add(reader, (linematch_step){.kind = kind});
    }
    reader->open[0].alternative = reader->program->step_count;
    return good;
}

static bool finish(linematch_reader *reader) {
    const linematch_options *options = reader->options;
    linematch_kind kind = options->whole_line ? LINEMATCH_STEP_LINE_END : LINEMATCH_STEP_NO_WORD_AFTER;
    if (reader->depth != 0) {
        return linematch_refuse(reader, LINEMATCH_BAD_GROUP);
    }
    linematch_settle(reader);
    if ((options->whole_line || options->whole_word) && !linematch_add(reader, (linematch_step){.kind = kind})) {
        return false;
    }
    return linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_MARK, .value = 1}) &&
           linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_FOUND});
}

static bool read_pattern(linematch_reader *reader) {
    while (reader->place < reader->text.len) {
        uint32_t sign = linematch_look(reader, 0);
        reader->place++;
        if (!linematch_read_sign(reader, sign)) {
            return false;
        }
    }
    return true;
}

linematch_rc linematch_compile(core_str_t pattern, const linematch_options *options, linematch_program *program) {
    linematch_reader reader = {.text = pattern, .options = options, .program = program, .atom = linematch_none};
    memset(program, 0, sizeof *program);
    if (!begin(&reader) || !read_pattern(&reader) || !finish(&reader)) {
        memset(program, 0, sizeof *program);
        return reader.refused;
    }
    if (program->groups > LINEMATCH_GROUPS) {
        program->groups = LINEMATCH_GROUPS;
    }
    fill_prefix(program);
    return LINEMATCH_GOOD;
}
