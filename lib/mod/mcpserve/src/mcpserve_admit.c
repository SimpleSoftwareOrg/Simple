#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

enum { MODE_LOG = 2 };

static const char empty_text[] = "";

static void identify(mcpserve_work *work, mcpserve_taking *call, const caller_admission *admission) {
    uint32_t person = 0;
    bool service = admission->kind == CALLER_ADMIT_SERVICE;
    call->service = admission->service;
    call->caller = service ? admission->service : CALL_CALLER_PERSON;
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

static core_str_t worker_email(const mcpserve_work *work, uint8_t identity) {
    const declare_service *worker = declare_service_of(mcpserve_read_front(work->view), identity);
    return core_str_from_cstr(worker == NULL || worker->email == NULL ? empty_text : worker->email);
}

static caller_emails service_emails(const mcpserve_work *work) {
    caller_emails emails = {{NULL, 1}, worker_email(work, HTTP_IDENTITY_DESK), worker_email(work, HTTP_IDENTITY_INBOX)};
    if (!served_text(work->table, work->table->menu.server.service_email, &emails.reader)) emails.reader = (core_str_t){NULL, 1};
    return emails;
}

uint8_t mcpserve_service_class(const mcpserve_work *work, core_str_t email) {
    if (email.len > 0u && caller_email_equal(email, worker_email(work, HTTP_IDENTITY_DESK))) return CALL_CALLER_DESK;
    if (email.len > 0u && caller_email_equal(email, worker_email(work, HTTP_IDENTITY_INBOX))) return CALL_CALLER_INBOX;
    return CALL_CALLER_READER;
}

static bool may_call(const mcpserve_work *work, const caller_admission *admission, uint16_t tool) {
    core_str_t name = {NULL, 0};
    if (admission->kind != CALLER_ADMIT_SERVICE || admission->reader == 1u) return true;
    if (!served_text(work->table, work->table->menu.tools[tool].name, &name)) return false;
    return declare_service_calls(declare_service_of(mcpserve_read_front(work->view), admission->service), name);
}

static caller_admission admit(const mcpserve_work *work, const mcpserve_taking *call) {
    caller_parts who = {call->parts->kid, call->parts->email, call->parts->claim};
    caller_emails emails = service_emails(work);
    caller_admission admission = caller_admit_services(&call->event->check, &who, &emails);
    if (may_call(work, &admission, call->tool)) return admission;
    return (caller_admission){.kind = CALLER_ADMIT_REFUSED, .refusal = caller_action_refusal()};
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
    admission = admit(work, &call);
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
