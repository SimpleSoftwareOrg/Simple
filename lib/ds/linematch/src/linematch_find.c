#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/ds/linematch/src/linematch_internal.h"

typedef struct linematch_run {
    const linematch_program *program;
    linematch_memory *memory;
    core_str_t line;
    size_t place;
    linematch_threads *into;
    uint32_t marks;
} linematch_run;

static void push(linematch_memory *memory, linematch_wait wait) {
    memory->waits[memory->waiting] = wait;
    memory->waiting++;
}

static bool is_word(uint32_t sign) {
    if (sign == linematch_none) {
        return false;
    }
    return sign >= LINEMATCH_ASCII_END || linematch_is_letter(sign) || sign == '_' || (sign >= '0' && sign <= '9');
}

static bool holds_between(uint32_t kind, bool before, bool after) {
    switch (kind) {
    case LINEMATCH_STEP_EDGE:
        return before != after;
    case LINEMATCH_STEP_NO_EDGE:
        return before == after;
    case LINEMATCH_STEP_WORD_BEGIN:
        return !before && after;
    case LINEMATCH_STEP_WORD_END:
        return before && !after;
    case LINEMATCH_STEP_NO_WORD_BEFORE:
        return !before;
    default:
        return !after;
    }
}

static bool holds(const linematch_run *run, uint32_t kind) {
    bool before = run->place > 0 && is_word(linematch_byte(run->line, run->place - 1u));
    if (kind == LINEMATCH_STEP_LINE_BEGIN) {
        return run->place == 0;
    }
    if (kind == LINEMATCH_STEP_LINE_END) {
        return run->place == run->line.len;
    }
    return holds_between(kind, before, is_word(linematch_byte(run->line, run->place)));
}

static void keep(linematch_run *run, uint32_t step) {
    linematch_threads *into = run->into;
    into->steps[into->count] = step;
    memcpy(into->marks[into->count], run->memory->marks, run->marks * sizeof run->memory->marks[0]);
    into->count++;
}

static bool look(linematch_run *run, uint32_t *step) {
    uint32_t place = *step;
    uint32_t kind = run->program->steps[place].kind;
    bool behind_sign = kind == LINEMATCH_STEP_REST && !linematch_is_rest(linematch_byte(run->line, run->place));
    ++*step;
    if (behind_sign || kind == LINEMATCH_STEP_NOTHING) {
        return behind_sign;
    }
    if (kind <= LINEMATCH_STEP_REST || kind == LINEMATCH_STEP_FOUND) {
        keep(run, place);
        return false;
    }
    return holds(run, kind);
}

static bool mark_step(linematch_run *run, const linematch_step *here, uint32_t *step) {
    if (run->place > UINT32_MAX) return false;
    push(run->memory, (linematch_wait){0, here->value, run->memory->marks[here->value]});
    run->memory->marks[here->value] = run->place & UINT32_MAX;
    ++*step;
    return true;
}

static bool pass(linematch_run *run, uint32_t *step) {
    const linematch_step *here = &run->program->steps[*step];
    switch (here->kind) {
    case LINEMATCH_STEP_SPLIT:
        push(run->memory, (linematch_wait){*step + here->second, linematch_none, 0});
        *step += here->first;
        return true;
    case LINEMATCH_STEP_JUMP:
        *step += here->first;
        return true;
    case LINEMATCH_STEP_MARK:
        return mark_step(run, here, step);
    default:
        return look(run, step);
    }
}

static void walk(linematch_run *run, uint32_t step) {
    linematch_memory *memory = run->memory;
    while (memory->seen[step] != memory->turn) {
        memory->seen[step] = memory->turn;
        memory->visited++;
        if (!pass(run, &step)) {
            return;
        }
    }
}

static void follow(linematch_run *run, uint32_t step) {
    linematch_memory *memory = run->memory;
    push(memory, (linematch_wait){step, linematch_none, 0});
    while (memory->waiting != 0) {
        linematch_wait wait = memory->waits[--memory->waiting];
        if (wait.mark == linematch_none) {
            walk(run, wait.step);
        } else {
            memory->marks[wait.mark] = wait.value;
        }
    }
}

static bool takes(const linematch_program *program, const linematch_step *step, uint32_t sign) {
    switch (step->kind) {
    case LINEMATCH_STEP_BYTE:
        return sign == step->value;
    case LINEMATCH_STEP_LETTER:
        return (sign | LINEMATCH_CASE) == step->value;
    case LINEMATCH_STEP_SET:
        return (program->sets[step->value].words[sign / CORE_BITS_OF_32] >> (sign % CORE_BITS_OF_32) & 1u) != 0;
    default:
        return step->kind == LINEMATCH_STEP_REST;
    }
}

static void take(linematch_run *run, uint32_t step, uint32_t sign) {
    const linematch_program *program = run->program;
    if (sign == linematch_none || !takes(program, &program->steps[step], sign)) {
        return;
    }
    follow(run, program->steps[step].kind == LINEMATCH_STEP_REST ? step : step + 1u);
}

static void advance(linematch_run *run, const linematch_threads *threads) {
    linematch_memory *memory = run->memory;
    uint32_t sign = linematch_byte(run->line, run->place);
    run->into->count = 0;
    run->place++;
    memory->turn++;
    for (uint32_t number = 0; number < threads->count; number++) {
        uint32_t step = threads->steps[number];
        if (memory->is_found && threads->marks[number][0] > memory->found[0]) {
            continue;
        }
        if (run->program->steps[step].kind == LINEMATCH_STEP_FOUND) {
            memcpy(memory->found, threads->marks[number], run->marks * sizeof memory->found[0]);
            memory->is_found = true;
            continue;
        }
        memcpy(memory->marks, threads->marks[number], run->marks * sizeof memory->marks[0]);
        take(run, step, sign);
    }
}

static bool skip_to_prefix(linematch_run *run) {
    size_t before = run->place;
    core_str_t prefix = {run->program->prefix, run->program->prefix_length};
    while (run->place < run->line.len) {
        core_str_t rest = {run->line.ptr + run->place, run->line.len - run->place};
        const char *next = memchr(rest.ptr, (unsigned char)prefix.ptr[0], rest.len);
        if (next == NULL) {
            return false;
        }
        run->place = (size_t)(next - run->line.ptr);
        if (core_str_starts_with((core_str_t){next, run->line.len - run->place}, prefix)) {
            run->memory->turn += run->place != before ? 1u : 0u;
            return true;
        }
        run->place++;
    }
    return false;
}

static bool goes_on(linematch_run *run) {
    if (run->into->count != 0) {
        return true;
    }
    return !run->memory->is_found && (run->program->prefix_length == 0 || skip_to_prefix(run));
}

static void start(linematch_run *run) {
    linematch_memory *memory = run->memory;
    if (memory->is_found || linematch_is_rest(linematch_byte(run->line, run->place))) {
        return;
    }
    memset(memory->marks, UINT8_MAX, sizeof memory->marks);
    follow(run, 0);
}

bool linematch_find(const linematch_program *program, linematch_line line, linematch_memory *memory) {
    linematch_run run = {.program = program, .memory = memory, .line = line.text, .place = line.from, .into = &memory->lists[0]};
    run.marks = LINEMATCH_MARKS_OF_GROUP * (program->groups + 1u);
    memory->is_found = false;
    memset(memory->found, UINT8_MAX, sizeof memory->found);
    if (line.text.len >= UINT32_MAX) {
        return false;
    }
    memory->turn++;
    run.into->count = 0;
    while (run.place <= line.text.len && goes_on(&run)) {
        const linematch_threads *threads = run.into;
        start(&run);
        run.into = threads == &memory->lists[0] ? &memory->lists[1] : &memory->lists[0];
        advance(&run, threads);
    }
    return memory->is_found;
}
