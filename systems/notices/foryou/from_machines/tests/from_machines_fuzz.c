#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/notices/foryou/from_machines/tests/from_machines_kit.h"

enum { FUZZ_PICKS = 7 };

typedef struct fuzz_packet {
    uint64_t source;
    uint32_t person;
    uint32_t project;
    uint32_t place;
    uint32_t holds_up;
    int64_t since_us;
    uint64_t run_id;
    uint64_t request_seq;
    uint64_t count;
    int64_t at_us;
    int64_t begin_us;
    uint32_t machine;
    uint32_t list;
    uint32_t copies;
    uint32_t in_days;
    uint32_t path_len;
    uint8_t source_system;
    uint8_t root;
    uint8_t verdict;
    uint8_t work_state;
    uint8_t resource;
    uint8_t flags;
    uint8_t selector;
    uint8_t state;
    uint8_t why;
    uint16_t deaths;
    uint16_t system;
    uint8_t kind;
    char path[FROM_MACHINES_PATH_MOST + 4];
} fuzz_packet;

static fuzz_packet packet;
static uint8_t out_bytes[FROM_MACHINES_RAISE_MAX];
static from_machines_view view;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_output(from_machines_result result, const from_machines_out *out) {
    if (result == FROM_MACHINES_RAISE) {
        require(from_machines_kit_read_raise(out, &view));
        require(view.raise.proposal == 0 && view.raise.can_undo == 0);
        return;
    }
    if (result == FROM_MACHINES_OVER) {
        require(from_machines_kit_read_over(out, &view));
        return;
    }
    require(out->length == 0);
}

static from_machines_result dispatch_first(const from_machines_meta *meta, from_machines_out *out) {
    uint8_t pick = packet.selector % FUZZ_PICKS;
    if (pick == 0) {
        from_machines_disk_fact disk = {.full_s = packet.count, .path = packet.path,
                                        .path_len = packet.path_len % (sizeof packet.path + 1),
                                        .machine = packet.machine, .root = packet.root, .verdict = packet.verdict,
                                        .gone = (packet.flags & 8u) != 0};
        return from_machines_disk(meta, &disk, out);
    }
    if (pick == 1) {
        from_machines_node_fact node = {.event = {.node = (uint16_t)(packet.machine & 0xFFFFu), .health = packet.state},
                                        .work_state = packet.work_state};
        return from_machines_node_changed(meta, &node, out);
    }
    if (pick == 2) {
        from_machines_proc_fact proc = {.event = {.run_id = packet.run_id, .request_seq = packet.request_seq, .reason = packet.why},
                                        .count = packet.count, .at_us = packet.at_us, .begin_us = packet.begin_us, .machine = packet.machine,
                                        .machine_away = (packet.flags & 2u) != 0};
        return from_machines_proc_unknown(meta, &proc, out);
    }
    from_machines_copies_fact copies = {.list = packet.list, .copies = packet.copies};
    return from_machines_copies(meta, &copies, out);
}

static from_machines_result dispatch_second(const from_machines_meta *meta, from_machines_out *out) {
    uint8_t pick = packet.selector % FUZZ_PICKS;
    if (pick == 4) {
        from_machines_capacity_fact cap = {.in_days = packet.in_days, .resource = packet.resource,
                                           .verdict = packet.verdict, .days_known = (packet.flags & 4u) != 0};
        return from_machines_capacity(meta, &cap, out);
    }
    if (pick == 5) {
        resilience_event_aside aside = {.seq = packet.run_id, .cluster = packet.place, .list = packet.list,
                                        .deaths = packet.deaths, .system = packet.system, .state = packet.state};
        return from_machines_event_aside(meta, &aside, out);
    }
    resilience_act_unknown act = {.seq = packet.run_id, .sent_us = packet.at_us, .list = packet.list,
                                  .system = packet.system, .kind = packet.kind, .why = packet.why,
                                  .machine = (uint8_t)(packet.machine & 0xFFu), .project = packet.project};
    return from_machines_act_unknown(meta, &act, out);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&packet, 0, sizeof packet);
    memcpy(&packet, data, size < sizeof packet ? size : sizeof packet);
    from_machines_meta meta = {.source = packet.source, .person = packet.person, .project = packet.project,
                               .place = packet.place, .holds_up = packet.holds_up, .since_us = packet.since_us,
                               .source_system = packet.source_system, .holds_up_known = (packet.flags & 1u) != 0};
    from_machines_out out = {.bytes = out_bytes, .capacity = sizeof out_bytes, .length = 0};
    from_machines_result result = (packet.selector % FUZZ_PICKS) < 4 ? dispatch_first(&meta, &out) : dispatch_second(&meta, &out);
    check_output(result, &out);
    return 0;
}
