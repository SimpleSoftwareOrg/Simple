#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/venue/people/people/src/people_glue.h"

bool people_reject(ev_out *out, const people_request *request, const people_problem *problem) {
    people_rejected rejected = {.person = problem->person, .holder = problem->holder, .request = request->kind,
                                .reason = problem->reason};
    return people_emit_people_rejected(out, &rejected);
}

bool people_answer(ev_out *out, const people_request *request, uint8_t outcome, const people_problem *problem) {
    bool taken = problem->reason == PEOPLE_REJECT_EMAIL_TAKEN;
    core_str_t text = taken ? request->text : (core_str_t){NULL, 0};
    people_answered answered = {.call = *request->call, .person = problem->person, .holder = problem->holder,
                                .outcome = outcome, .reason = problem->reason,
                                .name_given = request->name_given, .email_given = request->email_given};
    unsigned char *tail;
    if (!core_narrow_u16(text.len, &answered.text_bytes)) return false;
    tail = people_emit_people_answered(out, &answered, answered.text_bytes);
    if (tail == NULL) return false;
    if (answered.text_bytes > 0) memcpy(tail, text.ptr, answered.text_bytes);
    ev_commit(out);
    return true;
}

bool people_refuse(ev_out *out, const people_request *request, const people_problem *problem) {
    if (!people_reject(out, request, problem)) return false;
    return people_answer(out, request, PEOPLE_OUTCOME_REFUSED, problem);
}

bool people_known(ev_out *out, uint64_t conn, uint32_t person, core_str_t email) {
    caller_known known = {.conn = conn, .person = person};
    unsigned char *tail;
    if (!core_narrow_u16(email.len, &known.email_bytes)) return false;
    tail = people_emit_caller_known(out, &known, known.email_bytes);
    if (tail == NULL) return false;
    if (known.email_bytes > 0) memcpy(tail, email.ptr, known.email_bytes);
    ev_commit(out);
    return true;
}

bool people_gone(ev_out *out, uint32_t person) {
    caller_gone gone = {.person = person};
    return people_emit_caller_gone(out, &gone);
}

bool people_emit_new_person(ev_out *out, uint32_t person, core_str_t name, core_str_t email) {
    core_str_t shown = name.len > 0 ? name : people_local_part(email);
    people_added added = {.person = person};
    unsigned char *tail;
    if (!core_narrow_u16(shown.len, &added.name_bytes) || !core_narrow_u16(email.len, &added.email_bytes)) return false;
    tail = people_emit_people_added(out, &added, (uint32_t)added.name_bytes + added.email_bytes);
    if (tail == NULL) return false;
    if (added.name_bytes > 0) memcpy(tail, shown.ptr, added.name_bytes);
    if (added.email_bytes > 0) memcpy(tail + added.name_bytes, email.ptr, added.email_bytes);
    ev_commit(out);
    return true;
}
