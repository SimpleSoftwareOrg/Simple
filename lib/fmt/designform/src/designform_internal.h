#ifndef LIB_FMT_DESIGNFORM_SRC_DESIGNFORM_INTERNAL_H
#define LIB_FMT_DESIGNFORM_SRC_DESIGNFORM_INTERNAL_H

#include <stddef.h>

#include "lib/fmt/designform/designform.h"

enum { DESIGNFORM_SLOTS = 14 };

typedef enum designform_slot {
    SLOT_END = 0,
    SLOT_NAME,
    SLOT_APP,
    SLOT_RULE,
    SLOT_EXAMPLE,
    SLOT_THING,
    SLOT_PATH,
    SLOT_FOLDER,
    SLOT_ID,
    SLOT_OTHER,
    SLOT_PARTNER,
    SLOT_PARENT,
    SLOT_OF_RULE,
    SLOT_TEXT,
    SLOT_REASON,
    SLOT_PROOF,
    SLOT_TYPES,
    SLOT_VALUES,
    SLOT_SOME_VALUES,
    SLOT_LIST,
    SLOT_HASH,
    SLOT_BYTES,
    SLOT_ANSWER,
    SLOT_CHECKED,
    SLOT_RISK,
    SLOT_OUTSIDE,
    SLOT_SCREEN,
    SLOT_SKELETON,
    WORD_PERSON,
    WORD_OUTSIDE,
    WORD_FROM,
    WORD_TO,
    WORD_GIVES,
    WORD_DRAFT,
    WORD_FOR,
    WORD_PARENT,
    WORD_RISK,
    WORD_SCREEN,
    WORD_SKELETON,
    WORD_GOAL,
    SLOT_COUNT
} designform_slot;

typedef enum designform_once { MANY = 0, ONE_NAME, ONE_PAIR } designform_once;

typedef struct designform_row {
    const char *word;
    uint8_t kinds;
    uint8_t once;
    uint16_t least;
    uint16_t most;
    uint8_t slots[DESIGNFORM_SLOTS];
} designform_row;

typedef struct designform_cursor {
    core_str_t line;
    size_t at;
    uint32_t number;
    designform_refusal *why;
} designform_cursor;

extern const char *const designform_kind_words[DESIGNFORM_KINDS];
extern const designform_row designform_rows[DESIGNFORM_WORDS];

__attribute__((warn_unused_result)) bool designform_fits_kind(const designform_row *row, designform_kind kind);
__attribute__((warn_unused_result)) const char *designform_choice(uint32_t slot, uint32_t value);
__attribute__((warn_unused_result)) const char *designform_stand_in(uint32_t slot);
__attribute__((warn_unused_result)) core_str_t *designform_span(designform_line *line, uint32_t slot);
__attribute__((warn_unused_result)) uint8_t *designform_mark(designform_line *line, uint32_t slot);
__attribute__((warn_unused_result)) bool designform_same(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool designform_is_example_event(uint32_t word);

__attribute__((warn_unused_result)) size_t designform_bad_byte(core_str_t text);
__attribute__((warn_unused_result)) designform_reason designform_check_token(uint32_t slot, core_str_t text);
__attribute__((warn_unused_result)) designform_reason designform_check_rest(const designform_line *line, uint32_t slot, core_str_t text, size_t *fault);

__attribute__((warn_unused_result)) bool designform_refuse(const designform_cursor *cursor, designform_reason reason, size_t place);
__attribute__((warn_unused_result)) bool designform_admit(const designform *form, const designform_line *line, const designform_cursor *cursor);
__attribute__((warn_unused_result)) bool designform_whole(const designform *form, const designform_cursor *end);

#endif
