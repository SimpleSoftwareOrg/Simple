#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

void posting_ask_init(posting_ask_access *access) {
    if (access == NULL) return;
    memset(access, 0, sizeof *access);
}

static void bump_unapplied(posting_ask_access *access) {
    if (access->unapplied < UINT32_MAX) access->unapplied += 1u;
}

static int32_t find_approver_slot(const posting_ask_access *access, uint32_t person) {
    for (uint32_t idx = 0; idx < POSTING_ASK_APPROVERS_CAP; idx++) {
        if (access->approvers[idx].used != 0 && access->approvers[idx].person == person) return (int32_t)idx;
    }
    return -1;
}

static int32_t find_free_approver_slot(const posting_ask_access *access) {
    for (uint32_t idx = 0; idx < POSTING_ASK_APPROVERS_CAP; idx++) {
        if (access->approvers[idx].used == 0) return (int32_t)idx;
    }
    return -1;
}

static void clear_approver_slot(posting_ask_access *access, int32_t slot) {
    access->approvers[slot] = (posting_ask_approver){0};
    if (access->approver_count > 0) access->approver_count -= 1u;
}

static void apply_approver_slot(posting_ask_access *access, uint32_t person, uint8_t enabled) {
    int32_t slot = find_approver_slot(access, person);
    if (slot >= 0 && enabled == 0) { clear_approver_slot(access, slot); return; }
    if (slot >= 0 || enabled == 0) return;
    slot = find_free_approver_slot(access);
    if (slot < 0) { bump_unapplied(access); return; }
    access->approvers[slot] = (posting_ask_approver){.person = person, .enabled = 1u, .used = 1u};
    if (access->approver_count < POSTING_ASK_APPROVERS_CAP) access->approver_count += 1u;
}

void posting_ask_access_on_approver_set(posting_ask_access *access, const ev_head *head,
                                        const editorial_posting_approver_set *event) {
    (void)head;
    if (access == NULL || event == NULL) return;
    if (event->person == 0 || event->enabled > 1u || !posting_values_all_zero(event->reserved, sizeof event->reserved)) {
        bump_unapplied(access);
        return;
    }
    apply_approver_slot(access, event->person, event->enabled);
}

static int32_t find_editor_slot(const posting_ask_access *access, uint32_t person) {
    for (uint32_t idx = 0; idx < POSTING_ASK_EDITORS_CAP; idx++) {
        if (access->editors[idx].used != 0 && access->editors[idx].person == person) return (int32_t)idx;
    }
    return -1;
}

static int32_t find_free_editor_slot(const posting_ask_access *access) {
    for (uint32_t idx = 0; idx < POSTING_ASK_EDITORS_CAP; idx++) {
        if (access->editors[idx].used == 0) return (int32_t)idx;
    }
    return -1;
}

static void update_existing_editor(posting_ask_access *access, int32_t slot, uint8_t role) {
    if (role != POSTING_ROLE_NONE) { access->editors[slot].role = role; return; }
    access->editors[slot] = (posting_ask_editor){0};
    if (access->editor_count > 0) access->editor_count -= 1u;
}

static void apply_editor_slot(posting_ask_access *access, uint32_t person, uint8_t role) {
    int32_t slot = find_editor_slot(access, person);
    if (slot >= 0) { update_existing_editor(access, slot, role); return; }
    if (role == POSTING_ROLE_NONE) return;
    slot = find_free_editor_slot(access);
    if (slot < 0) { bump_unapplied(access); return; }
    access->editors[slot] = (posting_ask_editor){.person = person, .role = role, .used = 1u};
    if (access->editor_count < POSTING_ASK_EDITORS_CAP) access->editor_count += 1u;
}

void posting_ask_access_on_editor_set(posting_ask_access *access, const ev_head *head,
                                      const editorial_posting_editor_set *event) {
    (void)head;
    if (access == NULL || event == NULL) return;
    if (event->person == 0 || event->role > POSTING_ROLE_EDITOR ||
        !posting_values_all_zero(event->reserved, sizeof event->reserved)) {
        bump_unapplied(access);
        return;
    }
    apply_editor_slot(access, event->person, event->role);
}

static bool audit_valid(const editorial_posting_audited *event) {
    if (event->action > POSTING_TOOL_LAST || event->caller > CALL_CALLER_LOGGED) return false;
    if (event->outcome < POSTING_AUDIT_ALLOWED || event->outcome > POSTING_AUDIT_INVALID) return false;
    return event->reason <= POSTING_REASON_READ_MAX;
}

void posting_ask_access_on_audited(posting_ask_access *access, const ev_head *head,
                                   const editorial_posting_audited *event) {
    uint32_t slot;
    (void)head;
    if (access == NULL || event == NULL) return;
    if (!audit_valid(event)) { bump_unapplied(access); return; }
    slot = access->audit_head % POSTING_ASK_AUDIT_CAP;
    access->audits[slot] = *event;
    access->audit_head = (slot + 1u) % POSTING_ASK_AUDIT_CAP;
    if (access->audit_count < POSTING_ASK_AUDIT_CAP) access->audit_count += 1u;
    if (access->audit_total < UINT32_MAX) access->audit_total += 1u;
}

static bool fold_access_kind(posting_ask_access *access, const ev_head *head, const void *payload) {
    editorial_posting_approver_set approver;
    editorial_posting_editor_set editor;
    if (head->kind == EDITORIAL_POSTING_APPROVER_SET && head->len == sizeof approver) {
        memcpy(&approver, payload, sizeof approver);
        posting_ask_access_on_approver_set(access, head, &approver);
        return true;
    }
    if (head->kind == EDITORIAL_POSTING_EDITOR_SET && head->len == sizeof editor) {
        memcpy(&editor, payload, sizeof editor);
        posting_ask_access_on_editor_set(access, head, &editor);
        return true;
    }
    return false;
}

bool posting_ask_fold(posting_ask_access *access, const ev_head *head, const void *payload) {
    editorial_posting_audited audited;
    if (access == NULL || head == NULL || payload == NULL) return false;
    if (fold_access_kind(access, head, payload)) return true;
    if (head->kind == EDITORIAL_POSTING_AUDITED && head->len == sizeof audited) {
        memcpy(&audited, payload, sizeof audited);
        posting_ask_access_on_audited(access, head, &audited);
        return true;
    }
    bump_unapplied(access);
    return false;
}

bool posting_ask_is_approver(const posting_ask_access *access, uint32_t person) {
    int32_t slot;
    if (access == NULL || person == 0) return false;
    slot = find_approver_slot(access, person);
    return slot >= 0 && access->approvers[slot].enabled == 1u;
}

uint8_t posting_ask_role_of(const posting_ask_access *access, uint32_t person) {
    int32_t slot;
    if (access == NULL || person == 0) return POSTING_ROLE_NONE;
    slot = find_editor_slot(access, person);
    if (slot < 0) return POSTING_ROLE_NONE;
    return access->editors[slot].role <= POSTING_ROLE_EDITOR ? access->editors[slot].role : POSTING_ROLE_NONE;
}

uint32_t posting_ask_approver_count(const posting_ask_access *access) {
    uint32_t total = 0;
    if (access == NULL) return 0;
    for (uint32_t idx = 0; idx < POSTING_ASK_APPROVERS_CAP; idx++) {
        if (access->approvers[idx].used != 0 && access->approvers[idx].enabled == 1u) total += 1u;
    }
    return total;
}

uint32_t posting_ask_editor_count(const posting_ask_access *access) {
    uint32_t total = 0;
    if (access == NULL) return 0;
    for (uint32_t idx = 0; idx < POSTING_ASK_EDITORS_CAP; idx++) {
        if (access->editors[idx].used != 0 && access->editors[idx].role != POSTING_ROLE_NONE) total += 1u;
    }
    return total;
}

uint32_t posting_ask_audit_total(const posting_ask_access *access) {
    return access == NULL ? 0 : access->audit_total;
}

const editorial_posting_audited *posting_ask_audit_last(const posting_ask_access *access) {
    uint32_t slot;
    if (access == NULL || access->audit_count == 0) return NULL;
    slot = (access->audit_head + POSTING_ASK_AUDIT_CAP - 1u) % POSTING_ASK_AUDIT_CAP;
    return &access->audits[slot];
}

uint32_t posting_ask_unapplied_count(const posting_ask_access *access) {
    return access == NULL ? 0 : access->unapplied;
}
