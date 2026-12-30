#ifndef LIB_DS_CREWROLE_CREWROLE_H
#define LIB_DS_CREWROLE_CREWROLE_H

#include <stdbool.h>
#include <stdint.h>

enum { CREWROLE_JOBS = 9, CREWROLE_VARIANTS_MOST = 3 };

typedef enum {
    CREWROLE_ANALYST = 1,
    CREWROLE_DESIGNER,
    CREWROLE_CRITIC,
    CREWROLE_CODER,
    CREWROLE_READER,
    CREWROLE_INVESTIGATOR,
    CREWROLE_CLERK,
    CREWROLE_LEAD,
    CREWROLE_ANSWERER
} crewrole_job;

typedef enum { CREWROLE_WRITES_NOTHING = 1, CREWROLE_WRITES_FOLDERS, CREWROLE_WRITES_DRAFTS } crewrole_writes;

typedef enum { CREWROLE_BOX_READING = 1, CREWROLE_BOX_BUILDING, CREWROLE_BOX_CLOSED } crewrole_box;

typedef enum {
    CREWROLE_GIVEN_REQUEST = 1,
    CREWROLE_GIVEN_DESIGNS,
    CREWROLE_GIVEN_PART,
    CREWROLE_GIVEN_MODULES,
    CREWROLE_GIVEN_CASE,
    CREWROLE_GIVEN_RECORDS,
    CREWROLE_GIVEN_DECISION,
    CREWROLE_GIVEN_QUESTION
} crewrole_given;

typedef enum {
    CREWROLE_RESULT_ANALYSIS = 1,
    CREWROLE_RESULT_DESIGN,
    CREWROLE_RESULT_FINDINGS,
    CREWROLE_RESULT_PATCH,
    CREWROLE_RESULT_CAUSE,
    CREWROLE_RESULT_RECORD,
    CREWROLE_RESULT_DECISION,
    CREWROLE_RESULT_CARDS
} crewrole_result;

typedef enum {
    CREWROLE_PAPER_NONE = 0,
    CREWROLE_PAPER_ANALYSIS,
    CREWROLE_PAPER_DESIGN,
    CREWROLE_PAPER_FINDINGS,
    CREWROLE_PAPER_REPORT,
    CREWROLE_PAPER_MOCKUP
} crewrole_paper;

typedef enum {
    CREWROLE_TOOL_SEARCH = 1,
    CREWROLE_TOOL_OPEN = 2,
    CREWROLE_TOOL_NOW = 4,
    CREWROLE_TOOL_ITEMS_LIST = 8,
    CREWROLE_TOOL_ITEMS_SHOW = 16,
    CREWROLE_TOOL_ASKS_LIST = 32,
    CREWROLE_TOOL_ITEMS_ASK = 64,
    CREWROLE_TOOL_ITEMS_ORDER = 128,
    CREWROLE_TOOL_PAPER_ADD = 256,
    CREWROLE_TOOL_TALK_ANSWER = 512
} crewrole_tool;

enum {
    CREWROLE_TOOLS_LOOK = CREWROLE_TOOL_SEARCH | CREWROLE_TOOL_OPEN | CREWROLE_TOOL_NOW | CREWROLE_TOOL_ITEMS_LIST |
                          CREWROLE_TOOL_ITEMS_SHOW | CREWROLE_TOOL_ASKS_LIST,
    CREWROLE_TOOLS_PROPOSE = CREWROLE_TOOL_ITEMS_ASK,
    CREWROLE_TOOLS_CHANGE = CREWROLE_TOOL_ITEMS_ORDER,
    CREWROLE_TOOLS_HAND_IN = CREWROLE_TOOL_PAPER_ADD | CREWROLE_TOOL_TALK_ANSWER
};

typedef struct crewrole_row {
    uint64_t work_bytes_most;
    crewrole_job job;
    crewrole_writes writes;
    crewrole_box box;
    crewrole_given given;
    crewrole_result result;
    crewrole_paper paper;
    uint32_t tools;
    uint32_t steps_most;
    uint32_t minutes_most;
    uint32_t processes_most;
    bool repeatable;
} crewrole_row;

typedef enum { CREWROLE_RISK_UNKNOWN = 0, CREWROLE_RISK_USUAL, CREWROLE_RISK_HIGH } crewrole_risk;

typedef enum { CREWROLE_PLAIN = 1, CREWROLE_HARD } crewrole_work;

typedef enum { CREWROLE_RUNG_FIRST = 0, CREWROLE_RUNG_SECOND, CREWROLE_ASK_PERSON } crewrole_start;

typedef struct crewrole_run {
    uint64_t number;
    uint64_t session;
} crewrole_run;

typedef struct crewrole_step {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} crewrole_step;

typedef struct crewrole_handed {
    crewrole_step step;
    uint64_t run;
    crewrole_paper kind;
} crewrole_handed;

typedef struct crewrole_variant {
    uint32_t pages;
    uint32_t invented;
    uint32_t checked;
    uint32_t open;
} crewrole_variant;

typedef enum { CREWROLE_SCREEN_UNKNOWN = 0, CREWROLE_SCREEN_NONE, CREWROLE_SCREEN_SHOWN } crewrole_screen;

typedef struct crewrole_facts {
    crewrole_step step;
    uint64_t run;
    const crewrole_handed *papers;
    uint32_t paper_count;
    crewrole_screen screen;
    crewrole_variant variants[CREWROLE_VARIANTS_MOST];
    uint32_t variant_count;
    uint32_t sizes;
    bool done;
} crewrole_facts;

enum {
    CREWROLE_LACKS_NOTHING = 0,
    CREWROLE_LACKS_JOB = 1,
    CREWROLE_LACKS_DONE = 2,
    CREWROLE_LACKS_PAPER = 4,
    CREWROLE_LACKS_PAGES = 8,
    CREWROLE_LACKS_FEWER_VARIANTS = 16,
    CREWROLE_LACKS_INVENTED_DATA = 32,
    CREWROLE_LACKS_CHECK = 64,
    CREWROLE_LACKS_REPAIR = 128
};

__attribute__((warn_unused_result)) const crewrole_row *crewrole_at(crewrole_job job);
__attribute__((warn_unused_result)) crewrole_work crewrole_class(crewrole_job job, crewrole_risk risk);
__attribute__((warn_unused_result)) crewrole_start crewrole_rung(crewrole_job job, crewrole_work work, uint32_t faults);
__attribute__((warn_unused_result)) bool crewrole_may_read(const crewrole_run *reader, const crewrole_run *author);
__attribute__((warn_unused_result)) uint32_t crewrole_lacks(crewrole_job job, const crewrole_facts *facts);

#endif
