#ifndef LIB_FMT_DESIGNFORM_DESIGNFORM_H
#define LIB_FMT_DESIGNFORM_DESIGNFORM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    DESIGNFORM_BYTES = 65536,
    DESIGNFORM_HASH_BYTES = 32,
    DESIGNFORM_NAME_BYTES = 64,
    DESIGNFORM_PATH_BYTES = 40,
    DESIGNFORM_FOLDER_BYTES = 128,
    DESIGNFORM_EVENTS = 64,
    DESIGNFORM_DRAFTS = 128,
    DESIGNFORM_FIELDS = 32,
    DESIGNFORM_CHILDREN = 32,
    DESIGNFORM_RULES = 64,
    DESIGNFORM_EXAMPLES = 32,
    DESIGNFORM_EXAMPLE_EVENTS = 16,
    DESIGNFORM_NOTES = 16,
    DESIGNFORM_PLACES = 32,
    DESIGNFORM_INTERFACES = 8,
    DESIGNFORM_PARTS = 64,
    DESIGNFORM_FILES = 512,
    DESIGNFORM_SINGLES = 7,
    DESIGNFORM_LINES = DESIGNFORM_SINGLES + 3 * DESIGNFORM_EVENTS + DESIGNFORM_DRAFTS + DESIGNFORM_CHILDREN + DESIGNFORM_RULES +
                       DESIGNFORM_EXAMPLES * (1 + DESIGNFORM_EXAMPLE_EVENTS) + 2 * DESIGNFORM_NOTES + 2 * DESIGNFORM_PLACES +
                       DESIGNFORM_INTERFACES
};

typedef enum designform_kind {
    DESIGNFORM_NO_KIND = 0,
    DESIGNFORM_ANALYSIS,
    DESIGNFORM_DESIGN,
    DESIGNFORM_CARD,
    DESIGNFORM_TREE,
    DESIGNFORM_SET,
    DESIGNFORM_RESULT,
    DESIGNFORM_KINDS
} designform_kind;

typedef enum designform_word {
    DESIGNFORM_NAME = 0,
    DESIGNFORM_GOAL,
    DESIGNFORM_FROM,
    DESIGNFORM_APP,
    DESIGNFORM_COMMIT,
    DESIGNFORM_TREE_ID,
    DESIGNFORM_CHANGES,
    DESIGNFORM_SEEN,
    DESIGNFORM_ONE_PERSON,
    DESIGNFORM_RELEASE,
    DESIGNFORM_IN,
    DESIGNFORM_OUT,
    DESIGNFORM_ON,
    DESIGNFORM_EVENT,
    DESIGNFORM_KEEPS,
    DESIGNFORM_LIMIT,
    DESIGNFORM_CHILD,
    DESIGNFORM_MODULE,
    DESIGNFORM_OUTSIDE,
    DESIGNFORM_RISK,
    DESIGNFORM_SCREEN,
    DESIGNFORM_SWITCH,
    DESIGNFORM_SKELETON,
    DESIGNFORM_FOLDER,
    DESIGNFORM_RULE,
    DESIGNFORM_RULE_RESULT,
    DESIGNFORM_EXAMPLE,
    DESIGNFORM_GIVEN,
    DESIGNFORM_WHEN,
    DESIGNFORM_THEN,
    DESIGNFORM_NEVER,
    DESIGNFORM_WHERE,
    DESIGNFORM_DONE,
    DESIGNFORM_NOT,
    DESIGNFORM_NEEDS,
    DESIGNFORM_PART,
    DESIGNFORM_FILE,
    DESIGNFORM_WORDS
} designform_word;

typedef enum designform_answer {
    DESIGNFORM_NOT_SAID = 0,
    DESIGNFORM_YES,
    DESIGNFORM_NO,
    DESIGNFORM_UNKNOWN
} designform_answer;

typedef enum designform_risk { DESIGNFORM_RISK_NOT_SAID = 0, DESIGNFORM_RISK_LOW, DESIGNFORM_RISK_HIGH } designform_risk;

typedef enum designform_reason {
    DESIGNFORM_OK = 0,
    DESIGNFORM_BAD_ARGUMENT,
    DESIGNFORM_BAD_SIZE,
    DESIGNFORM_BAD_BYTE,
    DESIGNFORM_BAD_SPACE,
    DESIGNFORM_CUT,
    DESIGNFORM_BAD_VERSION,
    DESIGNFORM_BAD_KIND,
    DESIGNFORM_UNKNOWN_WORD,
    DESIGNFORM_BAD_SHAPE,
    DESIGNFORM_BAD_NAME,
    DESIGNFORM_BAD_NUMBER,
    DESIGNFORM_BAD_VALUE,
    DESIGNFORM_BAD_FIELD,
    DESIGNFORM_BAD_HASH,
    DESIGNFORM_BAD_PATH,
    DESIGNFORM_BAD_TEST,
    DESIGNFORM_NO_TEXT,
    DESIGNFORM_TOO_MANY,
    DESIGNFORM_TWICE,
    DESIGNFORM_OUT_OF_PLACE,
    DESIGNFORM_NO_PARENT,
    DESIGNFORM_NO_RULE,
    DESIGNFORM_MISSING,
    DESIGNFORM_REASONS
} designform_reason;

typedef struct designform_line {
    core_str_t name;
    core_str_t other;
    core_str_t text;
    uint8_t hash[DESIGNFORM_HASH_BYTES];
    uint32_t number;
    uint32_t bytes;
    uint8_t word;
    uint8_t answer;
    uint8_t risk;
    uint8_t outside;
    uint8_t screen;
    uint8_t skeleton;
    uint8_t reserved[2];
} designform_line;

typedef struct designform {
    designform_kind kind;
    uint32_t count;
    designform_line lines[DESIGNFORM_LINES];
} designform;

typedef struct designform_refusal {
    designform_reason reason;
    uint32_t line;
    uint32_t column;
} designform_refusal;

__attribute__((warn_unused_result)) bool designform_read(core_str_t text, designform *form, designform_refusal *why);
__attribute__((warn_unused_result)) bool designform_write(const designform *form, core_buf_t *into);
__attribute__((warn_unused_result)) bool designform_hash(core_str_t text, uint8_t hash[DESIGNFORM_HASH_BYTES]);

__attribute__((warn_unused_result)) const designform_line *designform_next(const designform *form, designform_word word, const designform_line *after);
__attribute__((warn_unused_result)) const designform_line *designform_example_event(const designform *form, const designform_line *after);
__attribute__((warn_unused_result)) bool designform_field(core_str_t *rest, core_str_t *name, core_str_t *value);
__attribute__((warn_unused_result)) bool designform_listed(core_str_t *rest, core_str_t *event);
__attribute__((warn_unused_result)) const designform_line *designform_rule_without_example(const designform *form, const designform_line *after);

#endif
