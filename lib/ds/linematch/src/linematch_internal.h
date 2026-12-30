#ifndef LIB_DS_LINEMATCH_SRC_LINEMATCH_INTERNAL_H
#define LIB_DS_LINEMATCH_SRC_LINEMATCH_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/linematch/linematch.h"

enum { LINEMATCH_ASCII_END = 0x80, LINEMATCH_SIGN_BEGIN = 0xC0, LINEMATCH_CASE = 0x20 };

typedef enum linematch_kind {
    LINEMATCH_STEP_NOTHING = 0,
    LINEMATCH_STEP_BYTE,
    LINEMATCH_STEP_LETTER,
    LINEMATCH_STEP_SET,
    LINEMATCH_STEP_REST,
    LINEMATCH_STEP_SPLIT,
    LINEMATCH_STEP_JUMP,
    LINEMATCH_STEP_MARK,
    LINEMATCH_STEP_LINE_BEGIN,
    LINEMATCH_STEP_LINE_END,
    LINEMATCH_STEP_EDGE,
    LINEMATCH_STEP_NO_EDGE,
    LINEMATCH_STEP_WORD_BEGIN,
    LINEMATCH_STEP_WORD_END,
    LINEMATCH_STEP_NO_WORD_BEFORE,
    LINEMATCH_STEP_NO_WORD_AFTER,
    LINEMATCH_STEP_FOUND
} linematch_kind;

typedef enum linematch_state { LINEMATCH_BEGINNING = 0, LINEMATCH_AFTER_ANCHOR, LINEMATCH_INSIDE } linematch_state;

typedef struct linematch_group {
    uint32_t start;
    uint32_t alternative;
    uint32_t waiting;
    uint32_t number;
} linematch_group;

typedef struct linematch_count {
    uint32_t least;
    uint32_t most;
    size_t end;
    bool is_broken;
} linematch_count;

typedef struct linematch_reader {
    core_str_t text;
    size_t place;
    const linematch_options *options;
    linematch_program *program;
    linematch_group open[LINEMATCH_DEPTH];
    uint32_t depth;
    uint32_t atom;
    linematch_state state;
    linematch_rc refused;
} linematch_reader;

__attribute__((warn_unused_result)) uint32_t linematch_byte(core_str_t text, size_t place);
__attribute__((warn_unused_result)) uint32_t linematch_look(const linematch_reader *reader, size_t ahead);
__attribute__((warn_unused_result)) bool linematch_one_of(uint32_t sign, const char *signs);
__attribute__((warn_unused_result)) bool linematch_is_rest(uint32_t sign);
__attribute__((warn_unused_result)) bool linematch_is_letter(uint32_t sign);

__attribute__((warn_unused_result)) bool linematch_refuse(linematch_reader *reader, linematch_rc reason);
__attribute__((warn_unused_result)) bool linematch_add(linematch_reader *reader, linematch_step step);
void linematch_begin_atom(linematch_reader *reader);
__attribute__((warn_unused_result)) bool linematch_repeat(linematch_reader *reader, linematch_count count);
__attribute__((warn_unused_result)) bool linematch_bar(linematch_reader *reader);
__attribute__((warn_unused_result)) bool linematch_open(linematch_reader *reader);
__attribute__((warn_unused_result)) bool linematch_close(linematch_reader *reader);
void linematch_settle(linematch_reader *reader);

__attribute__((warn_unused_result)) bool linematch_named_set(linematch_reader *reader, uint32_t sign);
__attribute__((warn_unused_result)) bool linematch_bracket(linematch_reader *reader);
__attribute__((warn_unused_result)) bool linematch_read_sign(linematch_reader *reader, uint32_t sign);

#endif
