#include "apps/club/face/night_lead/src/night_lead_internal.h"

static void night_lead_invoke_fill_input(const night_lead_call_plan *plan,
                                         const night_lead_reader_ctx *reader, lead_input *input) {
    *input = (lead_input){
        .read_event = night_lead_build_read_event,
        .context = reader,
        .count = plan->counts.shown,
        .events_left = plan->counts.left,
        .events_known = plan->source->cal_state == NIGHT_LEAD_STATE_READ,
    };
    input->shift.state = plan->pick.state;
    input->shift.event = plan->pick.event_index;
}

bool night_lead_call_invoke(night_lead_call_plan *plan, night_lead_bufs *bufs) {
    night_lead_scratch scratch = {0};
    night_lead_reader_ctx reader = {.source = plan->source, .scratch = &scratch,
                                    .running_count = plan->counts.running};
    lead_input input;
    lead_output output = {.name = bufs->name, .name_bytes = LEAD_NAME_BYTES, .first = bufs->first,
                          .first_bytes = LEAD_LINE_BYTES, .second = bufs->second,
                          .second_bytes = LEAD_LINE_BYTES, .event = LEAD_NO_EVENT};
    night_lead_invoke_fill_input(plan, &reader, &input);
    if (plan->pick.has_row) {
        core_str_t work = rows_data_text(plan->source->shift_data, plan->pick.place,
                                         core_str_from_cstr("work_words"), plan->work_digits);
        night_lead_text_parse_work(work, &input.shift);
    }
    if (lead_write_into(&input, &output) != LEAD_DONE) return false;
    night_lead_call_emit_row(plan, bufs);
    night_lead_call_fill_skip(plan, output.event);
    return true;
}
