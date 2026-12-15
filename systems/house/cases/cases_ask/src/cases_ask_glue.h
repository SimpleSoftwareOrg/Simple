#ifndef SYSTEMS_HOUSE_CASES_CASES_ASK_SRC_CASES_ASK_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_ASK_SRC_CASES_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/house/cases/cases_ask/cases_ask.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { CASES_ASK_SET_BYTES = sizeof(cases_case_set) };

enum { CASES_ASK_SHAPE_LINE = 1, CASES_ASK_KEY_TEXT = 1, CASES_ASK_KEY_NUMBER = 2 };

typedef struct cases_ask_facts {
    const house_roles_book *roles;
    const cases_book *book;
    const cases_text *text;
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
    ev_out *out;
} cases_ask_run;

typedef struct cases_ask_note {
    const char *head;
    const char *middle;
    const char *tail;
    uint32_t first;
    uint32_t second;
} cases_ask_note;

typedef struct cases_ask_choice {
    const char *name;
    const char *const *words;
    const char *wrong;
    uint8_t count;
    uint8_t first;
} cases_ask_choice;

unsigned char *cases_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
unsigned char *cases_ask_emit_case_set(ev_out *out, const cases_case_set *event, uint32_t tail_bytes);
bool cases_ask_emit_access_set(ev_out *out, const cases_access_set *event);
bool cases_ask_emit_viewed(ev_out *out, const cases_viewed *event);
const house_roles_book *cases_ask_read_roles(const ev_view *view);
const cases_book *cases_ask_read_book(const ev_view *view);
const cases_text *cases_ask_read_text(const ev_view *view);

void cases_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void cases_ask_open_case(const cases_ask_run *run);
void cases_ask_get(const cases_ask_run *run);
void cases_ask_list(const cases_ask_run *run);
void cases_ask_grant(const cases_ask_run *run);
void cases_ask_revoke(const cases_ask_run *run);
void cases_ask_status(const cases_ask_run *run);
bool cases_ask_nearly_full(uint32_t used, uint32_t most);

void cases_ask_reply(const cases_ask_run *run, const rows_reply *reply);
void cases_ask_say(const cases_ask_run *run, const char *text, uint8_t is_error);
bool cases_ask_refused(const cases_ask_run *run);
void cases_ask_known(const cases_ask_run *run, const char *const *names, uint8_t count);
void cases_ask_noted(const cases_ask_run *run, const cases_ask_note *note);
void cases_ask_fail_number(args_reader *reader, const char *head, uint64_t number, const char *rest);
void cases_ask_outcome(const cases_ask_run *run, uint8_t outcome);

bool cases_ask_admitted(const house_caller *caller);
uint8_t cases_ask_action_of(uint16_t tool);
const cases_keep_case *cases_ask_case(const cases_ask_run *run, uint32_t case_id, const house_case_ask *ask);
bool cases_ask_may_see(const cases_ask_run *run, const cases_keep_case *found);
bool cases_ask_allowed(const cases_ask_run *run, uint8_t action);
void cases_ask_limit(const cases_ask_run *run, const char *text);
const house_case_facts *cases_ask_facts_of(const cases_ask_run *run, const cases_keep_case *found);

args_rc cases_ask_id(args_reader *reader, const char *name, bool required, uint32_t *value);
args_rc cases_ask_offset(args_reader *reader, uint32_t *value);
args_rc cases_ask_day(const cases_ask_run *run, const char *name, int32_t *day);
uint8_t cases_ask_pick(args_reader *reader, const cases_ask_choice *choice);
bool cases_ask_text_holds(core_str_t text, bool long_text);
int32_t cases_ask_today(int64_t time_us);
uint32_t cases_ask_year(int32_t day);

void cases_ask_fill_line(rows *builder, const void *subject);
void cases_ask_put_plain(rows *builder, core_str_t text);
void cases_ask_put_name(rows *builder, const house_roles_book *roles, uint32_t person);
void cases_ask_put_time(rows *builder, int64_t time_us);
void cases_ask_put_day(rows *builder, int32_t day);
void cases_ask_put_number(rows *builder, uint32_t number);
void cases_ask_put_case(rows *builder, const cases_keep_case *found, bool owner);
void cases_ask_put_status(rows *builder, uint8_t status);
void cases_ask_put_place(rows *builder, uint8_t place);
void cases_ask_put_level(rows *builder, uint8_t level);

#endif
