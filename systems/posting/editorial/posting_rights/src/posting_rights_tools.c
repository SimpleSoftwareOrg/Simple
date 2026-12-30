#include <string.h>

#include "systems/posting/editorial/posting_rights/posting_rights.h"

enum { POSTING_ASK_COMPOSE_TOOL = 22 };

typedef struct posting_rights_named_tool {
    const char *name;
    size_t len;
    uint8_t tool;
    uint8_t reserved[7];
} posting_rights_named_tool;

static const posting_rights_named_tool POSTING_RIGHTS_APPROVER_NAMES[] = {
    {.name = "approve", .len = 7u, .tool = POSTING_TOOL_APPROVE},
    {.name = "approve_period", .len = 14u, .tool = POSTING_TOOL_APPROVE_PERIOD},
    {.name = "clear", .len = 5u, .tool = POSTING_TOOL_CLEAR},
    {.name = "resolve", .len = 7u, .tool = POSTING_TOOL_RESOLVE}
};

static const posting_rights_named_tool POSTING_RIGHTS_OWNER_NAMES[] = {
    {.name = "channel_set", .len = 11u},
    {.name = "route_ids_set", .len = 13u},
    {.name = "rule_set", .len = 8u},
    {.name = "switch_set", .len = 10u}
};

bool posting_ask_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool is_read_action(uint8_t action) {
    return action == POSTING_TOOL_WAITING || action == POSTING_TOOL_SHOW || action == POSTING_TOOL_WHERE ||
           action == POSTING_TOOL_ALERTS || action == POSTING_TOOL_WAITING_ALL;
}

bool posting_ask_tool_known(uint16_t tool) {
    return tool < POSTING_TOOLS || tool == POSTING_TOOL_ALERTS || tool == POSTING_TOOL_WAITING_ALL ||
           tool == POSTING_TOOL_CLEAR || tool == POSTING_TOOL_RESOLVE;
}

static bool is_approver_action(uint8_t action) {
    return action == POSTING_TOOL_APPROVE || action == POSTING_TOOL_APPROVE_PERIOD || action == POSTING_TOOL_CLEAR ||
           action == POSTING_TOOL_RESOLVE;
}

uint8_t posting_ask_authorize(const posting_ask_access *access, const call_ticket *ticket, uint8_t action) {
    uint8_t role;
    if (ticket->caller != CALL_CALLER_PERSON || ticket->person == 0) return POSTING_REASON_CALLER_CLASS;
    if (is_approver_action(action)) {
        return posting_ask_is_approver(access, ticket->person) ? POSTING_REASON_OK : POSTING_REASON_NOT_APPROVER;
    }
    role = posting_ask_role_of(access, ticket->person);
    if (is_read_action(action)) return role >= POSTING_ROLE_READER ? POSTING_REASON_OK : POSTING_REASON_ROLE_DENIED;
    return role >= POSTING_ROLE_EDITOR ? POSTING_REASON_OK : POSTING_REASON_ROLE_DENIED;
}

bool posting_ask_answered_elsewhere(uint16_t tool) {
    if (tool >= EDITORIAL_SETUP_TOOL_FIRST && tool <= EDITORIAL_SETUP_TOOL_LAST) return true;
    return tool == POSTING_ASK_COMPOSE_TOOL;
}

static uint8_t posting_rights_approver_tool(const char *action, size_t len) {
    size_t total = sizeof POSTING_RIGHTS_APPROVER_NAMES / sizeof POSTING_RIGHTS_APPROVER_NAMES[0];
    for (size_t index = 0u; index < total; index++) {
        const posting_rights_named_tool *item = &POSTING_RIGHTS_APPROVER_NAMES[index];
        if (len == item->len && memcmp(action, item->name, item->len) == 0) return item->tool;
    }
    return POSTING_TOOL_UNKNOWN;
}

static bool posting_rights_is_owner_action(const char *action, size_t len) {
    size_t total = sizeof POSTING_RIGHTS_OWNER_NAMES / sizeof POSTING_RIGHTS_OWNER_NAMES[0];
    for (size_t index = 0u; index < total; index++) {
        const posting_rights_named_tool *item = &POSTING_RIGHTS_OWNER_NAMES[index];
        if (len == item->len && memcmp(action, item->name, item->len) == 0) return true;
    }
    return false;
}

static bool posting_rights_has_inputs(const posting_rights_ask *ask, const char *action, size_t len) {
    if (ask == NULL || ask->access == NULL || ask->ticket == NULL) return false;
    return action != NULL && len != 0u;
}

uint8_t posting_rights_missing_span(const posting_rights_ask *ask, const char *action, size_t len) {
    uint8_t tool;
    if (!posting_rights_has_inputs(ask, action, len)) return 0u;
    if (posting_ask_authorize(ask->access, ask->ticket, POSTING_TOOL_SHOW) != POSTING_REASON_OK) return 0u;
    tool = posting_rights_approver_tool(action, len);
    if (tool != POSTING_TOOL_UNKNOWN) {
        return posting_ask_authorize(ask->access, ask->ticket, tool) != POSTING_REASON_OK
                   ? POSTING_RIGHTS_NEED_APPROVER : 0u;
    }
    if (posting_rights_is_owner_action(action, len) && ask->is_owner == 0u) return POSTING_RIGHTS_NEED_OWNER;
    return 0u;
}

uint8_t posting_rights_missing_action(const posting_rights_ask *ask, const char *action) {
    if (action == NULL) return 0u;
    return posting_rights_missing_span(ask, action, strlen(action));
}

core_str_t posting_rights_note(uint8_t missing) {
    static const char BOTH[] = "You cannot approve or resolve: ask one of the approvers.\n"
                               "You cannot change the channel's settings: ask one of the owners.\n";
    static const size_t FIRST = sizeof "You cannot approve or resolve: ask one of the approvers.\n" - 1u;
    const size_t from = (missing & POSTING_RIGHTS_NEED_APPROVER) != 0u ? 0u : FIRST;
    const size_t end = (missing & POSTING_RIGHTS_NEED_OWNER) != 0u ? sizeof BOTH - 1u : FIRST;
    return (core_str_t){.ptr = &BOTH[from], .len = end - from};
}
