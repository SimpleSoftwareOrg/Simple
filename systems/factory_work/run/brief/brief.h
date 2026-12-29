#ifndef SYSTEMS_FACTORY_WORK_RUN_BRIEF_BRIEF_H
#define SYSTEMS_FACTORY_WORK_RUN_BRIEF_BRIEF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jpull/jpull.h"

enum {
    BRIEF_STEPS = 6,
    BRIEF_PROGRAMS = 4,
    BRIEF_FIELD_FIRST = 9,
    BRIEF_STEP_SHIFT = 56,
    BRIEF_MARK_SHIFT = 62,
    BRIEF_STEP_FIELD = 63,
    BRIEF_HEX_BYTES = 40,
    BRIEF_HASH_BYTES = 32,
    BRIEF_HASH_HEX = 64,
    BRIEF_TITLE_MAX = 1024,
    BRIEF_LABELS_MAX = 1024,
    BRIEF_BODY_MAX = 65536,
    BRIEF_DECISIONS_MAX = 8192,
    BRIEF_DONE_MAX = 6144,
    BRIEF_RULES_MAX = 16384,
    BRIEF_NOTE_MAX = 2048,
    BRIEF_TEXT_MAX = 49152,
    BRIEF_JSON_DEPTH = 4
};

typedef enum brief_step {
    BRIEF_STEP_ISSUE = 0,
    BRIEF_STEP_HEAD = 1,
    BRIEF_STEP_RULES = 2,
    BRIEF_STEP_STORE = 3,
    BRIEF_STEP_PUT = 4,
    BRIEF_STEP_SCAN = 5
} brief_step;

typedef enum brief_program {
    BRIEF_PROGRAM_ISSUE = 0,
    BRIEF_PROGRAM_HEAD = 1,
    BRIEF_PROGRAM_RULES = 2,
    BRIEF_PROGRAM_PUT = 3
} brief_program;

typedef enum brief_result {
    BRIEF_OK = 0,
    BRIEF_BAD_ISSUE = 1,
    BRIEF_NO_DONE = 2,
    BRIEF_BAD_RULES = 3,
    BRIEF_OUTSIDER = 4,
    BRIEF_PULL = 5
} brief_result;

typedef enum brief_author {
    BRIEF_AUTHOR_UNKNOWN = 0,
    BRIEF_AUTHOR_INSIDE = 1,
    BRIEF_AUTHOR_OUTSIDE = 2
} brief_author;

typedef enum brief_sort {
    BRIEF_SORT_UNKNOWN = 0,
    BRIEF_SORT_ISSUE = 1,
    BRIEF_SORT_PULL = 2
} brief_sort;

typedef struct brief_card {
    uint32_t title_len;
    uint32_t labels_len;
    uint32_t body_len;
    uint16_t author;
    uint16_t sort;
    char title[BRIEF_TITLE_MAX];
    char labels[BRIEF_LABELS_MAX];
    char body[BRIEF_BODY_MAX];
    char decisions[BRIEF_DECISIONS_MAX];
    uint32_t decisions_len;
    uint32_t decisions_more;
    uint32_t decisions_changed;
    uint32_t comments_missing;
} brief_card;

typedef struct brief_reader {
    jpull_t parser;
    uint32_t depth;
    uint32_t field;
    uint32_t seen;
    bool name;
    char scratch[BRIEF_BODY_MAX];
} brief_reader;

typedef struct brief_input {
    const brief_card *card;
    const char *rules;
    size_t rules_len;
    const char *checks;
    size_t checks_len;
    const char *base;
    uint32_t issue;
    uint32_t wall_limit_ms;
    uint32_t step_limit;
    const char *note;
    size_t note_len;
} brief_input;

typedef struct brief_done {
    size_t first;
    size_t end;
} brief_done;

typedef struct brief_rules {
    const char *agents;
    size_t agents_len;
    const char *checks;
    size_t checks_len;
} brief_rules;

extern const char *const brief_programs[BRIEF_PROGRAMS];
extern const char brief_scan_program[];
extern const char brief_gh_dir[];
extern const char brief_mirror_dir[];
extern const char brief_dir[];
extern const char brief_file[];
extern const char brief_rules_tree[];

__attribute__((warn_unused_result)) bool brief_run_id_ok(uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t brief_step_id(uint64_t run_id, uint8_t step);
__attribute__((warn_unused_result)) bool brief_is_step(uint64_t run_id);
__attribute__((warn_unused_result)) uint8_t brief_step_of(uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t brief_target_of(uint64_t run_id);
__attribute__((warn_unused_result)) uint8_t brief_program_of(uint8_t step);
__attribute__((warn_unused_result)) const char *brief_program_name(uint8_t step);
void brief_hex(const uint8_t *hash, char *hex);
__attribute__((warn_unused_result)) bool brief_card_read(brief_reader *reader, const unsigned char *bytes, size_t len, brief_card *card);
__attribute__((warn_unused_result)) bool brief_note_ok(const char *note, size_t len);
__attribute__((warn_unused_result)) bool brief_done_find(const char *body, size_t len, brief_done *done);
__attribute__((warn_unused_result)) bool brief_rules_read(const char *bytes, size_t len, brief_rules *rules);
__attribute__((warn_unused_result)) uint8_t brief_render(const brief_input *input, char *text, size_t cap, size_t *len);

#endif
