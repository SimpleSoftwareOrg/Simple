#include "lib/rt/evdry/tests/evdry_kit.h"

#include <string.h>

void *evdry_kit_begin(void *context) {
    evdry_kit_twin *twin = context;
    if (twin == NULL || twin->state != EVDRY_KIT_RESTS) return NULL;
    memcpy(twin->trial_bytes, twin->true_bytes, sizeof twin->trial_bytes);
    twin->state = EVDRY_KIT_TRIES;
    return twin->trial_bytes;
}

bool evdry_kit_forget(void *context) {
    evdry_kit_twin *twin = context;
    if (twin == NULL || twin->state == EVDRY_KIT_CLOSED) return false;
    memcpy(twin->trial_bytes, twin->true_bytes, sizeof twin->trial_bytes);
    twin->state = EVDRY_KIT_RESTS;
    return true;
}

unsigned char *evdry_kit_true(evdry_kit_room *room) {
    return room->twin.true_bytes;
}

static evplan_tables make_tables(evplan_kind *kinds, evplan_ref *refs, evplan_instance *instances) {
    return (evplan_tables){.kinds = kinds, .kind_cap = EVDRY_KIT_KINDS_CAP, .refs = refs,
                           .ref_cap = EVDRY_KIT_REFS_CAP, .instances = instances,
                           .instance_cap = EVDRY_KIT_INST_CAP};
}

static const evdry_twin_ops kit_twin_ops = {.begin = evdry_kit_begin, .forget = evdry_kit_forget};

static evdry_config make_config(evdry_kit_room *room, const evdry_kit_opts *opts) {
    evdry_twin twin = {.true_base = room->twin.true_bytes,
                       .view_bytes = EVDRY_KIT_VIEW_BYTES,
                       .ops = &kit_twin_ops, .context = &room->twin};
    return (evdry_config){
        .system = opts->system,
        .system_index = opts->system_index,
        .twin = twin,
        .table_mem = room->table,
        .table_bytes = sizeof room->table,
        .true_tables = make_tables(room->true_kinds, room->true_refs, room->true_instances),
        .trial_tables = make_tables(room->trial_kinds, room->trial_refs, room->trial_instances),
        .scratch = room->scratch,
        .scratch_bytes = sizeof room->scratch,
        .check_states = opts->check_states,
    };
}

evdry_rc evdry_kit_open_copy(evdry_kit_room *room, const evdry_kit_opts *opts, evdry_report *report) {
    evdry_config config;
    memset(&room->twin, 0, sizeof room->twin);
    room->twin.state = EVDRY_KIT_RESTS;
    config = make_config(room, opts);
    return evdry_open(&room->dry, &config, report);
}

uint32_t evdry_kit_seal_event(unsigned char *out, uint32_t cap, const evdry_kit_event *spec) {
    rawfile_event event = {.system = spec->system, .origin = spec->origin, .head = spec->head};
    uint32_t payload_at = spec->origin == NULL ? RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES
                                               : RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES;
    uint32_t size = rawfile_put_event(out, cap, &event);
    if (size == 0) return 0;
    if (spec->head.len > 0) memcpy(out + payload_at, spec->payload, spec->head.len);
    return rawfile_seal(out, size) ? size : 0;
}

bool evdry_kit_parse(const unsigned char *bytes, uint32_t len, rawfile_record *record) {
    return rawfile_parse(bytes, len, 0, record);
}

void evdry_kit_close(evdry_kit_room *room) {
    evdry_close(&room->dry);
    memset(&room->twin, 0, sizeof room->twin);
}
