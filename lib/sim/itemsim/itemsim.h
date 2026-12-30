#ifndef LIB_SIM_ITEMSIM_ITEMSIM_H
#define LIB_SIM_ITEMSIM_ITEMSIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/askbook/askbook.h"
#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itemorder/itemorder.h"
#include "lib/ds/itemup/itemup.h"
#include "lib/ds/readers/readers.h"
#include "lib/ds/stagetable/stagetable.h"

enum {
    ITEMSIM_ROWS = 64,
    ITEMSIM_ACTIVE_MOST = 32,
    ITEMSIM_LOG_MOST = 256,
    ITEMSIM_FOLDER_SLOTS = 4,
    ITEMSIM_CASES = 41,
    ITEMSIM_RULES = 23,
    ITEMSIM_DAY_MINUTES = 1440,
    ITEMSIM_WEEK_MINUTES = 10080,
    ITEMSIM_MONTH_MINUTES = 43200,
    ITEMSIM_PERSON_ASKER = 1,
    ITEMSIM_PERSON_OWNER = 2,
    ITEMSIM_PERSON_TEAM = 3,
    ITEMSIM_PERSON_OUTSIDE = 4,
    ITEMSIM_MODEL_FIRST = 1,
    ITEMSIM_MODEL_SECOND = 2
};

typedef enum {
    ITEMSIM_OK = 0,
    ITEMSIM_E_BAD_FACT,
    ITEMSIM_E_BAD_CASE,
    ITEMSIM_E_LOG_FULL,
    ITEMSIM_E_NO_SENDER,
    ITEMSIM_E_NO_READER,
    ITEMSIM_E_TABLE_UNSOUND,
    ITEMSIM_E_DOUBLE_STEP,
    ITEMSIM_E_WAITS_FOR_NOTHING,
    ITEMSIM_E_UNAPPROVED,
    ITEMSIM_E_EARLY_RELEASE,
    ITEMSIM_E_SILENT_PUBLIC,
    ITEMSIM_E_CLOSED_CHANGED,
    ITEMSIM_E_NO_REPORT,
    ITEMSIM_E_APPROVAL_MISSING_EX,
    ITEMSIM_E_EARLY_SCREEN,
    ITEMSIM_E_RULE_UNCHECKED,
    ITEMSIM_E_REPLAY_MISMATCH,
    ITEMSIM_E_BOOK_REFUSED,
    ITEMSIM_E_ASK_REFUSED,
    ITEMSIM_E_FOLDER_REFUSED,
    ITEMSIM_E_END_MISMATCH,
    ITEMSIM_E_COUNT_MISMATCH,
    ITEMSIM_E_BAD_STAGE,
    ITEMSIM_E_NOT_REFUSED,
    ITEMSIM_E_NOT_READY,
    ITEMSIM_E_DESIGN_UNREAD,
    ITEMSIM_E_NOT_NEXT
} itemsim_error;

typedef enum {
    ITEMSIM_FACT_NONE = 0,
    ITEMSIM_FACT_ITEM_ASKED,
    ITEMSIM_FACT_ITEM_OPENED,
    ITEMSIM_FACT_ITEM_REFUSED,
    ITEMSIM_FACT_ITEM_FOUND,
    ITEMSIM_FACT_ITEM_COUNTED,
    ITEMSIM_FACT_ITEM_HELD,
    ITEMSIM_FACT_ITEM_HOLD_ENDED,
    ITEMSIM_FACT_ITEM_MOVED,
    ITEMSIM_FACT_ITEM_RANKED,
    ITEMSIM_FACT_ITEM_LIMITED,
    ITEMSIM_FACT_ITEM_NEEDS,
    ITEMSIM_FACT_ITEM_FOLDERS,
    ITEMSIM_FACT_ITEM_STEP_WANTED,
    ITEMSIM_FACT_ITEM_STEP_STILL,
    ITEMSIM_FACT_ITEM_STEP_ENDED,
    ITEMSIM_FACT_ITEM_STEP_STOPPED,
    ITEMSIM_FACT_ITEM_UNDONE,
    ITEMSIM_FACT_ITEM_CLOSED,
    ITEMSIM_FACT_ASK_WANTED,
    ITEMSIM_FACT_ASK_OPENED,
    ITEMSIM_FACT_ASK_ANSWERED,
    ITEMSIM_FACT_ASK_OVERRULED,
    ITEMSIM_FACT_ASK_REPLIED,
    ITEMSIM_FACT_ASK_SETTLED,
    ITEMSIM_FACT_ASK_DECIDED,
    ITEMSIM_FACT_ASK_TAKEN_BACK,
    ITEMSIM_FACT_ASK_WITHDRAWN,
    ITEMSIM_FACT_ASK_GRANT_GIVEN,
    ITEMSIM_FACT_ASK_GRANT_ENDED,
    ITEMSIM_FACT_PAPER_ADDED,
    ITEMSIM_FACT_PAPER_CHECKED,
    ITEMSIM_FACT_PAPER_SEEN,
    ITEMSIM_FACT_PAPER_MARKED,
    ITEMSIM_FACT_PAPER_REVIEW_WANTED,
    ITEMSIM_FACT_RELEASE_ORDERED,
    ITEMSIM_FACT_RELEASE_STOPPED,
    ITEMSIM_FACT_RELEASE_ENDED,
    ITEMSIM_FACT_LANDING_OFFERED,
    ITEMSIM_FACT_LANDING_LANDED,
    ITEMSIM_FACT_LANDING_LEFT,
    ITEMSIM_FACT_FAULT_CLOSED,
    ITEMSIM_FACT_KINDS
} itemsim_fact_kind;

typedef enum {
    ITEMSIM_REPORT_NONE = 0,
    ITEMSIM_REPORT_COUNTED,
    ITEMSIM_REPORT_WAITS_OUTSIDE,
    ITEMSIM_REPORT_NOTE
} itemsim_report_kind;

typedef enum {
    ITEMSIM_END_NONE = 0,
    ITEMSIM_END_CLOSED,
    ITEMSIM_END_DROPPED,
    ITEMSIM_END_ALREADY_DONE,
    ITEMSIM_END_DOUBLE,
    ITEMSIM_END_STAYS_FOR_ONE,
    ITEMSIM_END_WAITING_PERSON,
    ITEMSIM_END_STILL_OPEN,
    ITEMSIM_END_REPLACED
} itemsim_end_kind;

typedef enum {
    ITEMSIM_SCREEN_NONE = 0,
    ITEMSIM_SCREEN_PHONE,
    ITEMSIM_SCREEN_TABLET,
    ITEMSIM_SCREEN_DESKTOP
} itemsim_screen_size;

typedef enum {
    ITEMSIM_THEME_NONE = 0,
    ITEMSIM_THEME_LIGHT,
    ITEMSIM_THEME_DARK
} itemsim_theme;

typedef struct itemsim_fact_spec {
    itemsim_fact_kind kind;
    const char *name;
    const char *fields;
    const char *sender;
    const char *reader;
} itemsim_fact_spec;

typedef struct itemsim_fact {
    itemsim_fact_kind kind;
    uint32_t minute;
    uint64_t item;
    uint64_t parent;
    uint64_t other;
    uint64_t points_back;
    uint64_t cause;
    uint64_t step;
    uint64_t ask;
    uint64_t grant;
    uint64_t paper;
    uint32_t role;
    uint32_t place;
    uint32_t person;
    uint32_t model;
    stagetable_step stage;
    stagetable_kind table_kind;
    stagetable_answer stage_answer;
    itembook_origin origin;
    itembook_sight sight;
    itembook_kind item_kind;
    itembook_how close_how;
    itembook_costs step_costs;
    itemorder_level order_level;
    askbook_kind ask_kind;
    askbook_answer ask_answer;
    uint32_t value;
    uint32_t extra;
    uint32_t folder_slot;
    uint32_t tokens;
    uint32_t limit_tokens;
    itemsim_report_kind report_kind;
    itemsim_screen_size screen_size;
    itemsim_theme theme;
    bool flag_first;
    bool flag_second;
    bool flag_third;
    bool flag_fourth;
    itemsim_error refused;
} itemsim_fact;

typedef struct itemsim_item_meta {
    uint64_t item;
    uint64_t parent;
    uint64_t points_back;
    uint64_t early_item;
    uint64_t start_ask;
    uint64_t examples_ask;
    uint64_t mockups_ask;
    uint64_t approval_ask;
    uint64_t approved_ask;
    stagetable_kind table_kind;
    stagetable_step stage;
    uint32_t open_ask_minute;
    uint32_t mockups_asked_minute;
    uint32_t examples_count;
    uint32_t example_results;
    uint32_t rules_count;
    uint32_t rules_checked;
    uint32_t rules_reasoned;
    itemsim_screen_size last_mark_size;
    itemsim_theme last_mark_theme;
    itemsim_report_kind report_kind;
    uint32_t undone_count;
    uint32_t seen_outside;
    uint32_t seen_count;
    uint32_t up_count;
    itemup_word up_word;
    readers_class readers_class;
    uint32_t readers_wanted;
    itemorder_level person_level;
    itemorder_level agent_level;
    itemorder_reason order_reason;
    uint32_t release_stopped;
    bool present;
    bool open;
    bool has_screen;
    bool one_person;
    bool on_copy;
    bool live_for_one;
    bool live_others;
    bool examples_confirmed;
    bool examples_silent;
    bool mockups_asked;
    bool mockups_looked;
    bool mockups_nobody_looked;
    bool held_active;
    bool guard_proven;
    bool taken_back;
    bool needs_yes;
    bool owner_said_yes;
    bool waits_for_owner;
    bool design_read;
    bool ranked;
    bool folders_held;
    bool share_started;
    bool order_ready;
    bool paused;
    bool needs_redesign;
    bool person_approved;
} itemsim_item_meta;

typedef struct itemsim_step_slot {
    uint64_t item;
    uint64_t step;
    uint32_t role;
    uint32_t place;
    stagetable_step stage;
    bool active;
} itemsim_step_slot;

typedef struct itemsim_state {
    itembook_state items;
    itembook_row rows[ITEMSIM_ROWS];
    askbook asks;
    folderhold folders;
    itemsim_item_meta meta[ITEMSIM_ROWS];
    itemsim_step_slot steps[ITEMSIM_ACTIVE_MOST];
    uint32_t minute;
    uint32_t meta_count;
    uint32_t questions;
    uint32_t runs;
    uint32_t fact_count;
    uint32_t holds_seen;
    uint32_t undones_seen;
    uint32_t marks_seen;
    uint32_t takebacks_seen;
    uint32_t decisions_seen;
    uint32_t up_escalations;
    uint32_t up_asks;
    uint32_t reviews_listed;
    uint32_t readers_tasks;
    bool strict_program_report;
    bool enforce_one_step;
    bool enforce_approval_wait;
} itemsim_state;

typedef struct itemsim_runner itemsim_runner;

typedef itemsim_error (*itemsim_fold_way)(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch);

struct itemsim_runner {
    const stagetable *tables[STAGETABLE_KINDS];
    const itemsim_fact_spec *specs;
    size_t spec_count;
    itemsim_fold_way fold;
    itemsim_state state;
    itemsim_state replay;
    itemsim_fact log[ITEMSIM_LOG_MOST];
    itembook_item item_scratch;
    askbook_fact ask_scratch;
    askbook_giving giving_scratch;
    itemup_answer up_scratch;
    readers_answer readers_scratch;
    uint32_t log_count;
    itemsim_error last_error;
};

typedef struct itemsim_case {
    uint32_t number;
    const char *name;
    const char *summary;
    itemsim_end_kind expected_end;
    uint32_t expected_questions;
    uint32_t expected_runs;
    uint32_t rules_mask;
    const itemsim_fact *facts;
    size_t fact_count;
    uint64_t primary_item;
} itemsim_case;

typedef struct itemsim_result {
    uint32_t case_number;
    itemsim_error error;
    itemsim_end_kind actual_end;
    uint32_t questions;
    uint32_t runs;
    uint32_t facts;
    uint32_t refusals;
    bool replay_ok;
} itemsim_result;

typedef struct itemsim_rule_status {
    uint32_t rule;
    uint32_t case_count;
    bool checked;
    const char *label;
} itemsim_rule_status;

__attribute__((warn_unused_result)) const itemsim_fact_spec *itemsim_fact_specs(void);
__attribute__((warn_unused_result)) size_t itemsim_fact_count(void);
__attribute__((warn_unused_result)) const itemsim_fact_spec *itemsim_fact_spec_of(itemsim_fact_kind kind);
__attribute__((warn_unused_result)) itemsim_error itemsim_check_facts(const itemsim_fact_spec *specs, size_t count);

void itemsim_state_init(itemsim_state *state);
__attribute__((warn_unused_result)) itemsim_error itemsim_fold(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch);
__attribute__((warn_unused_result)) itemsim_error itemsim_check_invariants(const itemsim_state *state);
__attribute__((warn_unused_result)) itemsim_error itemsim_check_closed(const itemsim_state *before, const itemsim_state *after);
__attribute__((warn_unused_result)) itemsim_error itemsim_check_table(const stagetable *table);
__attribute__((warn_unused_result)) itemsim_error itemsim_check_approval_page(uint32_t examples_count, uint32_t results_count);
__attribute__((warn_unused_result)) itemsim_error itemsim_check_screen_start(bool has_screen, bool looked, uint32_t asked_minute, uint32_t now_minute);
__attribute__((warn_unused_result)) itemsim_error itemsim_check_program_report(bool has_report, stagetable_answer answer);
__attribute__((warn_unused_result)) itemsim_error itemsim_check_rule_gate(uint32_t rules_count, uint32_t checked_count, uint32_t reasoned_count);
__attribute__((warn_unused_result)) bool itemsim_approval_waits(askbook_kind kind, uint32_t elapsed_minutes);

__attribute__((warn_unused_result)) size_t itemsim_case_count(void);
__attribute__((warn_unused_result)) const itemsim_case *itemsim_case_of(uint32_t number);
__attribute__((warn_unused_result)) itemsim_result itemsim_run_case(itemsim_runner *runner, const itemsim_case *entry);
__attribute__((warn_unused_result)) uint32_t itemsim_run_all(itemsim_runner *runner, itemsim_result *results, size_t capacity);
__attribute__((warn_unused_result)) itemsim_end_kind itemsim_end_of(const itemsim_state *state, uint64_t item);
__attribute__((warn_unused_result)) uint32_t itemsim_rule_coverage(const itemsim_case *cases, size_t count, itemsim_rule_status *out);

__attribute__((warn_unused_result)) const char *itemsim_error_name(itemsim_error error);
__attribute__((warn_unused_result)) const char *itemsim_end_name(itemsim_end_kind end_kind);

#endif
