#ifndef APPS_FACTORY_STARTER_SRC_STARTER_PROGRAM_H
#define APPS_FACTORY_STARTER_SRC_STARTER_PROGRAM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/io/posix_proc/posix_proc.h"

enum { STARTER_PIPE = 3, STARTER_LINE = 192, STARTER_FOUND = 256, STARTER_HEARD = 4096 };

typedef enum { STARTER_LIVES = 0, STARTER_ENDED_WELL, STARTER_ENDED_BY_PERSON, STARTER_ENDED_BADLY, STARTER_ENDED_ALONE } starter_life;

typedef enum { STARTER_GONE = 0, STARTER_FOUND_IT, STARTER_UNSURE } starter_finding;

typedef struct starter_mark {
    uint64_t key;
    uint64_t run;
    int64_t process;
    bool fresh;
} starter_mark;

typedef struct starter_program {
    pproc_sys_t sys;
    pproc_t child;
    pproc_found_t found[STARTER_FOUND];
    const char *pipe_path;
    starter_mark mark;
    int64_t process;
    int64_t watch;
    int64_t pipe;
    int64_t gate_read;
    int64_t gate_write;
    uint64_t asked_ms;
    uint32_t asked;
    int64_t copy_read;
    int64_t copy_write;
    int64_t heard_bytes;
    int64_t heard_used;
    uint32_t line_bytes;
    char line[STARTER_LINE];
    char heard[STARTER_HEARD];
} starter_program;

void starter_program_init(starter_program *program, const char *pipe_path);
__attribute__((warn_unused_result)) bool starter_program_begin(starter_program *program, const pproc_start_t *start, const starter_mark *mark);
__attribute__((warn_unused_result)) bool starter_program_release(starter_program *program);
void starter_program_drop(starter_program *program);
__attribute__((warn_unused_result)) starter_finding starter_program_find(starter_program *program, const starter_mark *mark);
__attribute__((warn_unused_result)) starter_finding starter_program_any(starter_program *program, uint64_t key);
__attribute__((warn_unused_result)) starter_life starter_program_look(starter_program *program);
void starter_program_ask(starter_program *program, uint64_t now_ms, uint64_t grace_ms);
__attribute__((warn_unused_result)) bool starter_program_peek(starter_program *program);
__attribute__((warn_unused_result)) bool starter_program_line(starter_program *program, core_str_t *line);
void starter_program_heard(starter_program *program);
void starter_program_forget(starter_program *program);

#endif
