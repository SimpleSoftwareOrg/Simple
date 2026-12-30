#ifndef SYSTEMS_FACTORY_CREW_WORK_MARKS_MARKS_H
#define SYSTEMS_FACTORY_CREW_WORK_MARKS_MARKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/scorebook/scorebook.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"

enum {
    MARKS_CELLS_MOST = 64,
    MARKS_MODELS_MOST = 64,
    MARKS_EXAMS_MOST = 64,
    MARKS_ROLES_MOST = 64,
    MARKS_RUNS_MOST = 4096,
    MARKS_FACTORY_OWNERS = 8,
    MARKS_TRIAL_EVERY = 10,
    MARKS_ARM_MOST = 32,
    MARKS_NUMBER_DIGITS_MOST = 15,
    MARKS_BOOK_BYTES = 528504
};

enum {
    MARKS_FIELD_HEAD = 0,
    MARKS_FIELD_VERSION = 1,
    MARKS_FIELD_DIGEST = 2,
    MARKS_FIELD_JOB = 3,
    MARKS_FIELD_VENDOR = 4,
    MARKS_FIELD_PROGRAM = 5,
    MARKS_FIELD_MODEL = 6,
    MARKS_FIELD_EFFORT = 7,
    MARKS_FIELD_ARM = 8,
    MARKS_FIELD_RIGHT = 9,
    MARKS_FIELD_ASKED = 10,
    MARKS_FIELD_SECONDS = 11,
    MARKS_FIELD_TOKENS = 12,
    MARKS_FIELD_PRICE = 13,
    MARKS_FIELD_END = 14
};

enum {
    MARKS_EXAM_OK = 0,
    MARKS_EXAM_EMPTY = 1,
    MARKS_EXAM_BAD_HEAD = 2,
    MARKS_EXAM_BAD_VERSION = 3,
    MARKS_EXAM_BAD_KEY = 4,
    MARKS_EXAM_BAD_VALUE = 5,
    MARKS_EXAM_TOO_LONG = 6,
    MARKS_EXAM_OVERFLOW = 7,
    MARKS_EXAM_MISSING = 8,
    MARKS_EXAM_EXTRA = 9,
    MARKS_EXAM_RIGHT_OVER_ASKED = 10,
    MARKS_EXAM_ASKED_ZERO = 11
};

typedef struct marks_key {
    const char *model;
    uint16_t model_bytes;
    uint8_t job;
    uint8_t work_class;
    uint8_t reserved[4];
} marks_key;

typedef struct marks_model {
    uint32_t model_num;
    uint16_t model_bytes;
    uint16_t reserved;
    char model[CREW_MODEL_MOST];
} marks_model;

typedef struct marks_exam {
    uint64_t number;
    uint8_t digest[CREW_DIGEST_BYTES];
    uint64_t tokens;
    uint64_t list_price;
    uint32_t seconds;
    uint16_t right;
    uint16_t asked;
    uint8_t job;
    uint8_t program;
    uint8_t effort;
    uint8_t vendor;
    uint16_t model_bytes;
    uint8_t reserved[2];
    char model[CREW_MODEL_MOST];
} marks_exam;

typedef struct marks_role {
    uint64_t person;
    uint64_t exam;
    uint32_t model_num;
    uint16_t model_bytes;
    uint8_t job;
    uint8_t work_class;
    uint8_t rung;
    uint8_t program;
    uint8_t effort;
    uint8_t vendor;
    uint8_t not_examined;
    uint8_t used;
    uint8_t reserved[2];
    char model[CREW_MODEL_MOST];
} marks_role;

typedef struct marks_run {
    uint64_t run;
    uint64_t item;
    uint64_t price;
    uint32_t share_ppm;
    uint32_t model_num;
    uint8_t job;
    uint8_t work_class;
    uint8_t has_cost;
    uint8_t has_price;
    uint8_t has_share;
    uint8_t detached;
    uint8_t reserved[2];
} marks_run;

typedef struct marks_piece_total {
    uint64_t price_low;
    uint64_t price_high;
    uint64_t share_ppm;
} marks_piece_total;

typedef struct marks_gone {
    int64_t landed_us[SCOREBOOK_ENOUGH];
    uint32_t landed;
    uint32_t failed;
} marks_gone;

typedef struct marks_exam_err {
    uint64_t asked;
    uint32_t offset;
    uint8_t field;
    uint8_t code;
    uint8_t reserved[2];
} marks_exam_err;

typedef struct marks_exam_parsed {
    uint8_t digest[CREW_DIGEST_BYTES];
    uint64_t tokens;
    uint64_t list_price;
    uint32_t seconds;
    uint16_t right;
    uint16_t asked;
    uint16_t model_bytes;
    uint16_t arm_bytes;
    uint8_t job;
    uint8_t vendor;
    uint8_t program;
    uint8_t effort;
    uint8_t tokens_known;
    uint8_t price_known;
    uint8_t reserved[6];
    char model[CREW_MODEL_MOST];
    char arm[MARKS_ARM_MOST];
} marks_exam_parsed;

typedef struct marks_pick {
    uint64_t turn;
    int64_t now_us;
    uint8_t job;
    uint8_t work_class;
    uint8_t reserved[6];
} marks_pick;

typedef struct marks_pair {
    const marks_key *left;
    const marks_key *right;
} marks_pair;

typedef struct marks_choice {
    uint64_t exam;
    uint16_t model_bytes;
    uint8_t found;
    uint8_t is_trial;
    uint8_t not_examined;
    uint8_t job;
    uint8_t work_class;
    uint8_t rung;
    uint8_t program;
    uint8_t effort;
    uint8_t vendor;
    uint8_t reserved[5];
    char model[CREW_MODEL_MOST];
} marks_choice;

typedef struct marks_book {
    scorebook_cell cells[MARKS_CELLS_MOST];
    marks_model models[MARKS_MODELS_MOST];
    marks_exam exams[MARKS_EXAMS_MOST];
    marks_role roles[MARKS_ROLES_MOST];
    marks_run runs[MARKS_RUNS_MOST];
    marks_piece_total totals[MARKS_CELLS_MOST][SCOREBOOK_PIECES];
    marks_gone gone[MARKS_CELLS_MOST];
    uint64_t factory_owners[MARKS_FACTORY_OWNERS];
    marks_exam_err last_exam_err;
    uint32_t gone_pieces;
    uint32_t dropped_models;
    uint32_t dropped_cells;
    uint32_t dropped_exams;
    uint32_t dropped_roles;
    uint32_t unknown_runs;
    uint32_t bad_judgements;
    uint32_t bad_costs;
    uint32_t bad_exams;
    uint32_t bad_roles;
} marks_book;

typedef struct marks_state {
    marks_book book;
} marks_state;

_Static_assert(sizeof(marks_model) == 72, "a model entry is 72 bytes");
_Static_assert(sizeof(marks_exam) == 136, "an exam entry is 136 bytes");
_Static_assert(sizeof(marks_role) == 96, "a role entry is 96 bytes");
_Static_assert(sizeof(marks_run) == 40, "a run entry is 40 bytes");
_Static_assert(sizeof(marks_piece_total) == 24, "a piece total is 24 bytes");
_Static_assert(sizeof(marks_gone) == 248, "what a cell keeps of its gone pieces is 248 bytes");
_Static_assert(sizeof(marks_exam_err) == 16, "an exam error is 16 bytes");
_Static_assert(sizeof(marks_exam_parsed) == 168, "a parsed exam is 168 bytes");
_Static_assert(sizeof(marks_choice) == 88, "a choice is 88 bytes");
_Static_assert(sizeof(marks_book) == MARKS_BOOK_BYTES, "the book is 528,504 bytes");

extern const ev_module marks_module;

__attribute__((warn_unused_result)) bool marks_owns_factory(const marks_book *book, uint64_t person);
__attribute__((warn_unused_result)) bool marks_parse_exam(const unsigned char *bytes, uint32_t len, marks_exam_parsed *out, marks_exam_err *err);
__attribute__((warn_unused_result)) const marks_exam *marks_find_exam(const marks_book *book, uint64_t number);
__attribute__((warn_unused_result)) const marks_run *marks_find_run(const marks_book *book, uint64_t run);
__attribute__((warn_unused_result)) const marks_role *marks_role_of(const marks_book *book, uint8_t job, uint8_t work_class, uint8_t rung);
__attribute__((warn_unused_result)) marks_choice marks_choose(const marks_book *book, const marks_pick *pick);
__attribute__((warn_unused_result)) scorebook_price marks_expect_price(const marks_book *book, const marks_key *key);
__attribute__((warn_unused_result)) scorebook_share marks_look(const marks_book *book, const marks_key *key, scorebook_measure measure, int64_t now_us);
__attribute__((warn_unused_result)) scorebook_sums marks_sum(const marks_book *book, const marks_key *key, int64_t now_us);
__attribute__((warn_unused_result)) scorebook_difference marks_compare(const marks_book *book, const marks_pair *pair, scorebook_measure measure,
                                                                       int64_t now_us);

#endif
