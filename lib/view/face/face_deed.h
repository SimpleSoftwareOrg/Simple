#ifndef LIB_VIEW_FACE_FACE_DEED_H
#define LIB_VIEW_FACE_FACE_DEED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    FACE_FIELDS_MAX = 64,
    FACE_FIELDS_SEEN_MAX = 14,
    FACE_FIELD_CHOICES_MAX = 16,
    FACE_VERB_LETTERS = 24,
    FACE_HINT_LETTERS = 80,
    FACE_FIXED = 4,
    FACE_PROOF_ARGUMENTS = 2,
    FACE_PROOF_COLUMNS = 6,
    FACE_RAISES = 2
};

typedef enum { FACE_DONE_AT_ONCE = 0, FACE_ASKED_ONCE = 1, FACE_ASKED_WITH_CARE = 2, FACE_TYPED_FIRST = 3, FACE_NOT_OFFERED = 4 } face_danger;
typedef enum { FACE_HARMLESS = 1, FACE_REFUSED = 2, FACE_BOOKS_TWICE = 3 } face_twice;
typedef enum { FACE_AT_ONCE = 1, FACE_REQUESTED = 2 } face_finish;
typedef enum { FACE_OPTIONAL = 0, FACE_REQUIRED = 1, FACE_REQUIRED_WHEN_NEW = 2 } face_required;
typedef enum { FACE_STAYS = 0, FACE_CLEARED = 1, FACE_WHOLE_LIST = 2 } face_left_out;

typedef enum {
    FACE_WORDS = 1,
    FACE_LONG = 2,
    FACE_TEXT = 3,
    FACE_MONEY = 4,
    FACE_DECIMAL = 5,
    FACE_NUMBER = 6,
    FACE_DAY = 7,
    FACE_CLOCK = 8,
    FACE_MOMENT = 9,
    FACE_CHOICE = 10,
    FACE_CHOICES = 11,
    FACE_YES = 12,
    FACE_PICK = 13,
    FACE_ROWS = 14
} face_field_kind;

typedef enum {
    FACE_UNIT_NONE = 0,
    FACE_UNIT_CENTS = 1,
    FACE_UNIT_EURO = 2,
    FACE_UNIT_SECONDS = 3,
    FACE_UNIT_MINUTES = 4,
    FACE_UNIT_HOURS = 5,
    FACE_UNIT_DAYS = 6,
    FACE_UNIT_UTC = 7
} face_unit;

typedef struct face_choice {
    const char *sent;
    const char *shown;
} face_choice;

typedef struct face_when {
    const char *argument;
    const char *value;
} face_when;

typedef struct face_field {
    const char *argument;
    const char *label;
    const char *hint;
    const char *from_column;
    const char *picker;
    const face_choice *choices;
    face_when when;
    int64_t low;
    int64_t high;
    uint32_t byte_limit;
    uint16_t row_limit;
    uint16_t choice_count;
    uint8_t kind;
    uint8_t unit;
    uint8_t required;
    uint8_t left_out;
    uint8_t part;
    uint8_t class;
    uint8_t reserved[2];
} face_field;

typedef struct face_fixed {
    const char *argument;
    const char *column;
} face_fixed;

typedef struct face_proof_argument {
    const char *argument;
    const char *from;
} face_proof_argument;

typedef struct face_raise {
    const char *argument;
    const char *value;
    uint8_t danger;
    uint8_t reserved[7];
} face_raise;

typedef struct face_text_ask {
    core_str_t row_id;
    uint32_t version;
    uint8_t reserved[4];
} face_text_ask;

typedef bool (*face_text_fn)(const void *state, const face_text_ask *ask, core_str_t *text);

typedef struct face_deed {
    const char *action;
    const char *verb;
    const char *ask;
    const char *never_reason;
    const char *warning;
    const char *proof_read;
    const char *undo;
    const char *typed;
    const char *refusal_open_reason;
    const face_field *fields;
    face_text_fn text_of;
    face_fixed fixed[FACE_FIXED];
    face_proof_argument proof_arguments[FACE_PROOF_ARGUMENTS];
    const char *proof_columns[FACE_PROOF_COLUMNS];
    face_raise raise[FACE_RAISES];
    uint16_t field_count;
    uint8_t danger;
    uint8_t twice;
    uint8_t finish;
    uint8_t served;
    uint8_t numbered;
    uint8_t form_is_question;
    uint8_t typed_is_word;
    uint8_t reserved[7];
} face_deed;

typedef struct face_deeds {
    const face_deed *const *parts;
    const size_t *part_counts;
    size_t part_count;
} face_deeds;

typedef struct face_deed_action {
    const char *name;
    bool writes;
    uint8_t reserved[7];
} face_deed_action;

typedef struct face_deed_argument {
    const char *action;
    const char *argument;
    const char *const *choices;
    int64_t low;
    int64_t high;
    uint32_t byte_limit;
    uint16_t choice_count;
    bool required;
    uint8_t reserved[1];
} face_deed_argument;

typedef struct face_deed_exact {
    const char *action;
    const char *argument;
} face_deed_exact;

typedef struct face_deed_names {
    const char *const *rows;
    size_t count;
} face_deed_names;

typedef struct face_deed_facts {
    const face_deed_action *actions;
    size_t action_count;
    const face_deed_argument *arguments;
    size_t argument_count;
    const face_deed_exact *exact;
    size_t exact_count;
    face_deed_names looks;
    face_deed_names tried;
    face_deed_names places;
} face_deed_facts;

typedef enum {
    FACE_DEED_SOUND = 0,
    FACE_DEED_NO_ROW = 1,
    FACE_DEED_TWO_ROWS = 2,
    FACE_DEED_NOT_A_CHANGE = 3,
    FACE_DEED_NEVER_WITHOUT_REASON = 4,
    FACE_DEED_LOOK_CHANGES = 5,
    FACE_DEED_OLD_VALUE_UNSEEN = 6,
    FACE_DEED_BOOKS_WITHOUT_NUMBER = 7,
    FACE_DEED_NO_WARNING = 8,
    FACE_DEED_SCHEMA_DIFFERS = 9,
    FACE_DEED_ID_NOT_SENT = 10,
    FACE_DEED_FIXED_WITHOUT_COLUMN = 11,
    FACE_DEED_BOOKS_UNASKED = 12,
    FACE_DEED_TOO_MANY_FIELDS = 13,
    FACE_DEED_RAISE_WRONG = 14,
    FACE_DEED_WORD_NOT_FOR_PEOPLE = 15,
    FACE_DEED_MONEY_WITHOUT_UNIT = 16,
    FACE_DEED_TYPED_WRONG = 17,
    FACE_DEED_UNDO_NOT_SERVED = 18,
    FACE_DEED_NO_STATE_BEFORE = 19,
    FACE_DEED_NOT_TRIED = 20,
    FACE_DEED_NO_PLACE = 21,
    FACE_DEED_TEXT_WRONG = 22,
    FACE_DEED_BAD_ROW = 23,
    FACE_DEED_BAD_FIELD = 24,
    FACE_DEED_NOT_SAID_HOW_TO_ASK = 25,
    FACE_DEED_OPEN_WITHOUT_REASON = 26
} face_deed_rc;

typedef struct face_deed_fault {
    const char *action;
    const char *says;
    face_deed_rc code;
    uint8_t reserved[4];
} face_deed_fault;

__attribute__((warn_unused_result)) const face_deed *face_deed_named(const face_deeds *deeds, const char *action);
__attribute__((warn_unused_result)) bool face_deed_word_for_people(const char *text);
__attribute__((warn_unused_result)) face_deed_rc face_deeds_check(const face_deeds *deeds, const face_deed_facts *facts, face_deed_fault *fault);

#endif
