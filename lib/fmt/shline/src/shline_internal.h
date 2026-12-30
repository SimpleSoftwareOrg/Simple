#ifndef LIB_FMT_SHLINE_SRC_SHLINE_INTERNAL_H
#define LIB_FMT_SHLINE_SRC_SHLINE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/shline/shline.h"
enum { SHLINE_ESCAPED_BYTES = sizeof "\\n" - 1 };


typedef enum shline_state {
    SHLINE_OPENED = 0,
    SHLINE_NEXT,
    SHLINE_JOINED,
    SHLINE_PIPED,
    SHLINE_NEGATED,
    SHLINE_SAID,
    SHLINE_CLOSED
} shline_state;

typedef enum shline_part { SHLINE_ROOT = 0, SHLINE_INSIDE, SHLINE_TURN, SHLINE_CONDITION, SHLINE_THEN_PART, SHLINE_ELSE_PART } shline_part;

typedef enum shline_mode { SHLINE_ARGUMENT = 0, SHLINE_VALUE, SHLINE_TARGET, SHLINE_MARK } shline_mode;

typedef enum shline_sign {
    SHLINE_SIGN_NONE = 0,
    SHLINE_SIGN_FOREIGN,
    SHLINE_SIGN_STRAY,
    SHLINE_SIGN_NOT,
    SHLINE_SIGN_GROUP,
    SHLINE_SIGN_FOR,
    SHLINE_SIGN_IN,
    SHLINE_SIGN_DO,
    SHLINE_SIGN_DONE,
    SHLINE_SIGN_IF,
    SHLINE_SIGN_THEN,
    SHLINE_SIGN_ELSE_IF,
    SHLINE_SIGN_ELSE,
    SHLINE_SIGN_FI
} shline_sign;

typedef struct shline_cursor {
    const char *bytes;
    size_t cur;
    size_t stop;
} shline_cursor;

typedef struct shline_frame {
    shline_part part;
    shline_state state;
    shline_join join;
    uint16_t form;
    uint16_t list;
    uint16_t pipe;
    uint16_t last;
} shline_frame;

typedef struct shline_choice {
    uint16_t brace;
    uint16_t choice;
} shline_choice;

typedef struct shline_reader {
    shline *line;
    shline_cursor cursor;
    size_t word;
    size_t bare;
    size_t begin;
    size_t looks;
    uint16_t piece;
    uint16_t here;
    uint8_t depth;
    uint8_t braces;
    bool behind;
    shline_answer answer;
    shline_reason reason;
    size_t place;
    shline_frame frames[SHLINE_DEPTH + 1];
    shline_choice choices[SHLINE_DEPTH];
} shline_reader;

__attribute__((warn_unused_result)) uint8_t shline_look(shline_cursor *cursor);
__attribute__((warn_unused_result)) uint8_t shline_take(shline_cursor *cursor);
void shline_pass(shline_cursor *cursor);
__attribute__((warn_unused_result)) uint8_t shline_blanks(shline_cursor *cursor);
__attribute__((warn_unused_result)) uint8_t shline_before(const shline_cursor *cursor);
void shline_skip(shline_cursor *cursor);
__attribute__((warn_unused_result)) bool shline_one_of(uint8_t byte, const char *bytes);
__attribute__((warn_unused_result)) bool shline_ends_word(uint8_t byte);
__attribute__((warn_unused_result)) bool shline_begins_name(uint8_t byte);
__attribute__((warn_unused_result)) bool shline_in_name(uint8_t byte);
__attribute__((warn_unused_result)) bool shline_is_flow(shline_cursor cursor);
__attribute__((warn_unused_result)) bool shline_opens_process(shline_cursor cursor);
__attribute__((warn_unused_result)) shline_sign shline_keyword(shline_cursor *cursor);

__attribute__((warn_unused_result)) bool shline_refuse(shline_reader *reader, size_t place);
__attribute__((warn_unused_result)) bool shline_limit(shline_reader *reader, size_t place);
__attribute__((warn_unused_result)) bool shline_break(shline_reader *reader, shline_reason reason, size_t place);
__attribute__((warn_unused_result)) bool shline_add(shline_reader *reader, shline_kind kind, uint16_t *node);
void shline_close(shline_reader *reader, uint16_t node);
void shline_store(shline_reader *reader, uint16_t node, uint8_t byte);
__attribute__((warn_unused_result)) bool shline_open_text(shline_reader *reader);
__attribute__((warn_unused_result)) bool shline_put(shline_reader *reader, uint8_t byte);

__attribute__((warn_unused_result)) bool shline_word(shline_reader *reader, shline_mode mode);
__attribute__((warn_unused_result)) bool shline_soft(shline_reader *reader, const char *escapes);
__attribute__((warn_unused_result)) bool shline_dollar(shline_reader *reader, bool quoted);
__attribute__((warn_unused_result)) bool shline_pattern(shline_reader *reader, shline_mode mode);
__attribute__((warn_unused_result)) bool shline_redirect(shline_reader *reader);
__attribute__((warn_unused_result)) bool shline_command(shline_reader *reader);
__attribute__((warn_unused_result)) bool shline_line_end(shline_reader *reader);
__attribute__((warn_unused_result)) bool shline_bodies(shline_reader *reader);
__attribute__((warn_unused_result)) bool shline_for_head(shline_reader *reader, uint16_t form);
__attribute__((warn_unused_result)) uint8_t shline_next(shline_reader *reader);
__attribute__((warn_unused_result)) bool shline_steps(shline_reader *reader);

#endif
