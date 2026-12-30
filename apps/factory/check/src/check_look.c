#include <string.h>

#include "apps/factory/check/check.h"

typedef struct look_run {
    check_work *work;
    check_report *report;
} look_run;

static uint32_t width_of(ev_scalar scalar) {
    if (scalar == EV_U64 || scalar == EV_I64) return sizeof(uint64_t);
    if (scalar == EV_U32 || scalar == EV_I32) return sizeof(uint32_t);
    return scalar == EV_U16 || scalar == EV_I16 ? sizeof(uint16_t) : 1u;
}

static const char *field_at(const ev_field *fields, uint16_t count, uint32_t byte) {
    for (uint16_t index = 0; index < count; index++) {
        const uint32_t bytes = width_of(fields[index].scalar) * fields[index].count;
        if (byte >= fields[index].offset && byte - fields[index].offset < bytes) return fields[index].name;
    }
    return "a byte outside of its fields";
}

static const char *payload_field(const ev_entry *entry, uint32_t byte) {
    if (byte < entry->fixed_bytes) return field_at(entry->fields, entry->field_count, byte);
    if (entry->tail != EV_TAIL_RECORDS || entry->tail_record_bytes == 0) return "its text";
    return field_at(entry->tail_fields, entry->tail_field_count, (byte - entry->fixed_bytes) % entry->tail_record_bytes);
}

static const char *head_field(uint32_t byte) {
    if (byte < offsetof(ev_head, kind)) return "its length";
    if (byte < offsetof(ev_head, seq)) return "its kind";
    if (byte < offsetof(ev_head, cause)) return "its number";
    return byte < offsetof(ev_head, time_us) ? "its cause" : "its time";
}

static const char *field_of(const ev_entry *entry, const rawfile_record *record, uint32_t byte) {
    const uint32_t head_at = record->type == RAWFILE_RECEIVED ? RAWFILE_RECEIVED_HEAD_AT : RAWFILE_EVENT_HEAD_AT;
    if (byte < head_at) return "this version writes a record of another length here, one more, or none";
    if (byte < head_at + EV_HEAD_BYTES) return head_field(byte - head_at);
    return payload_field(entry, byte - head_at - EV_HEAD_BYTES);
}

static void note_place(const look_run *run, const rawfile_record *record, const evplan_kind *kind) {
    check_place *place = &run->report->place;
    place->found = true;
    place->unknown_kind = kind == NULL;
    place->system = record->system;
    place->kind = record->head.kind;
    place->seq = record->head.seq;
    place->offset = record->offset;
    place->kind_name = kind == NULL ? "a kind that this version does not know" : kind->entry->name;
    if (kind != NULL) place->field_name = field_of(kind->entry, record, run->report->replay.byte);
}

static uint16_t system_of(const rawfile_record *record) {
    uint16_t system = record->system;
    system--;
    return system;
}

static bool is_place(const evreplay_report *replay, const rawfile_record *record, const evplan_kind *kind) {
    if (kind == NULL) return true;
    if (replay->result == EVREPLAY_SAME || replay->result == EVREPLAY_CATALOG) return false;
    return record->offset == replay->offset;
}

static bool look_at(void *context, const rawfile_record *record) {
    look_run *run = context;
    const evplan *plan = &run->work->replay.plan;
    const evplan_kind *kind;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    kind = evplan_kind_of(plan, system_of(record), record->head.kind);
    if (kind != NULL) run->work->seen[kind - plan->tables.kinds]++;
    if (!is_place(&run->report->replay, record, kind)) return true;
    note_place(run, record, kind);
    return false;
}

static void note_handler(check_report *report, const char *module, const char *kind) {
    if (report->silent_count < CHECK_SILENT) report->silent[report->silent_count] = (check_silent){module, kind};
    report->silent_count++;
}

static void count_kind(const check_work *work, check_report *report, uint16_t system, const evplan_kind *kind) {
    const evplan *plan = &work->replay.plan;
    report->handlers += kind->handler_count;
    if (work->seen[kind - plan->tables.kinds] > 0) return;
    for (uint16_t row = 0; row < kind->handler_count; row++) {
        const evplan_ref *ref = evplan_ref_at(plan, kind->handlers + row);
        const evplan_instance *instance = ref == NULL ? NULL : evplan_instance_at(plan, system, ref->instance);
        note_handler(report, instance == NULL ? "a module" : instance->module->name, kind->entry->name);
    }
}

static void count_system(const check_work *work, check_report *report, uint16_t system) {
    const evplan *plan = &work->replay.plan;
    const evplan_system *layout = &plan->systems[system];
    for (uint32_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        for (uint32_t row = 0; row < layout->scope_entries[scope]; row++) {
            count_kind(work, report, system, &plan->tables.kinds[layout->first_kind[scope] + row]);
        }
    }
}

static bool look_through(look_run *run, const check_input *input) {
    rawfile_opened opened;
    const rawfile_open_args args = {.files = input->files,
                                    .name = core_str_from_cstr("events.raw"),
                                    .guard = &run->work->guard,
                                    .group_max = input->host->group_bytes,
                                    .read_only = true,
                                    .buffer = input->host->memory.bytes,
                                    .buffer_bytes = input->host->group_bytes + RAWFILE_COMMIT_BYTES,
                                    .visit = look_at,
                                    .context = run};
    if (rawfile_open(&run->work->file, &args, &opened) != RAWFILE_OK) return false;
    rawfile_close(&run->work->file);
    return true;
}

bool check_look(check_work *work, const check_input *input, check_report *report) {
    const evplan *plan = &work->replay.plan;
    look_run run = {work, report};
    memset(work->seen, 0, sizeof work->seen);
    if (!plan->built || plan->tables.kind_cap > CHECK_KINDS || !look_through(&run, input)) return false;
    for (uint16_t system = 0; system < plan->system_count; system++) count_system(work, report, system);
    return true;
}
