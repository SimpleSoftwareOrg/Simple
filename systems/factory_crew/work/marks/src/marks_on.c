#include <stddef.h>
#include <stdint.h>

#include "systems/factory_crew/work/marks/src/marks_glue.h"

void marks_on_asked(const ev_view *view, const ev_head *head, const crew_asked *event, ev_out *out) {
    marks_turn turn = {.before = marks_read_book(view), .head = head, .out = out};
    marks_request request = {.asked = event};
    crew_answered answered = {.asked = head->seq};
    if (turn.before == NULL) return;
    request.text.bytes = ev_view_tail(view, &request.text.len);
    if (event->what == CREW_ASK_ROLE) {
        answered.result = marks_ask_role(&turn, &request, &answered.made);
        (void)marks_emit_answered(out, &answered);
    } else if (event->what == CREW_ASK_EXAM) {
        answered.result = marks_ask_exam(&turn, &request, &answered.made);
        (void)marks_emit_answered(out, &answered);
    }
}

void marks_on_work_judged(const ev_view *view, const ev_head *head, const crew_work_judged *event, ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    (void)out;
}

void marks_on_seat_cost(const ev_view *view, const ev_head *head, const crew_seat_cost *event, ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    (void)out;
}
