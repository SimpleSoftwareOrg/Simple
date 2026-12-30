#include "lib/drv/boxout/tests/boxkit.h"

#include <string.h>

enum { BOXKIT_STORAGE_BYTES = BOXKIT_DISK_BYTES + 65536, BOXKIT_MIX = 40503, BOXKIT_ERRORS_MARK = 0x5a };

static boxkit kit;
static _Alignas(16) unsigned char kit_storage[BOXKIT_STORAGE_BYTES];
static char kit_offer[BOXKIT_DISK_BYTES];
static char kit_read[BOXKIT_DISK_BYTES];

boxkit *boxkit_disk(void) {
    size_t bytes = simfs_storage_bytes(BOXKIT_FILES, BOXKIT_DISK_BYTES);
    memset(&kit, 0, sizeof kit);
    return bytes <= sizeof kit_storage && simfs_init(&kit.disk, 
        (simfs_storage){kit_storage, sizeof kit_storage}, BOXKIT_FILES, BOXKIT_DISK_BYTES) ? &kit : NULL;
}

boxkit *boxkit_disk_now(void) {
    return &kit;
}

core_str_t boxkit_name(boxout_stream stream) {
    return core_str_from_cstr(stream == BOXOUT_OUTPUT ? "job.out" : "job.err");
}

bool boxkit_begin(uint64_t output_limit, uint64_t errors_limit) {
    boxout_config config = {simfs_port(&kit.disk),
                            {boxkit_name(BOXOUT_OUTPUT), boxkit_name(BOXOUT_ERRORS)},
                            {output_limit, errors_limit},
                            BOXKIT_WAIT_MS};
    return boxout_init(&kit.out, &config);
}

core_str_t boxkit_bytes(boxout_stream stream, uint64_t offset, size_t count) {
    for (size_t place = 0; place < count; place++) {
        uint64_t mixed = ((offset + place) * BOXKIT_MIX) >> 8;
        kit_offer[place] = (mixed ^ (stream == BOXOUT_ERRORS ? BOXKIT_ERRORS_MARK : 0u)) & INT8_MAX;
    }
    return (core_str_t){kit_offer, count};
}

boxout_took boxkit_add(boxout_stream stream, size_t count, uint64_t now_ms) {
    uint64_t dropped = boxout_dropped(&kit.out, stream);
    boxout_took took = boxout_add(&kit.out, stream, boxkit_bytes(stream, kit.kept[stream], count), now_ms);
    kit.kept[stream] += took.taken - (boxout_dropped(&kit.out, stream) - dropped);
    return took;
}

uint64_t boxkit_on_disk(boxout_stream stream) {
    size_t count = 0;
    simfs_read whole = {kit_read, sizeof kit_read, &count};
    return simfs_read_all(&kit.disk, boxkit_name(stream), &whole) == PORTS_KFS_OK ? count : 0;
}

bool boxkit_holds(boxout_stream stream, uint64_t count) {
    return boxkit_on_disk(stream) == count && memcmp(kit_read, boxkit_bytes(stream, 0, (size_t)count).ptr, (size_t)count) == 0;
}

bool boxkit_fault(simfs_fault_kind_t kind, uint64_t amount) {
    simfs_fault_t fault = {kind, amount};
    return simfs_fault(&kit.disk, &fault);
}
