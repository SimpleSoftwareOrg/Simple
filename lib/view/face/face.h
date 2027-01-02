#ifndef LIB_VIEW_FACE_FACE_H
#define LIB_VIEW_FACE_FACE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"

enum { FACE_COLLECT = 1, FACE_CHAIN = 2 };
enum { FACE_QUIET = 1, FACE_NOTED = 2, FACE_STORED = 3, FACE_NEVER = 4 };
enum { FACE_ASKED = 0, FACE_REQUEST = 1 };
enum { FACE_NORMAL = 1, FACE_NEEDED = 2, FACE_BROKEN = 3, FACE_PROVED = 4, FACE_ON_ITS_WAY = 5 };
enum { FACE_CHOICES_MAX = 16, FACE_SOURCES_MAX = 4, FACE_REASON_BYTES = 120, FACE_SHOWN_BYTES = 40, FACE_WORD_BYTES = 32 };

typedef enum {
    FACE_ARGUMENT_NUMBER = 0,
    FACE_ARGUMENT_NIGHT = 1,
    FACE_ARGUMENT_RANGE = 2,
    FACE_ARGUMENT_MONTH = 3,
    FACE_ARGUMENT_CHOICE = 4,
    FACE_ARGUMENT_PICK = 5,
    FACE_ARGUMENT_WORDS = 6,
    FACE_ARGUMENT_PLACE = 7
} face_argument_kind;

typedef struct face_argument {
    const char *name;
    const char *const *choices;
    int32_t least;
    int32_t most;
    uint16_t choice_count;
    uint16_t byte_limit;
    uint8_t kind;
    bool required;
    uint8_t reserved[2];
} face_argument;

typedef struct face_look {
    const char *read;
    const rows_table *thing;
    const char *first_module;
    const char *reason;
    const uint16_t *follow;
    const uint16_t *drop;
    const face_argument *arguments;
    uint16_t follow_count;
    uint16_t drop_count;
    uint16_t argument_count;
    uint8_t way;
    uint8_t class;
    uint8_t start;
    bool text_safe;
    uint8_t reserved[6];
} face_look;

typedef struct face_action {
    const char *name;
    const char *schema;
    bool read_only;
    uint8_t reserved[7];
} face_action;

typedef struct face_book {
    const face_look *looks;
    const char *const *deeds;
    const face_action *actions;
    uint16_t look_count;
    uint16_t deed_count;
    uint16_t action_count;
    uint8_t reserved[2];
} face_book;

typedef struct face_from {
    const char *argument;
    const char *source;
    const char *column;
} face_from;

typedef struct face_given {
    const char *argument;
    const char *parameter;
    const char *fixed;
} face_given;

typedef struct face_source {
    const char *name;
    const face_look *look;
    const face_from *from;
    const face_given *given;
    const char *const *also;
    uint16_t from_count;
    uint16_t given_count;
    uint16_t also_count;
    bool only;
    bool extra;
} face_source;

typedef struct face_state {
    const char *word;
    const char *shown;
    uint8_t tone;
    uint8_t reserved[7];
} face_state;

typedef struct face_states {
    const face_state *rows;
    uint32_t count;
    uint8_t reserved[4];
} face_states;

typedef enum {
    FACE_SOUND = 0,
    FACE_LOOK_BROKEN,
    FACE_LOOK_REASON,
    FACE_LOOK_THING,
    FACE_LOOK_UNKNOWN,
    FACE_LOOK_CHANGES,
    FACE_DEED_UNKNOWN,
    FACE_DEED_LOOKS,
    FACE_ACTION_FORGOTTEN,
    FACE_ACTION_TWICE,
    FACE_ARGUMENT_BROKEN,
    FACE_ARGUMENT_STRANGE,
    FACE_ARGUMENT_MISSING,
    FACE_ARGUMENT_DIFFERS,
    FACE_SCHEMA_BROKEN,
    FACE_SOURCE_BROKEN,
    FACE_SOURCE_UNKNOWN,
    FACE_SOURCE_LATER,
    FACE_SOURCE_COLUMN,
    FACE_SOURCE_ONLY,
    FACE_STATE_BROKEN,
    FACE_STATE_TWICE,
    FACE_STATE_TONES
} face_fault;

__attribute__((warn_unused_result)) face_fault face_look_check(const face_look *look);
__attribute__((warn_unused_result)) face_fault face_book_check(const face_book *book, core_arena_t *arena, const char **name);
__attribute__((warn_unused_result)) face_fault face_sources_check(const face_source *sources, uint32_t count, const char **name);
__attribute__((warn_unused_result)) face_fault face_states_check(const face_states *states, const char **word);
__attribute__((warn_unused_result)) const rows_field *face_column_named(const rows_table *thing, core_str_t path);
__attribute__((warn_unused_result)) const face_look *face_look_of(const face_book *book, core_str_t read);
__attribute__((warn_unused_result)) const face_state *face_state_of(const face_states *states, core_str_t word);

#endif
