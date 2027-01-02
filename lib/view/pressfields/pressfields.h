#ifndef LIB_VIEW_PRESSFIELDS_PRESSFIELDS_H
#define LIB_VIEW_PRESSFIELDS_PRESSFIELDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/form/form_read.h"

enum {
    PRESSFIELDS_MAX = 24,
    PRESSFIELDS_CHOICES_MAX = FORM_CHOICES_MOST,
    PRESSFIELDS_WORDS_BYTES = 400,
    PRESSFIELDS_ARENA_BYTES = 65536,
    PRESSFIELDS_ROWS_MAX = 64,
    PRESSFIELDS_CELLS_MAX = 12,
    PRESSFIELDS_IGNORED_MAX = 24,
    PRESSFIELDS_FAULTS_MAX = 64,
    PRESSFIELDS_ID_BYTES = 68,
    PRESSFIELDS_PAYLOAD_MAX = 16384
};
enum { PRESSFIELDS_CLEAN_BYTES = 1024 };

typedef enum {
    PRESSFIELDS_AS_DECLARED = 0,
    PRESSFIELDS_WORDS = 1,
    PRESSFIELDS_LONG = 2,
    PRESSFIELDS_NUMBER = 3,
    PRESSFIELDS_DECIMAL = 4,
    PRESSFIELDS_MONEY = 5,
    PRESSFIELDS_YES = 6,
    PRESSFIELDS_CHOICE = 7,
    PRESSFIELDS_DAY = 8,
    PRESSFIELDS_MONTH = 9,
    PRESSFIELDS_CLOCK = 10,
    PRESSFIELDS_NOT_HERE = 11,
    PRESSFIELDS_ROWS = 12
} pressfields_kind;

typedef enum { PRESSFIELDS_PERSON = 0, PRESSFIELDS_THING = 1, PRESSFIELDS_SEEN = 2, PRESSFIELDS_SERVER = 3 } pressfields_filled;

enum { PRESSFIELDS_HINT_ROW_ID = 1, PRESSFIELDS_HINT_DISPLAY = 2, PRESSFIELDS_HINT_KEEP_ROW = 4 };

typedef struct pressfields_hint {
    const char *argument;
    const char *read;
    uint32_t byte_limit;
    uint8_t kind;
    uint8_t filled;
    uint8_t least;
    uint8_t flags;
    const char *cell;
} pressfields_hint;

typedef struct pressfields_action {
    const char *schema;
    const pressfields_hint *hints;
    uint32_t hint_count;
    uint8_t reserved[4];
} pressfields_action;

typedef struct pressfields_cells pressfields_cells;

typedef struct pressfields_field {
    core_str_t name;
    const json_value_t *choices;
    const char *read;
    const pressfields_cells *cells;
    int64_t low;
    int64_t high;
    uint32_t byte_least;
    uint32_t byte_limit;
    uint8_t kind;
    uint8_t filled;
    bool required;
    uint8_t reserved[5];
} pressfields_field;

struct pressfields_cells {
    pressfields_field row_id;
    pressfields_field items[PRESSFIELDS_CELLS_MAX];
    core_str_t ignored[PRESSFIELDS_IGNORED_MAX];
    uint32_t count;
    uint32_t ignored_count;
    uint32_t row_limit;
    uint32_t min_rows;
    bool keep_row;
    uint8_t reserved[7];
};

typedef struct pressfields {
    pressfields_field rows[PRESSFIELDS_MAX];
    uint32_t count;
    uint8_t reserved[4];
} pressfields;

typedef struct pressfields_given {
    const json_value_t *fields;
    const json_value_t *sent;
    core_str_t thing;
    core_str_t seen;
} pressfields_given;

typedef struct pressfields_fault {
    core_str_t name;
    core_str_t cell;
    uint32_t row;
    bool has_row;
    uint8_t reserved[3];
    form_sentence said;
} pressfields_fault;

typedef struct pressfields_work {
    char trial[PRESSFIELDS_CLEAN_BYTES];
    char clean[PRESSFIELDS_CLEAN_BYTES];
    char sent_trial[PRESSFIELDS_CLEAN_BYTES];
    char sent_clean[PRESSFIELDS_CLEAN_BYTES];
    char row_id[PRESSFIELDS_ID_BYTES];
    char row_ids[PRESSFIELDS_ROWS_MAX][PRESSFIELDS_ID_BYTES];
    form_sentence said;
} pressfields_work;

typedef struct pressfields_faults {
    pressfields_fault rows[PRESSFIELDS_FAULTS_MAX];
    uint32_t count;
    uint32_t more;
    pressfields_work work;
} pressfields_faults;

typedef enum { PRESSFIELDS_READ = 0, PRESSFIELDS_FAULTS = 1, PRESSFIELDS_STRANGE = 2 } pressfields_rc;

__attribute__((warn_unused_result)) bool pressfields_describe(pressfields *fields, const pressfields_action *action, core_arena_t *arena);
__attribute__((warn_unused_result)) const pressfields_field *pressfields_named(const pressfields *fields, core_str_t name);
__attribute__((warn_unused_result)) const pressfields_field *pressfields_cell_named(const pressfields_field *field, core_str_t name);
__attribute__((warn_unused_result)) bool pressfields_put_money(core_buf_t *out, int64_t cents);
__attribute__((warn_unused_result)) const char *pressfields_kind_word(uint8_t kind);
__attribute__((warn_unused_result)) pressfields_rc pressfields_read(const pressfields *fields, const pressfields_given *given, core_buf_t *arguments,
                                                                    pressfields_faults *faults);

#endif
