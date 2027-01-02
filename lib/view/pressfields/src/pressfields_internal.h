#ifndef LIB_VIEW_PRESSFIELDS_SRC_PRESSFIELDS_INTERNAL_H
#define LIB_VIEW_PRESSFIELDS_SRC_PRESSFIELDS_INTERNAL_H

#include "lib/fmt/jw/jw.h"
#include "lib/view/pressfields/pressfields.h"

enum { PRESSFIELDS_CENTS = 100, PRESSFIELDS_THOUSANDTHS = 1000, PRESSFIELDS_NUMBER_BYTES = 32 };

typedef struct pressfields_typed {
    core_str_t text;
    bool sound;
    uint8_t reserved[7];
    char room[PRESSFIELDS_NUMBER_BYTES];
} pressfields_typed;

typedef struct pressfields_put {
    json_writer_t *writer;
    core_buf_t *clean;
    form_sentence *said;
} pressfields_put;

typedef struct pressfields_row_spot {
    core_str_t field;
    core_str_t cell;
    uint32_t row;
    bool has_row;
    uint8_t reserved[3];
} pressfields_row_spot;

__attribute__((warn_unused_result)) form_rc pressfields_value(const pressfields_field *field, core_str_t typed, const pressfields_put *put);
__attribute__((warn_unused_result)) bool pressfields_is_empty(const json_value_t *value);
void pressfields_typed_of(const pressfields_field *field, const json_value_t *value, pressfields_typed *typed);
void pressfields_row_say(form_sentence *said, uint32_t row, const char *lead);
void pressfields_note_at(pressfields_faults *faults, pressfields_row_spot spot, const form_sentence *said);
__attribute__((warn_unused_result)) bool pressfields_describe_one(pressfields_field *field, const json_value_t *property,
                                                                   const pressfields_hint *hint);
__attribute__((warn_unused_result)) bool pressfields_describe_rows(pressfields_field *field, const json_value_t *property,
                                                                    const pressfields_action *action, core_arena_t *arena);
__attribute__((warn_unused_result)) bool pressfields_rows_known(const pressfields_field *field, const json_value_t *value);
void pressfields_rows_read(const pressfields_field *field, const pressfields_given *given, core_buf_t *arguments, pressfields_faults *faults);
void pressfields_put_key(core_buf_t *arguments, core_str_t name, bool comma);

#endif
