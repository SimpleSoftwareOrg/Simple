#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

enum { MODE_LOG = 2 };

static const char empty_text[] = "";

uint8_t mcpserve_service_caller(uint8_t identity) {
    if (identity == CALL_CALLER_READER) return CALL_CALLER_READER;
    if (identity == HTTP_IDENTITY_DESK) return CALL_CALLER_DESK;
    if (identity == HTTP_IDENTITY_INBOX) return CALL_CALLER_INBOX;
    return 0;
}

static uint8_t pending_reader_of(uint8_t caller) {
    if (caller == CALL_CALLER_READER) return MCPSERVE_CALLER_READER;
    if (caller == CALL_CALLER_DESK) return MCPSERVE_CALLER_DESK;
    if (caller == CALL_CALLER_INBOX) return MCPSERVE_CALLER_INBOX;
    return MCPSERVE_CALLER_PERSON;
}

static void identify(mcpserve_work *work, mcpserve_taking *call, const caller_admission *admission) {
    uint32_t person = 0;
    bool service = admission->kind == CALLER_ADMIT_SERVICE;
    call->caller = service ? mcpserve_service_caller(call->event->check.identity) : CALL_CALLER_PERSON;
    call->reader = service ? pending_reader_of(call->caller) : MCPSERVE_CALLER_PERSON;
    if (!service && call->event->check.mode == MODE_LOG) call->caller = CALL_CALLER_LOGGED;
    call->email = admission->email;
    if (work->table->menu.server.has_directory != 1u) {
        if (service) mcpserve_send_now(work, call, 0);
        if (!service) mcpserve_answer_taking(work, call, 0, core_str_from_cstr(caller_refusal_text(0)));
        return;
    }
    person = mcpserve_person_of(mcpserve_read_emails(work->view), call->email);
    if (person != 0u) mcpserve_send_now(work, call, person);
    if (person == 0u) mcpserve_park(work, call);
}

static core_str_t service_email(const mcpserve_work *work) {
    core_str_t email = {NULL, 1};
    if (!served_text(work->table, work->table->menu.server.service_email, &email)) return (core_str_t){NULL, 1};
    return email;
}

caller_admission mcpserve_admit(const mcpserve_work *work, const http_received *event, const mcpserve_parts *parts) {
    caller_parts who = {parts->kid, parts->email, parts->claim};
    return caller_admit(&event->check, &who, service_email(work));
}

static caller_admission admit_to(const mcpserve_work *work, const mcpserve_taking *call) {
    caller_admission admission = mcpserve_admit(work, call->event, call->parts);
    const declare_table *front = mcpserve_read_front(work->view);
    core_str_t name = {NULL, 0};
    uint8_t caller = mcpserve_service_caller(call->event->check.identity);
    if (admission.kind != CALLER_ADMIT_SERVICE) return admission;
    (void)served_text(work->table, work->table->menu.tools[call->tool].name, &name);
    if (declare_service_may_as(front, caller, name)) return admission;
    return declare_service_system_refuses(front, name) ? admission : caller_refuse_action();
}

static mcpserve_taking taking_of(const mcpserve_work *work, const http_received *event, const mcpserve_parts *parts, const mcp_in_t *request) {
    served_list list = mcpserve_list_of(work);
    served_pair slots = served_slots_of(&list, (served_pair){work->wrap.family, work->wrap.action});
    uint16_t tool = served_tool_slot(&list, work->wrap.toolset, work->wrap.tool);
    return (mcpserve_taking){event, parts, request, tool, slots.family, slots.action, 0, 0, {NULL, 0}};
}

void mcpserve_take_call(mcpserve_work *work, const http_received *event, const mcpserve_parts *parts,
                        const mcp_in_t *request) {
    mcpserve_taking call = taking_of(work, event, parts, request);
    caller_admission admission;
    if (call.tool == SERVED_NO_SLOT || call.family == SERVED_NO_SLOT || call.action == SERVED_NO_SLOT) {
        mcpserve_answer_taking(work, &call, 1u, (core_str_t){empty_text, 0});
        return;
    }
    admission = admit_to(work, &call);
    if (admission.kind == CALLER_ADMIT_FORGED) {
        (void)mcpserve_send_bare(work, MCPSERVE_STATUS_FORBIDDEN);
        return;
    }
    if (admission.kind == CALLER_ADMIT_EMAIL || admission.kind == CALLER_ADMIT_SERVICE) {
        identify(work, &call, &admission);
        return;
    }
    mcpserve_answer_taking(work, &call, 0, admission.refusal);
}
