#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_POSTING_ASK_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_POSTING_ASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

enum {
    POSTING_ASK_APPROVERS_CAP = 64,
    POSTING_ASK_EDITORS_CAP = 128,
    POSTING_ASK_AUDIT_CAP = 64,
    POSTING_ASK_ARENA_BYTES = 98304,
    POSTING_ASK_TEXT_BYTES = 4096,
    POSTING_ASK_ACCESS_BYTES = 3616,
    POSTING_ASK_WAIT_LIMIT_MAX = 16,
    POSTING_ASK_WAIT_OFFSET_MAX = 6144
};

typedef struct posting_ask_approver {
    uint32_t person;
    uint8_t enabled;
    uint8_t used;
    uint8_t reserved[2];
} posting_ask_approver;

typedef struct posting_ask_editor {
    uint32_t person;
    uint8_t role;
    uint8_t used;
    uint8_t reserved[2];
} posting_ask_editor;

typedef struct posting_ask_access {
    posting_ask_approver approvers[POSTING_ASK_APPROVERS_CAP];
    posting_ask_editor editors[POSTING_ASK_EDITORS_CAP];
    editorial_posting_audited audits[POSTING_ASK_AUDIT_CAP];
    uint32_t approver_count;
    uint32_t editor_count;
    uint32_t audit_head;
    uint32_t audit_count;
    uint32_t audit_total;
    uint32_t unapplied;
    uint32_t reserved[2];
} posting_ask_access;

typedef struct posting_ask_state {
    posting_ask_access access;
} posting_ask_state;

typedef struct posting_ask_pair {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t content_hash[EDITORIAL_HASH_BYTES];
} posting_ask_pair;

typedef struct posting_ask_scratch {
    _Alignas(16) unsigned char arena[POSTING_ASK_ARENA_BYTES];
    char text[POSTING_ASK_TEXT_BYTES];
    posts_draft_req draft_req;
    editorial_post_drafted draft_fact;
    editorial_rejected rejected;
    rules_text_answer text_answer;
    posting_ask_pair pairs[POSTING_APPROVE_PERIOD_MAX];
    unsigned char edit_buf[EDITORIAL_DRAFT_WANTED_BYTES + EDITORIAL_TEXT_MAX];
    char answer_tail[EDITORIAL_POSTING_TAIL_MAX];
    char note_buf[EDITORIAL_NOTE_MAX];
    char desk_work[POSTING_DESK_JSON_TEXT_MAX];
    posting_desk_json_ticket desk_tickets[POSTING_DESK_JSON_TICKETS_MAX];
    posting_desk_json_result desk_result;
} posting_ask_scratch;

_Static_assert(sizeof(posting_ask_approver) == 8, "posting_ask_approver is 8 bytes");
_Static_assert(sizeof(posting_ask_editor) == 8, "posting_ask_editor is 8 bytes");
_Static_assert(sizeof(posting_ask_access) == POSTING_ASK_ACCESS_BYTES, "posting_ask_access is 3616 bytes");
_Static_assert(sizeof(posting_ask_state) == POSTING_ASK_ACCESS_BYTES, "posting_ask_state is 3616 bytes");
_Static_assert(sizeof(posting_ask_pair) == 48, "posting_ask_pair is 48 bytes");

extern const ev_module posting_ask_module;

void posting_ask_init(posting_ask_access *access);
bool posting_ask_fold(posting_ask_access *access, const ev_head *head, const void *payload);
bool posting_ask_is_approver(const posting_ask_access *access, uint32_t person);
uint8_t posting_ask_role_of(const posting_ask_access *access, uint32_t person);
uint32_t posting_ask_approver_count(const posting_ask_access *access);
uint32_t posting_ask_editor_count(const posting_ask_access *access);
uint32_t posting_ask_audit_total(const posting_ask_access *access);
const editorial_posting_audited *posting_ask_audit_last(const posting_ask_access *access);
uint32_t posting_ask_unapplied_count(const posting_ask_access *access);

#endif
