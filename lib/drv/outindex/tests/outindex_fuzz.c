#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/outindex/tests/outindex_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 4, OPS_MOST = 64, OP_KINDS = 12, KEYS = 12, VERSIONS = 3, STEPS = 8, HOUR = 496000, FORGED_ROWS = 24, FILE_KINDS = 4, STORY_MOST = 256 };

typedef struct model_key {
    bool known;
    uint32_t version;
    uint32_t hour;
} model_key;

static model_key model[KEYS];
static model_key found_now[KEYS];
static uint64_t slot_visits[OUTINDEX_SLOTS];
static uint64_t pins_of[OUTKIT_PROCESSES][KEYS];
static uint8_t forged[OUTKIT_ROW_BYTES * (OUTINDEX_FIXED_ROWS + FORGED_ROWS)];
static uint8_t story_file[OUTKIT_ROW_BYTES * STORY_MOST];
static bool broken;

static void require(bool holds) {
    if (!holds) abort();
}

static outindex_digest key_of(uint32_t number) {
    static const uint64_t words[] = {0u, 1018231460777725123u};
    outindex_digest key = outkit_digest(number);
    memcpy(key.bytes, &words[number % 2u], sizeof words[0]);
    return key;
}

static outindex_result result_of(uint32_t number, uint32_t version) {
    return (outindex_result){.key = key_of(number),
                             .digest = outkit_digest((uint64_t)number * VERSIONS + version + 1000u),
                             .workspace = version,
                             .edit = number,
                             .hour = HOUR + version};
}

static size_t process_of(uint8_t code) {
    const size_t process = code % OUTKIT_PROCESSES;
    if (!outkit_index(process)->ready) (void)outkit_open(process);
    return process;
}

static void heal(void) {
    uint64_t room = 0;
    if (simfs_free_bytes(outkit_disk(), &room) == PORTS_KFS_OK) return;
    require(simfs_revive(outkit_disk()));
    for (size_t process = 0; process < OUTKIT_PROCESSES; process++) outkit_die(process);
    memset(pins_of, 0, sizeof pins_of);
}

static model_key look_up(size_t process, uint32_t number) {
    const outindex_digest key = key_of(number);
    outindex_result found;
    if (!outindex_find(outkit_index(process), &key, &found)) return (model_key){0};
    for (uint32_t version = 0; version < VERSIONS; version++) {
        const outindex_result wanted = result_of(number, version);
        if (memcmp(&found.digest, &wanted.digest, sizeof found.digest) != 0) continue;
        require(found.workspace == wanted.workspace && found.edit == wanted.edit && found.hour >= wanted.hour);
        return (model_key){true, version, found.hour};
    }
    require(false);
    return (model_key){0};
}

static void compare(size_t process) {
    outindex *index = outkit_index(process);
    uint32_t count = 0;
    if (!index->ready || outindex_hold(index) != OUTINDEX_OK) return;
    for (uint32_t number = 0; number < KEYS; number++) {
        found_now[number] = look_up(process, number);
        count += found_now[number].known ? 1u : 0u;
    }
    require(count == outindex_count(index));
    for (uint32_t number = 0; number < KEYS && !broken; number++) {
        require(found_now[number].known == model[number].known && found_now[number].version == model[number].version);
        require(found_now[number].hour == model[number].hour);
    }
    memcpy(model, found_now, sizeof model);
    broken = false;
    outindex_release(index);
}

static void remember(uint32_t number, uint32_t version) {
    model_key *known = &model[number];
    const uint32_t before = known->known ? known->hour : 0u;
    *known = (model_key){true, version, before > HOUR + version ? before : HOUR + version};
}

static void op_add(const uint8_t *code) {
    const size_t process = process_of(code[1]);
    const uint32_t number = code[2] % KEYS;
    const outindex_result result = result_of(number, code[3] % VERSIONS);
    if (outindex_add(outkit_index(process), &result, 1) != OUTINDEX_OK) broken = true;
    remember(number, code[3] % VERSIONS);
}

static void op_add_twice(const uint8_t *code) {
    const size_t process = process_of(code[1]);
    const uint32_t number = code[2] % KEYS;
    const uint32_t first = code[3] % VERSIONS;
    const uint32_t second = code[3] / VERSIONS % VERSIONS;
    const outindex_result pair[] = {result_of(number, first), result_of(number, second)};
    if (outindex_add(outkit_index(process), pair, 2) != OUTINDEX_OK) broken = true;
    remember(number, first);
    remember(number, second);
}

static void op_use(const uint8_t *code) {
    const size_t process = process_of(code[1]);
    const uint32_t number = code[2] % KEYS;
    const uint32_t hour = HOUR + code[3];
    const outindex_digest key = key_of(number);
    if (outindex_use(outkit_index(process), &key, 1, hour) != OUTINDEX_OK) broken = true;
    if (model[number].known && model[number].hour < hour) model[number].hour = hour;
}

static void op_drop(const uint8_t *code) {
    const size_t process = process_of(code[1]);
    const outindex_digest keys[] = {key_of(code[2] % KEYS), key_of(code[3] % KEYS)};
    if (outindex_drop(outkit_index(process), keys, 2) != OUTINDEX_OK) broken = true;
    model[code[2] % KEYS] = (model_key){0};
    model[code[3] % KEYS] = (model_key){0};
}

static void op_slot(const uint8_t *code) {
    outindex *index = outkit_index(process_of(code[1]));
    const uint32_t number = code[2] % OUTINDEX_SLOTS;
    outindex_slot slot;
    const outindex_rc said = outindex_slot_take(index, number, &slot);
    if (said != OUTINDEX_OK) {
        (void)outindex_slot_leave(index);
        return;
    }
    require(slot.used_s <= slot_visits[number]);
    slot_visits[number]++;
    slot.used_s = slot_visits[number];
    if (outindex_slot_write(index, &slot) != OUTINDEX_OK) broken = true;
    if (code[3] % 2u == 0u) (void)outindex_slot_leave(index);
}

static void op_pin(const uint8_t *code) {
    const size_t process = process_of(code[1]);
    const uint32_t number = code[2] % KEYS;
    const outindex_digest key = key_of(number);
    if (outindex_pin(outkit_index(process), &key, 1) == OUTINDEX_OK) pins_of[process][number]++;
}

static void op_unpin(const uint8_t *code) {
    const size_t process = process_of(code[1]);
    const uint32_t number = code[2] % KEYS;
    const outindex_digest key = key_of(number);
    if (outindex_unpin(outkit_index(process), &key, 1) == OUTINDEX_OK && pins_of[process][number] > 0u) pins_of[process][number]--;
}

static uint64_t pins_seen(outindex *index, const outindex_digest *key) {
    outindex_pinned pinned;
    uint64_t seen = 0;
    for (uint32_t place = 0; place < OUTINDEX_PLACES; place++) {
        if (outindex_pins(index, place, &pinned) != OUTINDEX_OK) return UINT64_MAX;
        for (size_t row = 0; row < pinned.count; row++) seen += memcmp(&pinned.digests[row], key, sizeof *key) == 0 ? 1u : 0u;
    }
    return seen;
}

static void op_look(const uint8_t *code) {
    outindex *index = outkit_index(process_of(code[1]));
    const uint32_t number = code[2] % KEYS;
    const outindex_digest key = key_of(number);
    uint64_t wanted = 0;
    if (outindex_hold(index) != OUTINDEX_OK) return;
    for (size_t process = 0; process < OUTKIT_PROCESSES; process++) wanted += pins_of[process][number];
    require(pins_seen(index, &key) >= wanted);
    outindex_release(index);
}

static void op_die(const uint8_t *code) {
    const size_t process = code[1] % OUTKIT_PROCESSES;
    outkit_die(process);
    memset(pins_of[process], 0, sizeof pins_of[process]);
}

static void op_fault(const uint8_t *code) {
    static const simfs_fault_kind_t kinds[] = {SIMFS_FAULT_FSYNC_IO, SIMFS_FAULT_RENAME_IO, SIMFS_FAULT_TORN_APPEND, SIMFS_FAULT_DIE};
    (void)outkit_fault(kinds[code[1] % 4u], code[2] % STEPS + 1u);
}

static void op_cut(const uint8_t *code) {
    const ports_kfs_t files = simfs_port(outkit_disk());
    const size_t bytes = outkit_size("index");
    const size_t less = (size_t)code[1] + 1u;
    if (bytes <= less) return;
    (void)files.ops->truncate(files.ctx, core_str_from_cstr("index"), bytes - less);
    broken = true;
    for (size_t process = 0; process < OUTKIT_PROCESSES; process++) outkit_die(process);
    memset(pins_of, 0, sizeof pins_of);
}

static void op_damage(const uint8_t *code) {
    const size_t process = code[1] % OUTKIT_PROCESSES;
    const size_t bytes = outkit_read("index", story_file, sizeof story_file);
    if (bytes == 0u) return;
    story_file[(code[2] * 256u + code[3]) % bytes] ^= 1u;
    require(outkit_fault(SIMFS_FAULT_NONE, 0) && outkit_write("index", story_file, bytes));
    op_die(code);
    require(outkit_open(process) == OUTINDEX_OK);
    broken = true;
}

typedef void (*fuzz_op)(const uint8_t *code);

static const fuzz_op ops[OP_KINDS] = {op_add, op_use, op_drop, op_slot, op_pin, op_unpin, op_look, op_die, op_fault, op_cut, op_damage, op_add_twice};

static void any_story(const uint8_t *data, size_t size) {
    for (size_t offset = 0; offset + OP_BYTES <= size && offset < (size_t)OPS_MOST * OP_BYTES; offset += OP_BYTES) {
        ops[data[offset] % OP_KINDS](data + offset);
        heal();
        compare(data[offset + 1u] % OUTKIT_PROCESSES);
        heal();
    }
}

static size_t forge(const uint8_t *data, size_t size) {
    const outindex_row head = outkit_head(data[0] / FILE_KINDS);
    size_t bytes = sizeof head;
    memcpy(forged, &head, sizeof head);
    for (size_t offset = 1; offset + 6u <= size && bytes + sizeof head <= sizeof forged; offset += 6u) {
        outindex_row row = {.kind = data[offset] % 7u, .number = data[offset + 1u] % 20u, .first = data[offset + 2u], .second = data[offset + 3u]};
        row.name = key_of(data[offset + 4u] % KEYS);
        row.digest = key_of(data[offset + 5u] % KEYS);
        outkit_seal(&row);
        memcpy(forged + bytes, &row, sizeof row);
        bytes += sizeof row;
    }
    return bytes;
}

static void open_and_use(const char *name, const uint8_t *bytes, size_t count) {
    require(outkit_write(name, bytes, count) && outkit_open(0) == OUTINDEX_OK);
    require(outkit_size("index") % OUTKIT_ROW_BYTES == 0u && outindex_count(outkit_index(0)) <= FORGED_ROWS);
    require(outkit_add(0, 90) == OUTINDEX_OK && outkit_finds(0, 90));
    require(outkit_open(1) == OUTINDEX_OK && outkit_finds(1, 90));
    require(outindex_count(outkit_index(0)) == outindex_count(outkit_index(1)));
}

static void any_file(const uint8_t *data, size_t size) {
    outindex_pinned pinned;
    if (data[0] % FILE_KINDS == 1u) open_and_use("index", data, size < sizeof forged ? size : sizeof forged);
    if (data[0] % FILE_KINDS == 2u) open_and_use("index", forged, forge(data, size));
    if (data[0] % FILE_KINDS != 3u) return;
    open_and_use("pins-07", data, size);
    require(outkit_occupy(0, "pins-07.lock") && outindex_hold(outkit_index(0)) == OUTINDEX_OK);
    require(outindex_pins(outkit_index(0), 7, &pinned) != OUTINDEX_OK || pinned.count <= OUTINDEX_PINS);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2u) return 0;
    outkit_reset();
    memset(model, 0, sizeof model);
    memset(slot_visits, 0, sizeof slot_visits);
    memset(pins_of, 0, sizeof pins_of);
    broken = false;
    if (data[0] % FILE_KINDS == 0u) any_story(data + 1, size - 1u);
    any_file(data, size);
    return 0;
}
