#ifndef LIB_FMT_SHLINE_SHLINE_H
#define LIB_FMT_SHLINE_SHLINE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { SHLINE_BYTES = 65536, SHLINE_NODES = 512, SHLINE_DEPTH = 8, SHLINE_LOOKS = 4 * SHLINE_BYTES };

typedef enum shline_answer { SHLINE_READ = 0, SHLINE_NOT_OURS, SHLINE_BROKEN } shline_answer;

typedef enum shline_reason {
    SHLINE_FINE = 0,
    SHLINE_OTHER_FORM,
    SHLINE_TOO_LARGE,
    SHLINE_QUOTE_OPEN,
    SHLINE_NAME_OPEN,
    SHLINE_WORD_MISSING,
    SHLINE_COMMAND_MISSING,
    SHLINE_END_MISSING,
    SHLINE_OUT_OF_PLACE
} shline_reason;

typedef enum shline_kind {
    SHLINE_LIST = 0,
    SHLINE_PIPE,
    SHLINE_COMMAND,
    SHLINE_GROUP,
    SHLINE_FOR,
    SHLINE_IF,
    SHLINE_ASSIGN,
    SHLINE_WORD,
    SHLINE_REDIRECT,
    SHLINE_BODY,
    SHLINE_TEXT,
    SHLINE_VARIABLE,
    SHLINE_STATUS,
    SHLINE_STAR,
    SHLINE_QUESTION,
    SHLINE_CLASS,
    SHLINE_BRACE,
    SHLINE_CHOICE
} shline_kind;

typedef enum shline_join { SHLINE_ALWAYS = 0, SHLINE_AND, SHLINE_OR } shline_join;

typedef enum shline_flow { SHLINE_NO_FLOW = 0, SHLINE_INPUT, SHLINE_OUTPUT, SHLINE_APPEND, SHLINE_COPY, SHLINE_HERE } shline_flow;

typedef struct shline_node {
    shline_kind kind;
    shline_join join;
    shline_flow flow;
    uint32_t place;
    uint32_t text;
    uint32_t length;
    uint16_t end;
    uint16_t body;
    uint8_t channel;
    uint8_t source;
    bool negated;
    bool quoted;
} shline_node;

typedef struct shline {
    shline_answer answer;
    shline_reason reason;
    uint32_t place;
    uint32_t used;
    uint16_t count;
    shline_node nodes[SHLINE_NODES];
    char text[SHLINE_BYTES];
} shline;

__attribute__((warn_unused_result)) shline_answer shline_read(shline *line, core_str_t source);
__attribute__((warn_unused_result)) core_str_t shline_text(const shline *line, uint16_t node);

#endif
