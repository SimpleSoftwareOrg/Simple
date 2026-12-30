#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_RIGHTS_POSTING_RIGHTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_RIGHTS_POSTING_RIGHTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    POSTING_ASK_APPROVERS_CAP = 64,
    POSTING_ASK_EDITORS_CAP = 128,
    POSTING_ASK_AUDIT_CAP = 64,
    POSTING_ASK_ACCESS_BYTES = 3616,
    POSTING_RIGHTS_NEED_APPROVER = 1,
    POSTING_RIGHTS_NEED_OWNER = 2
};

typedef struct posting_rights_ask {
    const struct posting_ask_access *access;
    const call_ticket *ticket;
    uint8_t is_owner;
    uint8_t reserved[7];
} posting_rights_ask;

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

_Static_assert(sizeof(posting_ask_approver) == 8, "posting_ask_approver is 8 bytes");
_Static_assert(sizeof(posting_ask_editor) == 8, "posting_ask_editor is 8 bytes");
_Static_assert(sizeof(posting_ask_access) == POSTING_ASK_ACCESS_BYTES, "posting_ask_access is 3616 bytes");

void posting_ask_init(posting_ask_access *access);
__attribute__((warn_unused_result)) bool posting_ask_fold(posting_ask_access *access, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) bool posting_ask_is_approver(const posting_ask_access *access, uint32_t person);
__attribute__((warn_unused_result)) uint8_t posting_ask_role_of(const posting_ask_access *access, uint32_t person);
__attribute__((warn_unused_result)) uint32_t posting_ask_approver_count(const posting_ask_access *access);
__attribute__((warn_unused_result)) uint32_t posting_ask_editor_count(const posting_ask_access *access);
__attribute__((warn_unused_result)) uint32_t posting_ask_audit_total(const posting_ask_access *access);
__attribute__((warn_unused_result)) const editorial_posting_audited *posting_ask_audit_last(const posting_ask_access *access);
__attribute__((warn_unused_result)) uint32_t posting_ask_unapplied_count(const posting_ask_access *access);
void posting_ask_access_on_approver_set(posting_ask_access *access, const ev_head *head,
                                        const editorial_posting_approver_set *event);
void posting_ask_access_on_editor_set(posting_ask_access *access, const ev_head *head,
                                      const editorial_posting_editor_set *event);
void posting_ask_access_on_audited(posting_ask_access *access, const ev_head *head,
                                   const editorial_posting_audited *event);
__attribute__((warn_unused_result)) bool posting_ask_ticket_valid(const call_request *event);
__attribute__((warn_unused_result)) bool posting_ask_tool_known(uint16_t tool);
__attribute__((warn_unused_result)) bool posting_ask_answered_elsewhere(uint16_t tool);
__attribute__((warn_unused_result)) uint8_t posting_ask_authorize(const posting_ask_access *access, const call_ticket *ticket, uint8_t action);
__attribute__((warn_unused_result)) uint8_t posting_rights_missing_action(const posting_rights_ask *ask, const char *action);
__attribute__((warn_unused_result)) uint8_t posting_rights_missing_span(const posting_rights_ask *ask, const char *action, size_t len);
__attribute__((warn_unused_result)) core_str_t posting_rights_note(uint8_t missing);

#endif
