#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/venue/calendar/calendar_ask/src/calendar_ask_glue.h"

typedef void (*calendar_ask_fn)(const calendar_ask_run *run);

static const calendar_ask_fn calendar_ask_tools[CALENDAR_TOOLS] = {calendar_ask_upcoming, calendar_ask_find,
                                                                   calendar_ask_series, calendar_ask_content};

static const char calendar_ask_internal_failure[] = "the calendar is not available";

typedef struct calendar_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} calendar_ask_work;

static void calendar_ask_answer(const calendar_answered *answered, core_str_t text, ev_out *out) {
    calendar_answered fixed = *answered;
    unsigned char *tail = NULL;
    if (!core_narrow_u16(text.len, &fixed.text_bytes)) return;
    tail = calendar_ask_emit_calendar_answered(out, &fixed, fixed.text_bytes);
    if (tail == NULL) return;
    if (fixed.text_bytes > 0u) memcpy(tail, text.ptr, fixed.text_bytes);
    ev_commit(out);
}

static void calendar_ask_content_answer(const calendar_content_answered *answered, core_str_t text, ev_out *out) {
    calendar_content_answered fixed = *answered;
    unsigned char *tail = NULL;
    if (text.len > CALENDAR_ANSWERED_TEXT_MAX) return;
    fixed.text_bytes = text.len & UINT16_MAX;
    tail = calendar_ask_emit_calendar_content_answered(out, &fixed, text.len & UINT32_MAX);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void calendar_ask_broken(const call_request *call, ev_out *out) {
    core_str_t text = core_str_from_cstr(calendar_ask_internal_failure);
    if (call->ticket.tool == CALENDAR_ASK_CONTENT) {
        calendar_content_answered answered = {.call = *call, .outcome = CALENDAR_CONTENT_OUTCOME_BROKEN};
        calendar_ask_content_answer(&answered, text, out);
        return;
    }
    calendar_answered answered = {.call = *call, .outcome = CALENDAR_OUTCOME_BROKEN};
    calendar_ask_answer(&answered, text, out);
}

void calendar_ask_refuse(const calendar_ask_run *run) {
    calendar_answered answered = {.call = *run->call, .outcome = CALENDAR_OUTCOME_BAD_ARGUMENTS};
    calendar_ask_answer(&answered, core_buf_str(run->reader->text), run->out);
}

void calendar_ask_read(const calendar_ask_run *run, calendar_answered *answered) {
    answered->call = *run->call;
    calendar_ask_answer(answered, (core_str_t){NULL, 0}, run->out);
}

void calendar_ask_content_refuse(const calendar_ask_run *run) {
    calendar_content_answered answered = {.call = *run->call, .outcome = CALENDAR_CONTENT_OUTCOME_BAD_ARGUMENTS};
    calendar_ask_content_answer(&answered, core_buf_str(run->reader->text), run->out);
}

void calendar_ask_content_read(const calendar_ask_run *run, calendar_content_answered *answered) {
    answered->call = *run->call;
    calendar_ask_content_answer(answered, (core_str_t){NULL, 0}, run->out);
}

static bool calendar_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool calendar_ask_envelope_holds(const call_request *call) {
    if (!calendar_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool calendar_ask_open(calendar_ask_work *work, const call_request *call, const ev_view *view,
                              calendar_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= CALENDAR_TOOLS || tail_bytes != call->args_bytes) return false;
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void calendar_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    calendar_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    calendar_ask_work work;
    calendar_ask_run run = {.call = event, .reader = &work.reader, .calendar = calendar_ask_read_calendar(view),
                            .out = out};
    (void)head;
    if (!calendar_ask_envelope_holds(event)) return;
    if (run.calendar == NULL || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !calendar_ask_open(&work, event, view, scratch)) {
        calendar_ask_broken(event, out);
        return;
    }
    calendar_ask_tools[event->ticket.tool](&run);
}
