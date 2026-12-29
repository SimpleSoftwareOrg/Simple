#ifndef SYSTEMS_ACCESS_WORK_ACCESS_ASK_SRC_ACCESS_ASK_GLUE_H
#define SYSTEMS_ACCESS_WORK_ACCESS_ASK_SRC_ACCESS_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/access/work/access_ask/access_ask.h"

enum {
    ACCESS_ASK_ACTS_ASKED_BYTES = sizeof(acts_asked),
    ACCESS_ASK_OPENER_ASKED_BYTES = sizeof(keyring_opener_asked)
};

typedef struct access_ask_facts {
    const people_members *members;
    const people_owners *owners;
    const people_teams *teams;
    const people_invites *invites;
    const passkeys_keys *keys;
    const passkeys_sessions *sessions;
    const acts_waiting *waiting;
    const keyring_openers *openers;
    const keyring_waiting *asked;
} access_ask_facts;

typedef struct access_ask_wish {
    uint64_t number;
    core_str_t public_part;
    uint32_t first;
    uint32_t second;
    uint16_t system;
    uint16_t kind;
    uint8_t why;
    uint8_t reserved[3];
} access_ask_wish;

typedef struct access_ask_run {
    const ev_head *head;
    const call_request *call;
    args_reader *reader;
    ev_out *out;
    access_ask_facts facts;
    access_ask_wish wish;
    acttable_asker asker;
} access_ask_run;

typedef void (*access_ask_read_fn)(args_reader *reader, access_ask_wish *wish);
typedef uint8_t (*access_ask_do_fn)(const access_ask_run *run);

__attribute__((warn_unused_result)) const people_members *access_ask_read_members(const ev_view *view);
__attribute__((warn_unused_result)) const people_owners *access_ask_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const people_teams *access_ask_read_teams(const ev_view *view);
__attribute__((warn_unused_result)) const people_invites *access_ask_read_invites(const ev_view *view);
__attribute__((warn_unused_result)) const passkeys_keys *access_ask_read_keys(const ev_view *view);
__attribute__((warn_unused_result)) const passkeys_sessions *access_ask_read_sessions(const ev_view *view);
__attribute__((warn_unused_result)) const acts_waiting *access_ask_read_waiting(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_openers *access_ask_read_openers(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_waiting *access_ask_read_asked(const ev_view *view);

__attribute__((warn_unused_result)) bool access_ask_emit_acts_ended(ev_out *out, const acts_ended *event);
__attribute__((warn_unused_result)) bool access_ask_emit_people_person_removed(ev_out *out, const people_person_removed *event);
__attribute__((warn_unused_result)) bool access_ask_emit_people_team_left(ev_out *out, const people_team_left *event);
__attribute__((warn_unused_result)) bool access_ask_emit_people_invite_ended(ev_out *out, const people_invite_ended *event);
__attribute__((warn_unused_result)) bool access_ask_emit_passkeys_removed(ev_out *out, const passkeys_removed *event);
__attribute__((warn_unused_result)) bool access_ask_emit_passkeys_session_ended(ev_out *out, const passkeys_session_ended *event);
__attribute__((warn_unused_result)) bool access_ask_emit_looks_asked(ev_out *out, const looks_asked *event);

__attribute__((warn_unused_result)) unsigned char *access_ask_emit_access_answered(ev_out *out, const access_answered *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *access_ask_emit_acts_asked(ev_out *out, const acts_asked *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *access_ask_emit_keyring_opener_asked(ev_out *out, const keyring_opener_asked *event, uint32_t tail_bytes);

void access_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void access_ask_read_arguments(args_reader *reader, uint16_t tool, access_ask_wish *wish);
__attribute__((warn_unused_result)) acttable_asker access_ask_who(const access_ask_facts *facts, const call_request *call);
__attribute__((warn_unused_result)) uint8_t access_ask_refused_right(const access_ask_run *run);
void access_ask_answer(const access_ask_run *run, uint8_t outcome, uint8_t refusal, uint64_t number);
__attribute__((warn_unused_result)) uint8_t access_ask_room(const access_ask_run *run, const acts_asked *event);
__attribute__((warn_unused_result)) uint8_t access_ask_wait(const access_ask_run *run, acts_asked *event);
__attribute__((warn_unused_result)) const people_person *access_ask_person(const access_ask_facts *facts, uint32_t person);
__attribute__((warn_unused_result)) bool access_ask_in_team(const access_ask_facts *facts, uint32_t person, uint32_t project);

__attribute__((warn_unused_result)) uint8_t access_ask_do_list(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_invite(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_invitation_withdraw(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_person_remove(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_owner_accept(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_team_add(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_team_take_out(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_passkey_remove(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_session_end(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_act_refuse(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_opener_machine_in(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_opener_take_out(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_opener_replace_paper(const access_ask_run *run);
__attribute__((warn_unused_result)) uint8_t access_ask_do_content_open(const access_ask_run *run);

#endif
