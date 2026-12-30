#ifndef SYSTEMS_HOUSE_CASES_CASES_ASK_SRC_CASES_ASK_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_ASK_SRC_CASES_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/house/cases/cases_ask/cases_ask.h"
#include "systems/house/cases/cases_audit/cases_audit_show.h"
#include "systems/house/cases/cases_file/cases_file_show.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media_show.h"
#include "systems/house/cases/cases_words/cases_words.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum {
    CASES_ASK_SET_BYTES = sizeof(cases_case_set),
    CASES_ASK_PERSON_BYTES = sizeof(cases_person_set),
    CASES_ASK_ROLE_BYTES = sizeof(cases_person_role),
    CASES_ASK_RELATED_BYTES = sizeof(cases_related),
    CASES_ASK_ENTRY_BYTES = sizeof(cases_entry_added),
    CASES_ASK_ACTION_BYTES = sizeof(cases_action_set),
    CASES_ASK_DONE_BYTES = sizeof(cases_action_done),
    CASES_ASK_OUTCOME_BYTES = sizeof(cases_outcome_set),
    CASES_ASK_ERASED_BYTES = sizeof(cases_erased)
};

enum {
    CASES_ASK_SHAPE_LINE = CASES_WORDS_SHAPE_LINE,
    CASES_ASK_KEY_TEXT = CASES_WORDS_KEY_TEXT,
    CASES_ASK_KEY_NUMBER = CASES_WORDS_KEY_NUMBER
};

_Static_assert(CASES_ASK_UTC_OFFSET_S == CASES_WORDS_UTC_OFFSET_S, "the ask and its words keep one clock");
_Static_assert(CASES_STATUS_CLOSED + 1 == CASES_WORDS_STATUSES && CASES_PLACE_OUTSIDE + 1 == CASES_WORDS_PLACES, "a word a value");
_Static_assert(CASES_LEVEL_CONTRIBUTE + 1 == CASES_WORDS_LEVELS && CASES_KEEP_CASES == CASES_WORDS_OFFSET_MOST, "a word a value");
_Static_assert(CASES_DAY_MIN == CASES_WORDS_DAY_MIN && CASES_DAY_MAX == CASES_WORDS_DAY_MAX, "the words read the catalog's days");
_Static_assert(CASES_ASK_LIST_PAGE == CASES_WORDS_PAGE, "every list has one page size");

typedef struct cases_ask_facts {
    const house_roles_book *roles;
    const cases_book *book;
    const cases_text *text;
    const cases_people *people;
    const cases_entries *entries;
    const cases_actions *actions;
    const cases_audit_book *audit;
    const cases_media_book *media;
} cases_ask_facts;

typedef struct cases_ask_run {
    const call_request *call;
    const ev_head *head;
    args_reader *reader;
    cases_ask_scratch *scratch;
    cases_viewed *seen;
    cases_ask_facts facts;
    house_caller caller;
    int32_t today;
    int32_t tonight;
    ev_out *out;
} cases_ask_run;

typedef struct cases_ask_note {
    const char *head;
    const char *middle;
    const char *tail;
    uint32_t first;
    uint32_t second;
    const char *last;
    uint32_t third;
} cases_ask_note;

typedef struct cases_ask_record {
    uint16_t kind;
    const void *fixed;
    core_str_t parts[3];
} cases_ask_record;

__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_case_set(ev_out *out, const cases_case_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool cases_ask_emit_access_set(ev_out *out, const cases_access_set *event);
void cases_ask_emit_viewed(ev_out *out, const cases_viewed *event);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_person_set(ev_out *out, const cases_person_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_person_role(ev_out *out, const cases_person_role *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_related(ev_out *out, const cases_related *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_entry_added(ev_out *out, const cases_entry_added *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_action_set(ev_out *out, const cases_action_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_action_done(ev_out *out, const cases_action_done *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_outcome_set(ev_out *out, const cases_outcome_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cases_ask_emit_erased(ev_out *out, const cases_erased *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool cases_ask_emit(const cases_ask_run *run, const cases_ask_record *record);
void cases_ask_saved(const cases_ask_run *run, cases_ask_note *note, uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) const house_roles_book *cases_ask_read_roles(const ev_view *view);
__attribute__((warn_unused_result)) const cases_book *cases_ask_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const cases_text *cases_ask_read_text(const ev_view *view);
__attribute__((warn_unused_result)) const cases_people *cases_ask_read_people(const ev_view *view);
__attribute__((warn_unused_result)) const cases_entries *cases_ask_read_entries(const ev_view *view);
__attribute__((warn_unused_result)) const cases_actions *cases_ask_read_actions(const ev_view *view);
__attribute__((warn_unused_result)) const cases_audit_book *cases_ask_read_audit(const ev_view *view);
__attribute__((warn_unused_result)) const cases_media_book *cases_ask_read_media(const ev_view *view);

void cases_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void cases_ask_open_case(const cases_ask_run *run);
void cases_ask_get(const cases_ask_run *run);
void cases_ask_list(const cases_ask_run *run);
void cases_ask_grant(const cases_ask_run *run);
void cases_ask_revoke(const cases_ask_run *run);
void cases_ask_status(const cases_ask_run *run);
void cases_ask_set_person(const cases_ask_run *run);
void cases_ask_person(const cases_ask_run *run);
void cases_ask_people(const cases_ask_run *run);
void cases_ask_role(const cases_ask_run *run);
void cases_ask_relate(const cases_ask_run *run);
void cases_ask_entry(const cases_ask_run *run);
void cases_ask_entries(const cases_ask_run *run);
void cases_ask_action(const cases_ask_run *run);
void cases_ask_done(const cases_ask_run *run);
void cases_ask_set_outcome(const cases_ask_run *run);
void cases_ask_bans(const cases_ask_run *run);
void cases_ask_audit(const cases_ask_run *run);
void cases_ask_erase(const cases_ask_run *run);
void cases_ask_put_case(rows *builder, const cases_keep_case *found, bool owner);
void cases_ask_put_file(rows *builder, const cases_ask_run *run, const cases_keep_case *found);

void cases_ask_reply(const cases_ask_run *run, const rows_reply *reply);
void cases_ask_say(const cases_ask_run *run, const char *text, uint8_t is_error);
__attribute__((warn_unused_result)) bool cases_ask_refused(const cases_ask_run *run);
void cases_ask_known(const cases_ask_run *run, const char *const *names, uint8_t count);
void cases_ask_noted(const cases_ask_run *run, const cases_ask_note *note);
void cases_ask_fail_number(args_reader *reader, const char *head, uint64_t number, const char *rest);
void cases_ask_outcome(const cases_ask_run *run, uint8_t outcome);

__attribute__((warn_unused_result)) bool cases_ask_admitted(const house_caller *caller);
__attribute__((warn_unused_result)) uint8_t cases_ask_action_of(uint16_t tool);
void cases_ask_check_case(const cases_ask_run *run, uint32_t case_id, const house_case_ask *ask);
__attribute__((warn_unused_result)) const cases_keep_case *cases_ask_case(const cases_ask_run *run, uint32_t case_id, const house_case_ask *ask);
__attribute__((warn_unused_result)) bool cases_ask_may_see(const cases_ask_run *run, const cases_keep_case *found);
__attribute__((warn_unused_result)) bool cases_ask_allowed(const cases_ask_run *run, uint8_t action);
void cases_ask_limit(const cases_ask_run *run, const char *text);
__attribute__((warn_unused_result)) const house_case_facts *cases_ask_facts_of(const cases_ask_run *run, const cases_keep_case *found);
__attribute__((warn_unused_result)) cases_file_viewer cases_ask_viewer(const cases_ask_run *run);
void cases_ask_profile(const cases_ask_run *run, uint32_t profile, uint8_t action, const cases_file_profile **found);
void cases_ask_kept_profile(const cases_ask_run *run, uint32_t profile);

#endif
