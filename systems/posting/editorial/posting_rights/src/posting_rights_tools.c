#include "systems/posting/editorial/posting_rights/posting_rights.h"

enum { POSTING_ASK_COMPOSE_TOOL = 22 };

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
