#ifndef LIB_DS_STAGETABLE_STAGETABLE_H
#define LIB_DS_STAGETABLE_STAGETABLE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STAGETABLE_ROWS_MOST = 24,
    STAGETABLE_BESIDE_MOST = 8,
    STAGETABLE_WAITS = 0,
    STAGETABLE_DAY_MINUTES = 1440,
    STAGETABLE_DIGEST_BYTES = 32
};

typedef enum {
    STAGETABLE_NO_KIND = 0,
    STAGETABLE_FULL,
    STAGETABLE_SMALL,
    STAGETABLE_PART,
    STAGETABLE_INCIDENT,
    STAGETABLE_INVESTIGATION,
    STAGETABLE_GOAL,
    STAGETABLE_HELD_TEST,
    STAGETABLE_KINDS
} stagetable_kind;

typedef enum {
    STAGETABLE_NOWHERE = 0,
    STAGETABLE_ANALYSIS,
    STAGETABLE_EXAMPLES,
    STAGETABLE_SYSTEMS,
    STAGETABLE_DESIGN,
    STAGETABLE_DESIGN_CHECK,
    STAGETABLE_DRAW,
    STAGETABLE_DRAWING_CHECK,
    STAGETABLE_LOOK_AT_DRAWINGS,
    STAGETABLE_EMPTY_MODULES,
    STAGETABLE_CRITICS,
    STAGETABLE_SPLIT,
    STAGETABLE_CHILDREN,
    STAGETABLE_BUILD,
    STAGETABLE_REPAIR,
    STAGETABLE_RULE_CHECK,
    STAGETABLE_READERS,
    STAGETABLE_LANDED,
    STAGETABLE_LIVE_FOR_ONE,
    STAGETABLE_EXAMPLE_RESULTS,
    STAGETABLE_APPROVAL,
    STAGETABLE_OFF_AGAIN,
    STAGETABLE_TO_MORE_PEOPLE,
    STAGETABLE_INVESTIGATE,
    STAGETABLE_NAME_THE_KIND,
    STAGETABLE_REPAIR_WITH_GUARD,
    STAGETABLE_GUARD,
    STAGETABLE_STAGES,
    STAGETABLE_CLOSED = 64,
    STAGETABLE_GOES_UP,
    STAGETABLE_AGAIN,
    STAGETABLE_ASKS,
    STAGETABLE_RESTS,
    STAGETABLE_STAYS,
    STAGETABLE_THE_WORK
} stagetable_step;

typedef enum {
    STAGETABLE_DONE = 0,
    STAGETABLE_BACK,
    STAGETABLE_UP,
    STAGETABLE_QUESTION,
    STAGETABLE_WORK_FAULT,
    STAGETABLE_OUTSIDE_FAULT,
    STAGETABLE_LIMIT,
    STAGETABLE_IMPOSSIBLE,
    STAGETABLE_NO_CHANGE,
    STAGETABLE_ANSWERS
} stagetable_answer;

typedef enum {
    STAGETABLE_NO_WORKER = 0,
    STAGETABLE_AGENT,
    STAGETABLE_PERSON,
    STAGETABLE_PROGRAM,
    STAGETABLE_OWN_STEP,
    STAGETABLE_ALL_CHILDREN,
    STAGETABLE_OTHER_SYSTEM
} stagetable_worker;

typedef enum {
    STAGETABLE_NO_PAPER = 0,
    STAGETABLE_WORDS,
    STAGETABLE_ANALYSED,
    STAGETABLE_DESIGNED,
    STAGETABLE_LIST_OF_PARTS,
    STAGETABLE_MOCKUP,
    STAGETABLE_PICTURES,
    STAGETABLE_FINDINGS,
    STAGETABLE_RESULT,
    STAGETABLE_REPORT
} stagetable_paper;

typedef enum { STAGETABLE_NOBODY_ASKS = 0, STAGETABLE_ITEMS_ASK, STAGETABLE_RELEASE_ASKS_WHEN_IT_RUNS } stagetable_asker;

typedef struct stagetable_row {
    stagetable_step stage;
    const char *name;
    stagetable_worker worker;
    const char *doer;
    stagetable_paper gets;
    stagetable_paper gives;
    stagetable_step follow[STAGETABLE_ANSWERS];
    stagetable_step undone;
    stagetable_asker asker;
    uint32_t silence_minutes;
    stagetable_step beside[STAGETABLE_BESIDE_MOST];
    stagetable_step beside_without_screen[STAGETABLE_BESIDE_MOST];
} stagetable_row;

typedef struct stagetable_rows {
    const stagetable_row *rows;
    uint32_t count;
} stagetable_rows;

typedef struct stagetable_place {
    stagetable_kind kind;
    stagetable_step stage;
} stagetable_place;

typedef struct stagetable {
    stagetable_rows own;
    stagetable_rows last;
    stagetable_step work;
    stagetable_place grows;
} stagetable;

typedef enum { STAGETABLE_UNKNOWN = 0, STAGETABLE_NO, STAGETABLE_YES } stagetable_says;

typedef struct stagetable_facts {
    stagetable_says event;
    stagetable_says screen;
    stagetable_says rights;
    stagetable_says money;
    stagetable_says data;
} stagetable_facts;

typedef enum {
    STAGETABLE_SOUND = 0,
    STAGETABLE_WRONG_SHAPE,
    STAGETABLE_ANSWER_WITHOUT_ROW,
    STAGETABLE_NOT_REACHED,
    STAGETABLE_WITHOUT_END,
    STAGETABLE_ASKED_TWICE,
    STAGETABLE_CHECK_WITHOUT_NAME,
    STAGETABLE_SILENT_YES
} stagetable_fault;

typedef struct stagetable_finding {
    stagetable_fault fault;
    stagetable_step stage;
} stagetable_finding;

__attribute__((warn_unused_result)) const stagetable *stagetable_of(stagetable_kind kind);
__attribute__((warn_unused_result)) stagetable_kind stagetable_pick(const stagetable_facts *facts);
__attribute__((warn_unused_result)) stagetable_place stagetable_grown(stagetable_place place, const stagetable_facts *facts);
__attribute__((warn_unused_result)) const stagetable_row *stagetable_row_of(const stagetable *table, stagetable_step stage);
__attribute__((warn_unused_result)) bool stagetable_is_stage(stagetable_step step);
__attribute__((warn_unused_result)) stagetable_step stagetable_next(const stagetable *table, stagetable_step stage, stagetable_answer answer);
__attribute__((warn_unused_result)) stagetable_step stagetable_undone(const stagetable *table, stagetable_step stage);
__attribute__((warn_unused_result)) uint32_t stagetable_silence(const stagetable *table, stagetable_step stage);
__attribute__((warn_unused_result)) bool stagetable_may_run(const stagetable *table, stagetable_step open, stagetable_step other, stagetable_says screen);
__attribute__((warn_unused_result)) stagetable_finding stagetable_sound(const stagetable *table);
__attribute__((warn_unused_result)) bool stagetable_digest(const stagetable *table, uint8_t digest[STAGETABLE_DIGEST_BYTES]);

#endif
