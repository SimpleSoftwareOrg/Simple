#include <stdlib.h>

#include "lib/drv/boxout/tests/boxkit.h"

enum { FUZZ_STEPS = 24, FUZZ_WORD = 3, FUZZ_ACTIONS = 8, FUZZ_LIMIT_UNIT = 4000, FUZZ_TINY = 16, FUZZ_LONG = 5 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void fuzz_add(boxkit *kit, boxout_stream stream, size_t count, uint64_t now_ms) {
    size_t room = boxout_room(&kit->out, stream);
    boxout_took took = boxkit_add(stream, count, now_ms);
    require(took.taken <= count && (count > room || took.taken == count));
    require(took.taken == count || took.code == BOXOUT_FAILED);
    require((took.code == BOXOUT_LIMIT) == (count > 0 && took.taken == count && boxout_dropped(&kit->out, stream) > 0));
    require(kit->kept[stream] <= kit->out.config.limits[stream]);
}

static void fuzz_fault(uint32_t action, uint32_t amount) {
    static const simfs_fault_kind_t kinds[] = {SIMFS_FAULT_NO_SPACE, SIMFS_FAULT_FSYNC_IO, SIMFS_FAULT_TORN_APPEND, SIMFS_FAULT_CRASH, SIMFS_FAULT_NONE};
    simfs_fault_kind_t kind = kinds[action % (sizeof kinds / sizeof kinds[0])];
    bool counted = kind == SIMFS_FAULT_FSYNC_IO || kind == SIMFS_FAULT_CRASH;
    require(boxkit_fault(kind, counted ? 1u + amount % FUZZ_TINY : amount));
}

static void fuzz_step(boxkit *kit, const uint8_t *word, uint64_t *now_ms) {
    uint32_t amount = word[1] + 256u * word[2];
    boxout_stream stream = (word[0] & 128u) == 0 ? BOXOUT_OUTPUT : BOXOUT_ERRORS;
    uint8_t digest[SHA256_BYTES];
    uint32_t action = word[0] % FUZZ_ACTIONS;
    *now_ms += amount % BOXKIT_WAIT_MS;
    if (action < 4) {
        fuzz_add(kit, stream, action == 0 ? amount * FUZZ_LONG : amount, *now_ms);
    } else if (action < 6) {
        fuzz_fault(word[0] / FUZZ_ACTIONS, amount);
    } else if (boxout_flush(&kit->out, *now_ms, action == 6) == BOXOUT_OK && action == 6) {
        require(!boxout_waits(&kit->out));
    }
    require(boxout_digest(&kit->out, digest) != boxout_waits(&kit->out));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    boxkit *kit = boxkit_disk();
    uint64_t now_ms = 1;
    if (size < 2) {
        return 0;
    }
    require(kit != NULL && boxkit_begin((uint64_t)data[0] * FUZZ_LIMIT_UNIT, data[1]));
    for (size_t place = 2; place + FUZZ_WORD <= size && place < (size_t)FUZZ_STEPS * FUZZ_WORD; place += FUZZ_WORD) {
        fuzz_step(kit, data + place, &now_ms);
    }
    require(boxkit_fault(SIMFS_FAULT_NONE, 0));
    require(boxout_flush(&kit->out, now_ms, true) == BOXOUT_OK);
    require(boxkit_holds(BOXOUT_OUTPUT, kit->kept[BOXOUT_OUTPUT]) && boxkit_holds(BOXOUT_ERRORS, kit->kept[BOXOUT_ERRORS]));
    return 0;
}
