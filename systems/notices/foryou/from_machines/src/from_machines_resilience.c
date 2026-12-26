#include "systems/notices/foryou/from_machines/src/from_machines_internal.h"

#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

static bool event_aside_valid(const resilience_event_aside *aside) {
    if (aside->seq == 0 || aside->seq > (uint64_t)INT64_MAX) return false;
    if (aside->machines > (uint64_t)(UINT32_MAX - 1)) return false;
    if (aside->list == 0 || aside->deaths == 0) return false;
    if (aside->system == 0 || aside->system > RESILIENCE_SYSTEMS_MOST) return false;
    return aside->state != 0 && resilience_event_aside_sound(aside);
}

static const char *aside_state_word(uint8_t state) {
    if (state == RESILIENCE_EVENT_PUT_ASIDE) return " was set aside after ";
    if (state == RESILIENCE_EVENT_HOLDS_LIST) return " holds the list after ";
    return " state is not known after ";
}

static const char *aside_deaths_word(uint16_t deaths) {
    if (deaths == UINT16_MAX) return " or more crashes.";
    return deaths == 1 ? " crash." : " crashes.";
}

from_machines_result from_machines_event_aside(const from_machines_meta *meta, const resilience_event_aside *aside,
                                               from_machines_out *out) {
    from_machines_result check = fm_check_call(meta, aside, out);
    fm_writer writer;
    if (check != FROM_MACHINES_NONE) return check;
    if (!event_aside_valid(aside)) return FROM_MACHINES_REFUSED_FIELD;
    fm_header header = {.project = meta->project, .kind = NOTICE_KIND_EVENT_SET_ASIDE};
    from_machines_subject_event_aside(aside, header.subject);
    fm_parts parts = {"System ", aside->system, true, ", event ", aside->seq, true};
    check = fm_start_titled(out, &parts, &writer);
    if (check != FROM_MACHINES_NONE) return check;
    fm_writer_text(&writer, "Event ");
    fm_writer_u64(&writer, aside->seq);
    fm_writer_text(&writer, " of system ");
    fm_writer_u64(&writer, aside->system);
    fm_writer_text(&writer, aside_state_word(aside->state));
    fm_writer_u64(&writer, aside->deaths);
    fm_writer_text(&writer, aside_deaths_word(aside->deaths));
    return fm_finish_raise(meta, &header, &writer, out);
}

static bool act_unknown_valid(const resilience_act_unknown *act) {
    if (act->seq == 0 || act->seq > (uint64_t)INT64_MAX || act->asked > (uint64_t)INT64_MAX) return false;
    if (act->list == 0 || act->kind == 0) return false;
    if (act->system == 0 || act->system > RESILIENCE_SYSTEMS_MOST) return false;
    return act->sent_us >= 0 && act->machine <= RESILIENCE_MACHINE_MOST;
}

static const char *act_why_word(uint8_t why) {
    if (why == RESILIENCE_UNKNOWN_PROGRAM_ENDED) return "program ended.";
    if (why == RESILIENCE_UNKNOWN_NO_ANSWER) return "no answer in time.";
    if (why == RESILIENCE_UNKNOWN_TO_SERVICE) return "service does not know.";
    return "not known.";
}

from_machines_result from_machines_act_unknown(const from_machines_meta *meta, const resilience_act_unknown *act,
                                               from_machines_out *out) {
    from_machines_result check = fm_check_call(meta, act, out);
    fm_writer writer;
    if (check != FROM_MACHINES_NONE) return check;
    if (!act_unknown_valid(act)) return FROM_MACHINES_REFUSED_FIELD;
    fm_header header = {.project = meta->project != 0 ? meta->project : act->project, .kind = NOTICE_KIND_ACT_UNKNOWN_END};
    from_machines_subject_act_unknown(act, header.subject);
    fm_parts parts = {"System ", act->system, true, ", act ", act->seq, true};
    check = fm_start_titled(out, &parts, &writer);
    if (check != FROM_MACHINES_NONE) return check;
    fm_writer_text(&writer, "Act ");
    fm_writer_u64(&writer, act->seq);
    fm_writer_text(&writer, " of system ");
    fm_writer_u64(&writer, act->system);
    fm_writer_text(&writer, " has an unknown end; reason is ");
    fm_writer_text(&writer, act_why_word(act->why));
    return fm_finish_raise(meta, &header, &writer, out);
}
