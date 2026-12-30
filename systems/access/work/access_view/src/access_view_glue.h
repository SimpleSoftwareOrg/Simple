#ifndef SYSTEMS_ACCESS_WORK_ACCESS_VIEW_SRC_ACCESS_VIEW_GLUE_H
#define SYSTEMS_ACCESS_WORK_ACCESS_VIEW_SRC_ACCESS_VIEW_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/sight/sight.h"
#include "systems/access/work/access_view/access_view.h"

enum {
    ACCESS_VIEW_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    ACCESS_VIEW_SLOT_ACTS_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    ACCESS_VIEW_SLOT_ACTS_ACCEPTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    ACCESS_VIEW_SLOT_TEAM_LEFT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    ACCESS_VIEW_SLOT_OPENER_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    ACCESS_VIEW_SLOT_LOOKS_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    ACCESS_VIEW_SLOT_LOOKS_NOTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    ACCESS_VIEW_SLOT_CALL_REPLY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7
};

enum {
    ACCESS_VIEW_SHAPE_HEAD = 1,
    ACCESS_VIEW_SHAPE_ANSWER = 2,
    ACCESS_VIEW_SHAPE_PERSON = 3,
    ACCESS_VIEW_SHAPE_PERSON_TEAM = 4,
    ACCESS_VIEW_SHAPE_PROJECT = 5,
    ACCESS_VIEW_SHAPE_PROJECT_PERSON = 6,
    ACCESS_VIEW_SHAPE_INVITATION = 7,
    ACCESS_VIEW_SHAPE_PASSKEY = 8,
    ACCESS_VIEW_SHAPE_SESSION = 9,
    ACCESS_VIEW_SHAPE_ACT = 10,
    ACCESS_VIEW_SHAPE_KEY = 11,
    ACCESS_VIEW_SHAPE_KEY_PLACE = 12,
    ACCESS_VIEW_SHAPE_OPENER = 13,
    ACCESS_VIEW_SHAPE_MORE = 14
};

enum {
    ACCESS_VIEW_KEY_COUNT = 1,
    ACCESS_VIEW_KEY_ID = 2,
    ACCESS_VIEW_KEY_ROLE = 3,
    ACCESS_VIEW_KEY_PERSON = 4,
    ACCESS_VIEW_KEY_PROJECT = 5,
    ACCESS_VIEW_KEY_SINCE = 6,
    ACCESS_VIEW_KEY_BY = 7,
    ACCESS_VIEW_KEY_UNTIL = 8,
    ACCESS_VIEW_KEY_USED = 9,
    ACCESS_VIEW_KEY_KIND = 10,
    ACCESS_VIEW_KEY_TEXT = 11,
    ACCESS_VIEW_KEY_NAME = 12,
    ACCESS_VIEW_KEY_VERSION = 13,
    ACCESS_VIEW_KEY_MARK = 14,
    ACCESS_VIEW_KEY_PLACE = 15,
    ACCESS_VIEW_KEY_STATE = 16,
    ACCESS_VIEW_KEY_MACHINE = 17,
    ACCESS_VIEW_KEY_NUMBER = 18,
    ACCESS_VIEW_KEY_CLASS = 19,
    ACCESS_VIEW_KEY_DO = 20,
    ACCESS_VIEW_KEY_ACT = 21
};

typedef struct access_view_world {
    const people_members *members;
    const people_teams *teams;
    const people_invites *invites;
    const passkeys_keys *keys;
    const passkeys_sessions *sessions;
    const acts_waiting *waiting;
    const keyring_keys *book;
    const keyring_openers *openers;
    const access_view_pending *pending;
    const access_view_taken *taken;
} access_view_world;

typedef struct access_view_subject {
    access_view_world world;
    sight_asker asker;
    const access_answered *answered;
    core_str_t text;
    uint64_t number;
    int64_t now_us;
} access_view_subject;

typedef struct access_view_pick {
    bool found;
    uint64_t key;
    uint32_t index;
} access_view_pick;

__attribute__((warn_unused_result)) const people_members *access_view_read_members(const ev_view *view);
__attribute__((warn_unused_result)) const people_teams *access_view_read_teams(const ev_view *view);
__attribute__((warn_unused_result)) const people_invites *access_view_read_invites(const ev_view *view);
__attribute__((warn_unused_result)) const passkeys_keys *access_view_read_keys(const ev_view *view);
__attribute__((warn_unused_result)) const passkeys_sessions *access_view_read_sessions(const ev_view *view);
__attribute__((warn_unused_result)) const acts_waiting *access_view_read_waiting(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_keys *access_view_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const keyring_openers *access_view_read_openers(const ev_view *view);
__attribute__((warn_unused_result)) const access_view_pending *access_view_read_pending(const ev_view *view);
__attribute__((warn_unused_result)) const access_view_taken *access_view_read_taken(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *access_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void access_view_on_access_answered(const ev_view *view, const ev_head *head, const access_answered *event, ev_out *out);
void access_view_on_acts_asked(const ev_view *view, const ev_head *head, const acts_asked *event, ev_out *out);
void access_view_on_looks_noted(const ev_view *view, const ev_head *head, const looks_noted *event, ev_out *out);

void access_view_pending_on_access_answered(access_view_pending *state, const ev_head *head, const access_answered *event);
void access_view_pending_on_opener_asked(access_view_pending *state, const ev_head *head, const keyring_opener_asked *event);
void access_view_pending_on_looks_asked(access_view_pending *state, const ev_head *head, const looks_asked *event);
void access_view_pending_on_acts_asked(access_view_pending *state, const ev_head *head, const acts_asked *event);
void access_view_pending_on_looks_noted(access_view_pending *state, const ev_head *head, const looks_noted *event);

void access_view_taken_on_acts_accepted(access_view_taken *state, const ev_head *head, const acts_accepted *event);
void access_view_taken_on_team_left(access_view_taken *state, const ev_head *head, const people_team_left *event);

__attribute__((warn_unused_result)) bool access_view_answers_act(const access_view_pending *pending, const ev_head *head, const acts_asked *event);
__attribute__((warn_unused_result)) bool access_view_answers_look(const access_view_pending *pending, const looks_noted *event);

__attribute__((warn_unused_result)) sight_asker access_view_who(const access_view_world *world, const call_request *call);
__attribute__((warn_unused_result)) bool access_view_sees(const sight_asker *asker, sight_kind kind, uint32_t whose);
__attribute__((warn_unused_result)) bool access_view_sees_act(const access_view_subject *subject, const acts_open *act);
void access_view_pick_step(access_view_pick *best, uint64_t after, uint64_t value, uint32_t index);
__attribute__((warn_unused_result)) bool access_view_moment_known(int64_t time_us);
__attribute__((warn_unused_result)) uint32_t access_view_cut(uint32_t count, uint32_t limit);
__attribute__((warn_unused_result)) uint64_t access_view_team_ref(uint32_t person, uint32_t project);
__attribute__((warn_unused_result)) const access_view_took *access_view_took_of(const access_view_taken *taken, uint64_t act, uint64_t reference);
__attribute__((warn_unused_result)) bool access_view_budget_ok(const rows *builder);

void access_view_put_moment(rows *builder, uint8_t key, int64_t time_us);
void access_view_put_more(rows *builder, uint32_t hidden, uint64_t last);
void access_view_put_more_plain(rows *builder, uint32_t hidden);
void access_view_put_page(rows *builder, uint8_t key, uint64_t number, bool data);

void access_view_fill_waits(rows *builder, const void *subject);
void access_view_fill_open_already(rows *builder, const void *subject);
void access_view_fill_page(rows *builder, const void *subject);
void access_view_fill_done(rows *builder, const void *subject);
void access_view_fill_bad_arguments(rows *builder, const void *subject);
void access_view_fill_refused(rows *builder, const void *subject);
void access_view_fill_broken(rows *builder, const void *subject);
void access_view_fill_look(rows *builder, const void *subject);

void access_view_fill_people(rows *builder, const void *subject);
void access_view_fill_teams(rows *builder, const void *subject);
void access_view_fill_invitations(rows *builder, const void *subject);
void access_view_fill_passkeys(rows *builder, const void *subject);
void access_view_fill_sessions(rows *builder, const void *subject);
void access_view_fill_acts(rows *builder, const void *subject);
void access_view_fill_keys(rows *builder, const void *subject);
void access_view_fill_openers(rows *builder, const void *subject);

void access_view_data_people(rows *builder, const void *subject);
void access_view_data_teams(rows *builder, const void *subject);
void access_view_data_invitations(rows *builder, const void *subject);
void access_view_data_passkeys(rows *builder, const void *subject);
void access_view_data_sessions(rows *builder, const void *subject);
void access_view_data_acts(rows *builder, const void *subject);
void access_view_data_keys(rows *builder, const void *subject);
void access_view_data_openers(rows *builder, const void *subject);

__attribute__((warn_unused_result)) const char *access_view_act_kind_name(uint16_t kind);
__attribute__((warn_unused_result)) const char *access_view_session_where(uint8_t kind);
__attribute__((warn_unused_result)) const char *access_view_act_class_name(uint8_t asker_class);
__attribute__((warn_unused_result)) const char *access_view_key_state(const keyring_key *key);
void access_view_put_key_name(rows *builder, const keyring_key *key, bool data);
void access_view_put_key_mark(rows *builder, const keyring_key *key, bool data);

extern const rows_table access_view_people_table;
extern const rows_table access_view_teams_table;
extern const rows_table access_view_invitations_table;
extern const rows_table access_view_passkeys_table;
extern const rows_table access_view_sessions_table;
extern const rows_table access_view_acts_table;
extern const rows_table access_view_keys_table;
extern const rows_table access_view_openers_table;

#endif
