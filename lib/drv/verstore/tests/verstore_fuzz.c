#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/verstore/tests/verstore_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 4, OPS_MOST = 48, OP_KINDS = 8, STEP_MOST = 8, FILE_FROM = 2 };

static verbench bench;
static bool has_run;
static bool spoiled;

static void require(bool holds) {
    if (!holds) abort();
}

static size_t program_of(uint8_t code) {
    return code % VERBENCH_PROGRAMS;
}

static bool is_dead(void) {
    uint64_t room = 0;
    return simfs_free_bytes(&bench.disk, &room) != PORTS_KFS_OK;
}

static void op_put(const uint8_t *code) {
    (void)verbench_put(&bench, program_of(code[1]));
}

static void op_change(const uint8_t *code) {
    const size_t current = program_of(code[1]);
    if (verbench_change(&bench, current, code[2] % (VERBENCH_PROGRAMS + 1u)) != VERSTORE_OK) return;
    require(is_dead() || verbench_starts(&bench, current));
    has_run = true;
}

static void op_refuse(const uint8_t *code) {
    const verstore_note note = {.time_ms = code[2], .who = code[3], .reason = {(const char *)code, OP_BYTES}, .act = code[1] % 7u};
    (void)verstore_refuse(&bench.store, &note);
}

static void op_remove(const uint8_t *code) {
    const size_t which = program_of(code[1]);
    const bool named = verbench_row(&bench, which).role != VERSTORE_LOOSE;
    const verstore_rc said = verstore_remove(&bench.store, bench.digests[which]);
    require(!named || said != VERSTORE_OK);
}

static void op_fault(const uint8_t *code) {
    static const simfs_fault_kind_t kinds[] = {SIMFS_FAULT_FSYNC_IO, SIMFS_FAULT_RENAME_IO, SIMFS_FAULT_TORN_APPEND, SIMFS_FAULT_DIE};
    (void)verbench_fault(&bench, kinds[code[1] % 4u], code[2] % STEP_MOST + 1u);
}

static void op_spoil(const uint8_t *code) {
    (void)verbench_spoil(&bench, program_of(code[1]));
    spoiled = true;
}

static void op_again(const uint8_t *code) {
    (void)code;
    (void)verbench_again(&bench);
}

static void op_look(const uint8_t *code) {
    (void)verstore_look(&bench.store, bench.digests[program_of(code[1])]);
}

typedef void (*fuzz_op)(const uint8_t *code);

static const fuzz_op ops[OP_KINDS] = {op_put, op_change, op_refuse, op_remove, op_fault, op_spoil, op_again, op_look};

static void recover(void) {
    if (!is_dead() && bench.store.ready) return;
    require(simfs_revive(&bench.disk) && verbench_again(&bench));
}

static void check(void) {
    const size_t current = verbench_current(&bench);
    require(!has_run || current != VERBENCH_NONE);
    if (current != VERBENCH_NONE && !spoiled) require(verbench_starts(&bench, current));
    if (verstore_line_waits(&bench.store)) return;
    require(verbench_lines(&bench, " change done 7 ") == bench.store.book.number);
}

static void any_loss(core_str_t bytes) {
    verstore_rc wanted;
    require(verbench_open(&bench) && verbench_write(&bench, "journal", bytes));
    require(verbench_again(&bench) ? bench.store.noted == 0u : !bench.store.ready);
    require(verbench_open(&bench) && verbench_forge(&bench, bytes));
    if (!verbench_again(&bench)) return;
    require(verstore_text(&bench.store).len <= bytes.len && verbench_put(&bench, 0) == VERSTORE_OK);
    wanted = bench.store.book.number > 1u ? VERSTORE_DAMAGED_JOURNAL : VERSTORE_OK;
    require(verbench_change(&bench, 0, 1) == wanted);
}

static void any_file(const uint8_t *data, size_t size) {
    const core_str_t bytes = {(const char *)data, size};
    if (size > VERSTORE_FILE_BYTES - 2u * SHA256_BYTES - 1u) return;
    require(verbench_open(&bench) && verbench_put(&bench, 0) == VERSTORE_OK && verbench_change(&bench, 0, 1) == VERSTORE_OK);
    require(verbench_write(&bench, "journal", bytes));
    require(verbench_again(&bench) ? verbench_starts(&bench, 0) : !bench.store.ready);
    (void)verbench_change(&bench, 0, 2);
    any_loss(bytes);
}

static void any_story(const uint8_t *data, size_t size) {
    has_run = false;
    spoiled = false;
    require(verbench_open(&bench));
    for (size_t offset = 0; offset + OP_BYTES <= size && offset < OPS_MOST * OP_BYTES; offset += OP_BYTES) {
        ops[data[offset] % OP_KINDS](data + offset);
        recover();
        check();
    }
    require(verbench_fault(&bench, SIMFS_FAULT_NONE, 0) && verbench_again(&bench));
    check();
    require(!verstore_line_waits(&bench.store));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > 0u && data[0] % FILE_FROM == 1u) any_file(data + 1, size - 1u);
    if (size > 0u && data[0] % FILE_FROM == 0u) any_story(data + 1, size - 1u);
    return 0;
}
