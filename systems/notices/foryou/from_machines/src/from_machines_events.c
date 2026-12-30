#include "systems/notices/foryou/from_machines/src/from_machines_internal.h"

#include <string.h>

#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

enum { COPIES_ENOUGH = 2 };

static void write_disk_target(fm_writer *writer, const from_machines_disk_fact *fact) {
    if (fact->path_len > 0) {
        fm_writer_clean(writer, fact->path, fact->path_len);
        return;
    }
    fm_writer_text(writer, "disk ");
    fm_writer_u64(writer, fact->root);
}

static void write_disk_words(fm_writer *writer, const from_machines_disk_fact *fact) {
    if (fact->verdict == FILLRULE_LOW) {
        fm_writer_text(writer, "Free space on ");
        write_disk_target(writer, fact);
        fm_writer_text(writer, " is below the floor.");
        return;
    }
    if (fact->verdict == FILLRULE_FILLS) {
        fm_writer_text(writer, "Disk ");
        write_disk_target(writer, fact);
        fm_writer_text(writer, fact->full_s > 0 ? " is filling up; forecast is known." : " is filling up; time until full is not known.");
        return;
    }
    fm_writer_text(writer, "Free space on ");
    write_disk_target(writer, fact);
    fm_writer_text(writer, " is not known.");
}

static from_machines_result check_disk_fact(const from_machines_disk_fact *fact) {
    if (fact->root > FROM_MACHINES_DISK_ROOT_MOST) return FROM_MACHINES_REFUSED_FIELD;
    if (fact->path == NULL && fact->path_len > 0) return FROM_MACHINES_REFUSED_ARG;
    return fact->path_len > FROM_MACHINES_PATH_MOST ? FROM_MACHINES_REFUSED_LIMIT : FROM_MACHINES_NONE;
}

from_machines_result from_machines_disk(const from_machines_meta *meta, const from_machines_disk_fact *fact,
                                        from_machines_out *out) {
    from_machines_result check = fm_check_call(meta, fact, out);
    fm_writer writer;
    if (check != FROM_MACHINES_NONE) return check;
    check = check_disk_fact(fact);
    if (check != FROM_MACHINES_NONE) return check;
    fm_header header = {.opens_number = fact->machine, .project = meta->project, .kind = NOTICE_KIND_DISK_FILLS,
                        .opens = NOTICE_KINDS_OPEN_MACHINE};
    from_machines_subject_disk(fact->machine, fact->root, header.subject);
    if (fact->gone || fact->verdict == FILLRULE_FINE) return fm_emit_over(meta, header.kind, header.subject, out);
    fm_parts parts = {"Machine ", fact->machine, true, ", disk ", fact->root, true};
    check = fm_start_titled(out, &parts, &writer);
    if (check != FROM_MACHINES_NONE) return check;
    write_disk_words(&writer, fact);
    return fm_finish_raise(meta, &header, &writer, out);
}

static const char *work_sentence(uint8_t work_state) {
    if (work_state == FROM_MACHINES_WORK_MOVED) return " is away. Its work was moved.";
    if (work_state == FROM_MACHINES_WORK_WAITS) return " is away. Its work waits.";
    return " is away. Work state is not known.";
}

from_machines_result from_machines_node_changed(const from_machines_meta *meta, const from_machines_node_fact *fact,
                                                from_machines_out *out) {
    from_machines_result check = fm_check_call(meta, fact, out);
    fm_writer writer;
    if (check != FROM_MACHINES_NONE) return check;
    if (fact->event.node > NODEWORK_NODE_LAST) return FROM_MACHINES_REFUSED_FIELD;
    if (fact->event.health == NODEWORK_SUSPECT) return FROM_MACHINES_NONE;
    fm_header header = {.opens_number = fact->event.node, .project = meta->project, .kind = NOTICE_KIND_MACHINE_LOST,
                        .opens = NOTICE_KINDS_OPEN_MACHINE};
    from_machines_subject_node(fact->event.node, header.subject);
    if (fact->event.health == NODEWORK_HEALTHY) return fm_emit_over(meta, header.kind, header.subject, out);
    fm_parts parts = {"Machine ", fact->event.node, true, NULL, 0, false};
    check = fm_start_titled(out, &parts, &writer);
    if (check != FROM_MACHINES_NONE) return check;
    fm_writer_text(&writer, "Machine ");
    fm_writer_u64(&writer, fact->event.node);
    fm_writer_text(&writer, fact->event.health == NODEWORK_AWAY ? work_sentence(fact->work_state) : " health is not known.");
    return fm_finish_raise(meta, &header, &writer, out);
}

static const char *proc_reason_word(uint8_t reason) {
    if (reason == PROC_UNKNOWN_AGAIN) return "repeated request.";
    if (reason == PROC_UNKNOWN_LOST_CHILD) return "lost child.";
    if (reason == PROC_UNKNOWN_WAIT_FAILED) return "wait failed.";
    return "not known.";
}

static bool in_group_window(const from_machines_proc_fact *fact) {
    if (fact->begin_us <= 0 || fact->at_us < fact->begin_us) return false;
    return fact->at_us - fact->begin_us < FROM_MACHINES_GROUP_US;
}

static from_machines_result write_proc_group(const from_machines_meta *meta, const from_machines_proc_fact *fact,
                                             from_machines_out *out) {
    fm_header header = {.opens_number = fact->machine, .project = meta->project, .kind = NOTICE_KIND_ACT_UNKNOWN_END,
                        .opens = NOTICE_KINDS_OPEN_MACHINE};
    fm_writer writer;
    if (fact->machine == 0 || fact->count == 0 || !in_group_window(fact)) return FROM_MACHINES_REFUSED_FIELD;
    from_machines_subject_proc_group(fact->machine, fact->begin_us, header.subject);
    fm_parts parts = {"Machine ", fact->machine, true, NULL, 0, false};
    from_machines_result check = fm_start_titled(out, &parts, &writer);
    if (check != FROM_MACHINES_NONE) return check;
    fm_writer_text(&writer, "Machine ");
    fm_writer_u64(&writer, fact->machine);
    fm_writer_text(&writer, " is away; ");
    fm_writer_u64(&writer, fact->count);
    fm_writer_text(&writer, fact->count == 1 ? " run had an unknown end in the same 2 minutes." : " runs had an unknown end in the same 2 minutes.");
    return fm_finish_raise(meta, &header, &writer, out);
}

from_machines_result from_machines_proc_unknown(const from_machines_meta *meta, const from_machines_proc_fact *fact,
                                                from_machines_out *out) {
    from_machines_result check = fm_check_call(meta, fact, out);
    fm_writer writer;
    if (check != FROM_MACHINES_NONE) return check;
    if (fact->at_us < 0) return FROM_MACHINES_REFUSED_FIELD;
    if (fact->machine_away) return write_proc_group(meta, fact, out);
    if (fact->event.run_id == 0) return FROM_MACHINES_REFUSED_FIELD;
    fm_header header = {.opens_number = fact->event.run_id, .project = meta->project, .kind = NOTICE_KIND_ACT_UNKNOWN_END,
                        .opens = NOTICE_KINDS_OPEN_RUN};
    from_machines_subject_proc(fact->event.run_id, fact->event.request_seq, header.subject);
    bool request_known = fact->event.request_seq != 0;
    fm_parts parts = {"Run ", fact->event.run_id, true, request_known ? ", request " : NULL, fact->event.request_seq, request_known};
    check = fm_start_titled(out, &parts, &writer);
    if (check != FROM_MACHINES_NONE) return check;
    fm_writer_text(&writer, "Act end is not known; reason is ");
    fm_writer_text(&writer, proc_reason_word(fact->event.reason));
    return fm_finish_raise(meta, &header, &writer, out);
}

from_machines_result from_machines_copies(const from_machines_meta *meta, const from_machines_copies_fact *fact,
                                          from_machines_out *out) {
    from_machines_result check = fm_check_call(meta, fact, out);
    fm_writer writer;
    if (check != FROM_MACHINES_NONE) return check;
    if (fact->list == 0) return FROM_MACHINES_REFUSED_FIELD;
    fm_header header = {.project = meta->project, .kind = NOTICE_KIND_SINGLE_COPY_LEFT};
    from_machines_subject_copies(fact->list, header.subject);
    if (fact->copies >= COPIES_ENOUGH) return fm_emit_over(meta, header.kind, header.subject, out);
    fm_parts parts = {"List ", fact->list, true, NULL, 0, false};
    check = fm_start_titled(out, &parts, &writer);
    if (check != FROM_MACHINES_NONE) return check;
    fm_writer_text(&writer, fact->copies == 1 ? "Only 1 copy is left in the house." : "No copy is left in the house.");
    return fm_finish_raise(meta, &header, &writer, out);
}

static bool known_resource(uint8_t resource) {
    return resource >= FROM_MACHINES_RESOURCE_PROCESSOR && resource <= FROM_MACHINES_RESOURCE_NETWORK;
}

static const char *resource_word(uint8_t resource) {
    if (resource == FROM_MACHINES_RESOURCE_PROCESSOR) return "processor";
    if (resource == FROM_MACHINES_RESOURCE_MEMORY) return "memory";
    if (resource == FROM_MACHINES_RESOURCE_DISK) return "disk";
    if (resource == FROM_MACHINES_RESOURCE_NETWORK) return "network";
    return "not known";
}

static void write_days(fm_writer *writer, const from_machines_capacity_fact *fact) {
    if (!fact->days_known) {
        fm_writer_text(writer, "; when is not known.");
        return;
    }
    if (fact->in_days == 0) {
        fm_writer_text(writer, " now.");
        return;
    }
    fm_writer_text(writer, " in ");
    fm_writer_u64(writer, fact->in_days);
    fm_writer_text(writer, fact->in_days == 1 ? " day." : " days.");
}

static void write_capacity_words(fm_writer *writer, const from_machines_capacity_fact *fact) {
    const char *name = resource_word(fact->resource);
    if (fact->verdict != FROM_MACHINES_CAPACITY_SHORT) {
        fm_writer_text(writer, "Capacity state for ");
        fm_writer_text(writer, name);
        fm_writer_text(writer, " is not known.");
        return;
    }
    fm_writer_text(writer, "Machines will not be enough for ");
    fm_writer_text(writer, name);
    write_days(writer, fact);
}

from_machines_result from_machines_capacity(const from_machines_meta *meta, const from_machines_capacity_fact *fact,
                                            from_machines_out *out) {
    from_machines_result check = fm_check_call(meta, fact, out);
    fm_writer writer;
    if (check != FROM_MACHINES_NONE) return check;
    if (!fact->days_known && fact->in_days != 0) return FROM_MACHINES_REFUSED_FIELD;
    fm_header header = {.project = meta->project, .kind = NOTICE_KIND_CAPACITY_SHORT};
    from_machines_subject_capacity(fact->resource, header.subject);
    if (fact->verdict == FROM_MACHINES_CAPACITY_ENOUGH && known_resource(fact->resource)) {
        return fm_emit_over(meta, header.kind, header.subject, out);
    }
    fm_parts parts = {"Capacity: ", 0, false, resource_word(fact->resource), 0, false};
    check = fm_start_titled(out, &parts, &writer);
    if (check != FROM_MACHINES_NONE) return check;
    write_capacity_words(&writer, fact);
    return fm_finish_raise(meta, &header, &writer, out);
}
