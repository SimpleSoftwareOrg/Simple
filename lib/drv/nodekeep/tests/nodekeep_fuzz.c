#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/nodekeep/tests/nodekeep_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 4, OPS_MOST = 64, OP_KINDS = 16, KEYS = 6 };

typedef void (*fuzz_op)(const uint8_t *code);

static kit bench;
static bool denied[KEYS + 1];
static uint32_t begun_at_no[KEYS + 1];
static uint32_t refusals;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t key_of(uint8_t code) {
    return code % KEYS + 1u;
}

static bool is_dead(void) {
    return bench.node.failed || bench.place.node_killed || !machinesim_is_up(&bench.place.machine);
}

static void recover(void) {
    if (!is_dead()) return;
    require(bench.place.keeps_disk ? world_revive(&bench.place) : world_reboot(&bench.place));
    bench.place.node_killed = false;
    require(nodekeep_kit_restart(&bench));
}

static void op_order(const uint8_t *code) {
    bench.want.spec_digest[0] = code[2] < 8u ? code[2] : 1u;
    bench.want.demand.memory_bytes = code[3] * 5u;
    (void)kit_order(&bench, (uint8_t)(code[0] / OP_KINDS % 3u + NODEWORK_RUN), key_of(code[1]));
}

static void op_run(const uint8_t *code) {
    bench.want.spec_digest[0] = 1;
    bench.want.demand.memory_bytes = 1;
    (void)kit_order(&bench, NODEWORK_RUN, key_of(code[1]));
}

static void op_pass(const uint8_t *code) {
    (void)kit_pass(&bench, (uint64_t)code[1] * code[2]);
}

static void op_restart(const uint8_t *code) {
    (void)code;
    (void)nodekeep_kit_restart(&bench);
}

static void op_reboot(const uint8_t *code) {
    (void)code;
    (void)kit_reboot(&bench);
}

static void op_kill(const uint8_t *code) {
    bench.place.keeps_disk = (code[2] & 1u) != 0u;
    (void)machinesim_crash_at(&bench.place.machine, code[1] % 24u + 1u);
}

static void op_shape(const uint8_t *code) {
    bench.place.start_ms = code[1] * 8u;
    bench.place.run_ms = code[2] * 8u;
    bench.place.endless = (code[3] & 1u) != 0u;
    bench.place.holds_stops = (code[3] & 2u) != 0u;
    bench.place.refuses_start = (code[3] & 12u) == 12u;
    bench.place.refuses_forget = (code[3] & 48u) == 48u;
    if (!bench.place.holds_stops) world_let_stop(&bench.place);
}

static void op_late(const uint8_t *code) {
    const uint64_t seq = key_of(code[1]);
    if (!world_is_closed(&bench.place, seq) && kit_begun(&bench, seq) == 0u) bench.place.late_seq = seq;
}

static void op_vanish(const uint8_t *code) {
    if (code[1] < 64u) boxsim_crash(&bench.place.boxes);
    (void)kit_head_beat(&bench, code[2], code[3]);
}

static void op_frame(const uint8_t *code) {
    unsigned char frame[NODEFRAME_HEAD_BYTES + sizeof(nodework_want)] = {sizeof frame, 0, 0, 0, NODEFRAME_WANT};
    nodework_want want = bench.want;
    size_t place;
    want.key = (nodework_key){key_of(code[1]), WORLD_CLUSTER, WORLD_EPOCH};
    want.verb = NODEWORK_RUN;
    memcpy(frame + NODEFRAME_HEAD_BYTES, &want, sizeof want);
    place = code[2] % sizeof frame;
    frame[place >= NODEFRAME_HEAD_BYTES && place < NODEFRAME_HEAD_BYTES + sizeof want.key.seq ? 0u : place] = code[3];
    (void)nodekeep_take(&bench.node, frame, sizeof frame);
}

static const fuzz_op ops[OP_KINDS] = {op_order, op_order, op_order, op_order, op_run, op_run, op_run, op_pass,
                                      op_pass, op_pass, op_restart, op_reboot, op_kill, op_shape, op_late, op_vanish};

static void check(void) {
    if (bench.refusals != refusals && bench.refused.reason != NODEWORK_OTHER_WORK && bench.refused.key.seq <= KEYS) {
        denied[bench.refused.key.seq] = true;
        begun_at_no[bench.refused.key.seq] = kit_begun(&bench, bench.refused.key.seq);
    }
    refusals = bench.refusals;
    for (uint64_t seq = 1; seq <= KEYS; seq++) {
        require(kit_begun(&bench, seq) <= 1u);
        require(!denied[seq] || kit_begun(&bench, seq) == begun_at_no[seq]);
    }
    require(bench.bad_frames == 0u && !bench.place.forgot_without_end);
}

static void check_nothing_is_lost(void) {
    (void)simfs_fault(&bench.place.machine.disk, &(simfs_fault_t){SIMFS_FAULT_NONE, 0});
    recover();
    require(nodekeep_kit_restart(&bench) && kit_pass(&bench, 0));
    for (uint64_t seq = 1; seq <= KEYS; seq++) {
        const nodework_seen seen = kit_seen(&bench, seq);
        const world_life *life = &bench.place.lives[seq];
        if (life->begun == 1u && life->forgotten == 0u) require(seen.phase == NODEWORK_RUNNING || seen.phase == NODEWORK_ENDED);
        if (life->over == 1u && life->forgotten == 0u) require(seen.phase == NODEWORK_ENDED);
    }
}

static void check_late_orders(void) {
    op_shape((const uint8_t[OP_BYTES]){0});
    bench.place.late_seq = 0;
    bench.want.spec_digest[0] = 0;
    bench.want.demand.memory_bytes = 0;
    for (uint64_t seq = 1; seq <= KEYS; seq++) {
        const uint32_t begun = kit_begun(&bench, seq);
        require(kit_order(&bench, NODEWORK_FORGET, seq) && kit_order(&bench, NODEWORK_RUN, seq));
        require(kit_pass(&bench, 0) && kit_pass(&bench, 0));
        require(kit_begun(&bench, seq) == begun || (begun == 0u && !denied[seq]));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(denied, 0, sizeof denied);
    memset(begun_at_no, 0, sizeof begun_at_no);
    refusals = 0;
    require(nodekeep_kit_open(&bench));
    for (size_t offset = 0; offset + OP_BYTES <= size && offset < OPS_MOST * OP_BYTES; offset += OP_BYTES) {
        const uint8_t *code = data + offset;
        if (code[0] == UINT8_MAX) op_frame(code);
        if (code[0] != UINT8_MAX) ops[code[0] % OP_KINDS](code);
        recover();
        check();
    }
    check_nothing_is_lost();
    check_late_orders();
    return 0;
}
