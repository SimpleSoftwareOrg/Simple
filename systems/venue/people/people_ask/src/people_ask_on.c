#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/venue/people/people_ask/src/people_ask_glue.h"

typedef void (*people_ask_fn)(const call_request *call, args_reader *reader, ev_out *out);

static const people_ask_fn people_ask_tools[PEOPLE_TOOL_COUNT] = {people_ask_list, people_ask_add, people_ask_update,
                                                                  people_ask_remove};

static const char people_ask_internal_failure[] = "the list of people is not available";

static void people_ask_answer(people_answered *answered, core_str_t text, ev_out *out) {
    unsigned char *tail;
    if (!core_narrow_u16(text.len, &answered->text_bytes)) return;
    tail = people_ask_emit_people_answered(out, answered, answered->text_bytes);
    if (tail == NULL) return;
    if (answered->text_bytes > 0u) memcpy(tail, text.ptr, answered->text_bytes);
    ev_commit(out);
}

void people_ask_broken(const call_request *call, ev_out *out) {
    core_str_t text = core_str_from_cstr(people_ask_internal_failure);
    people_answered answered = {.call = *call, .outcome = PEOPLE_OUTCOME_REFUSED};
    people_ask_answer(&answered, text, out);
}

void people_ask_refuse(const call_request *call, const args_reader *reader, ev_out *out) {
    core_str_t text = core_buf_str(reader->text);
    people_answered answered = {.call = *call, .outcome = PEOPLE_OUTCOME_BAD_ARGUMENTS};
    people_ask_answer(&answered, text, out);
}

static bool people_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool people_ask_envelope_holds(const call_request *call) {
    if (!people_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

typedef struct people_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} people_ask_work;

static bool people_ask_open(people_ask_work *work, const call_request *call, const ev_view *view,
                            people_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= PEOPLE_TOOL_COUNT || tail_bytes != call->args_bytes) return false;
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void people_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    people_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    people_ask_work work;
    (void)head;
    if (!people_ask_envelope_holds(event)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || !people_ask_open(&work, event, view, scratch)) {
        people_ask_broken(event, out);
        return;
    }
    people_ask_tools[event->ticket.tool](event, &work.reader, out);
}
