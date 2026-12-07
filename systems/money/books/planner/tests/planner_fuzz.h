#ifndef SYSTEMS_MONEY_BOOKS_PLANNER_TESTS_PLANNER_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_PLANNER_TESTS_PLANNER_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/planner/tests/planner_world.h"

enum { MODEL_EARLY_US = 999999, MODEL_FIRST_SECOND_US = 1000000 };

enum { MODEL_LINES = 96, MODEL_MONTHS = 12, MODEL_MATCHES = 256, MODEL_FIRST_DAY = 20454, MODEL_DAYS = 334, MODEL_STATEMENT = 1 };

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_cursor;

typedef struct model_line {
    int64_t cents;
    int32_t day;
    uint8_t voided;
    uint8_t reserved[3];
    uint32_t match;
} model_line;

typedef struct model_world {
    model_line lines[MODEL_LINES];
    int32_t closed[MODEL_MONTHS];
    uint32_t match_line[MODEL_MATCHES + 1];
    uint8_t dissolved[MODEL_MATCHES + 1];
    uint32_t n_lines;
    uint32_t n_closed;
    uint32_t n_matches;
} model_world;

typedef struct model_answer {
    uint8_t outcome;
    uint8_t refusal;
    uint8_t reopens;
    uint8_t reserved;
    uint32_t match;
    uint32_t total;
    uint32_t subject;
    int32_t month_day;
    uint32_t count;
    uint32_t item;
    uint8_t reason;
    uint8_t item_kind;
    uint8_t tail_lines;
    uint8_t spare;
} model_answer;

typedef struct model_item {
    uint32_t line;
    uint32_t match;
    uint8_t failure;
    uint8_t reserved[3];
} model_item;

typedef struct model_applied {
    model_item items[MODEL_LINES];
    uint32_t count;
    uint32_t processed;
    uint32_t members;
    uint32_t rejected;
    uint8_t closed;
    uint8_t reserved[7];
} model_applied;

typedef struct oracle_failure {
    uint8_t kind;
    uint8_t reserved[3];
    uint32_t member;
} oracle_failure;

typedef struct oracle_case {
    rules_plan whole;
    rules_plan plan;
} oracle_case;

oracle_failure oracle_check(const rules_plan *plan, uint8_t note_len);
int64_t oracle_open(uint8_t kind, uint32_t ref);
int32_t oracle_month(const rules_plan *plan);
oracle_failure oracle_expect(const books_match *event, const unsigned char *tail, oracle_case *expected);
void oracle_require(const books_match *event, const oracle_case *expected, const oracle_failure *failure);

void planner_fuzz_require(bool held);
uint8_t planner_fuzz_byte(fuzz_cursor *cursor);
uint32_t fuzz_word(fuzz_cursor *cursor);
int64_t planner_fuzz_wide(fuzz_cursor *cursor);
int64_t fuzz_cents(fuzz_cursor *cursor);
int32_t fuzz_extreme_day(fuzz_cursor *cursor);

int32_t model_month_first(int32_t day);
void planner_model_reset(model_world *model);
bool planner_model_closed(const model_world *model, int32_t day);
bool planner_model_close(model_world *model, int32_t month_day);
bool model_add_line(model_world *model, int64_t cents, int32_t day);
model_answer model_fee_match(const model_world *model, uint32_t line);
model_answer model_early(void);
model_answer model_fee_refusal(model_answer refused, uint32_t ref);
model_answer model_given_match(const model_world *model, uint32_t line, int64_t given);
model_answer model_void_line(const model_world *model, uint32_t line, uint8_t reason);
bool model_statement_in_match(const model_world *model, model_answer *answer);
model_answer model_unmatch(const model_world *model, uint32_t match);
void planner_model_apply(model_world *model, uint16_t kind, uint32_t ref, const model_answer *answer);
void model_apply_month(const model_world *model, int32_t month, uint8_t account, model_applied *applied);
void model_apply_made(model_world *model, const model_applied *applied);
void fuzz_check_applied(const call_request *call, const model_applied *expected);

void fuzz_check_answer(uint16_t kind, const call_request *call, const model_answer *expected);
void fuzz_check_sound(uint16_t kind, const call_request *call);
void fuzz_check_fields(const model_answer *expected);
void stored_fold(fuzz_cursor *cursor);
void wild_request(fuzz_cursor *cursor);

#endif
