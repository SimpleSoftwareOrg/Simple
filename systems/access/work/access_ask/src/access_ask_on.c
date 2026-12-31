#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/access/work/access_ask/src/access_ask_glue.h"

static const access_ask_do_fn access_ask_tools[ACCESS_TOOL_COUNT] = {
    access_ask_do_list,
    access_ask_do_list,
    access_ask_do_list,
    access_ask_do_invite,
    access_ask_do_invitation_withdraw,
    access_ask_do_person_remove,
    access_ask_do_owner_accept,
    access_ask_do_team_add,
    access_ask_do_team_take_out,
    access_ask_do_list,
    access_ask_do_passkey_remove,
    access_ask_do_list,
    access_ask_do_session_end,
    access_ask_do_list,
    access_ask_do_act_refuse,
    access_ask_do_list,
    access_ask_do_list,
    access_ask_do_opener_machine_in,
    access_ask_do_opener_take_out,
    access_ask_do_opener_replace_paper,
    access_ask_do_content_open,
};

typedef struct access_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} access_ask_work;

void access_ask_answer(const access_ask_run *run, uint8_t outcome, uint8_t refusal, uint64_t number) {
    access_answered answered = {
        .call = *run->call,
        .number = number,
        .first = run->wish.first,
        .second = run->wish.second,
        .outcome = outcome,
        .refusal = refusal,
    };
    if (access_ask_emit_access_answered(run->out, &answered, 0) != NULL) ev_commit(run->out);
}

static void access_ask_bad_arguments(const access_ask_run *run) {
    core_str_t text = core_buf_str(run->reader->text);
    uint16_t text_bytes = core_at_most_u16(text.len, ACCESS_ASK_TEXT_BYTES);
    access_answered answered = {
        .call = *run->call,
        .outcome = ACCESS_BAD_ARGUMENTS,
        .text_bytes = text_bytes,
    };
    unsigned char *tail = access_ask_emit_access_answered(run->out, &answered, text_bytes);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(run->out);
}

static bool access_ask_envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_MAX) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static access_ask_facts access_ask_read_facts(const ev_view *view) {
    access_ask_facts facts = {
        .members = access_ask_read_members(view),
        .owners = access_ask_read_owners(view),
        .teams = access_ask_read_teams(view),
        .invites = access_ask_read_invites(view),
        .keys = access_ask_read_keys(view),
        .sessions = access_ask_read_sessions(view),
        .waiting = access_ask_read_waiting(view),
        .openers = access_ask_read_openers(view),
        .asked = access_ask_read_asked(view),
    };
    return facts;
}

static bool access_ask_facts_present(const access_ask_facts *facts) {
    return facts->members != NULL && facts->owners != NULL && facts->teams != NULL && facts->invites != NULL &&
           facts->keys != NULL && facts->sessions != NULL && facts->waiting != NULL && facts->openers != NULL &&
           facts->asked != NULL;
}

static bool access_ask_open(access_ask_work *work, const call_request *call, const ev_view *view, access_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= ACCESS_TOOL_COUNT || tail_bytes != call->args_bytes) return false;
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

static void access_ask_dispatch(access_ask_run *run) {
    uint8_t refusal = 0;
    access_ask_read_arguments(run->reader, run->call->ticket.tool, &run->wish);
    if (args_failing(run->reader)) {
        access_ask_bad_arguments(run);
        return;
    }
    run->asker = access_ask_who(&run->facts, run->call);
    refusal = access_ask_refused_right(run);
    if (refusal == 0u) {
        refusal = access_ask_tools[run->call->ticket.tool](run);
        if (refusal != 0u && run->asker.kind != ACTS_ASKER_PERSON) refusal = ACCESS_NOT_POSSIBLE;
    }
    if (refusal != 0u) access_ask_answer(run, ACCESS_REFUSED, refusal, run->wish.number);
}

void access_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    access_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    access_ask_work work;
    access_ask_run run = {.head = head, .call = event, .out = out, .facts = access_ask_read_facts(view)};
    if (!access_ask_envelope_holds(event)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || !access_ask_facts_present(&run.facts) ||
        !access_ask_open(&work, event, view, scratch)) {
        access_ask_answer(&run, ACCESS_BROKEN, ACCESS_NOT_REFUSED, 0);
        return;
    }
    run.reader = &work.reader;
    access_ask_dispatch(&run);
}
