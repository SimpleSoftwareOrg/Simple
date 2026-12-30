#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/linematch/src/linematch_internal.h"

bool linematch_refuse(linematch_reader *reader, linematch_rc reason) {
    reader->refused = reason;
    return false;
}

bool linematch_add(linematch_reader *reader, linematch_step step) {
    linematch_program *program = reader->program;
    if (program->step_count == LINEMATCH_STEPS) {
        return linematch_refuse(reader, LINEMATCH_TOO_LARGE);
    }
    program->steps[program->step_count] = step;
    program->step_count++;
    return true;
}

void linematch_begin_atom(linematch_reader *reader) {
    reader->atom = reader->program->step_count;
    reader->state = LINEMATCH_INSIDE;
}

static bool insert_split(linematch_reader *reader, uint32_t place, uint32_t second) {
    linematch_program *program = reader->program;
    if (program->step_count == LINEMATCH_STEPS) {
        return linematch_refuse(reader, LINEMATCH_TOO_LARGE);
    }
    memmove(&program->steps[place + 1u], &program->steps[place], (program->step_count - place) * sizeof program->steps[0]);
    program->steps[place] = (linematch_step){.kind = LINEMATCH_STEP_SPLIT, .first = 1, .second = second};
    program->step_count++;
    return true;
}

static bool copy_block(linematch_reader *reader, uint32_t block, uint32_t length) {
    linematch_program *program = reader->program;
    if (length > LINEMATCH_STEPS - program->step_count) {
        return linematch_refuse(reader, LINEMATCH_TOO_LARGE);
    }
    memcpy(&program->steps[program->step_count], &program->steps[block], length * sizeof program->steps[0]);
    program->step_count += length;
    return true;
}

enum { SPLIT_AND_JUMP = 2 };

static bool copy_endless(linematch_reader *reader, uint32_t least, uint32_t length) {
    if (least == 0) {
        return insert_split(reader, reader->atom, length + SPLIT_AND_JUMP) &&
               linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_JUMP, .first = 0u - (length + 1u)});
    }
    for (uint32_t done = 1; done < least; done++) {
        if (!copy_block(reader, reader->atom, length)) {
            return false;
        }
    }
    return linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_SPLIT, .first = 0u - length, .second = 1});
}

static bool copy_up_to(linematch_reader *reader, linematch_count count, uint32_t length) {
    uint32_t block = reader->atom;
    if (count.least == 0) {
        if (!insert_split(reader, block, count.most * (length + 1u))) {
            return false;
        }
        block++;
    }
    for (uint32_t done = 1; done < count.most; done++) {
        linematch_step split = {.kind = LINEMATCH_STEP_SPLIT, .first = 1, .second = (count.most - done) * (length + 1u)};
        if (done >= count.least && !linematch_add(reader, split)) {
            return false;
        }
        if (!copy_block(reader, block, length)) {
            return false;
        }
    }
    return true;
}

bool linematch_repeat(linematch_reader *reader, linematch_count count) {
    uint32_t length = reader->program->step_count - reader->atom;
    if (reader->atom == linematch_none) {
        return linematch_refuse(reader, LINEMATCH_NOTHING_TO_REPEAT);
    }
    if (count.most == linematch_none) {
        return copy_endless(reader, count.least, length);
    }
    if (count.most == 0) {
        reader->program->step_count = reader->atom;
        return true;
    }
    return copy_up_to(reader, count, length);
}

static void begin_alternative(linematch_reader *reader) {
    reader->open[reader->depth].alternative = reader->program->step_count;
    reader->atom = linematch_none;
    reader->state = LINEMATCH_BEGINNING;
}

bool linematch_bar(linematch_reader *reader) {
    linematch_group *group = &reader->open[reader->depth];
    uint32_t length = reader->program->step_count - group->alternative;
    if (!insert_split(reader, group->alternative, length + SPLIT_AND_JUMP) ||
        !linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_JUMP, .first = group->waiting})) {
        return false;
    }
    group->waiting = reader->program->step_count;
    begin_alternative(reader);
    return true;
}

void linematch_settle(linematch_reader *reader) {
    linematch_program *program = reader->program;
    uint32_t waiting = reader->open[reader->depth].waiting;
    while (waiting != 0) {
        linematch_step *jump = &program->steps[waiting - 1u];
        uint32_t before = jump->first;
        jump->first = program->step_count - (waiting - 1u);
        waiting = before;
    }
}

bool linematch_open(linematch_reader *reader) {
    linematch_program *program = reader->program;
    linematch_group *group = &reader->open[reader->depth + 1u];
    if (reader->depth + 1u == LINEMATCH_DEPTH) {
        return linematch_refuse(reader, LINEMATCH_TOO_LARGE);
    }
    if (program->groups <= LINEMATCH_GROUPS) {
        program->groups++;
    }
    *group = (linematch_group){.start = program->step_count, .number = program->groups};
    if (group->number <= LINEMATCH_GROUPS &&
        !linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_MARK, .value = LINEMATCH_MARKS_OF_GROUP * group->number})) {
        return false;
    }
    reader->depth++;
    begin_alternative(reader);
    return true;
}

bool linematch_close(linematch_reader *reader) {
    const linematch_group *group = &reader->open[reader->depth];
    if (reader->depth == 0) {
        return linematch_refuse(reader, LINEMATCH_BAD_GROUP);
    }
    linematch_settle(reader);
    reader->depth--;
    reader->atom = group->start;
    reader->state = LINEMATCH_INSIDE;
    return group->number > LINEMATCH_GROUPS ||
           linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_MARK, .value = LINEMATCH_MARKS_OF_GROUP * group->number + 1u});
}
