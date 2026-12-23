#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/disk_rules/disk_rules.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_HEAD_BYTES = 40u, FUZZ_NAME_MAX = 40u };

static disk_run fuzz_run;
static disk_facts fuzz_facts;
static char fuzz_name[FUZZ_NAME_MAX];

static uint64_t disk_fuzz_u64(const uint8_t *src) {
    uint64_t value = 0u;
    (void)memcpy(&value, src, sizeof value);
    return value;
}

static uint32_t disk_fuzz_u32(const uint8_t *src) {
    uint32_t value = 0u;
    (void)memcpy(&value, src, sizeof value);
    return value;
}

static void disk_fuzz_fill_facts(const uint8_t *head, const uint8_t *body, size_t rest) {
    size_t name_len = head[34u] % (FUZZ_NAME_MAX + 1u);
    if (name_len > rest) {
        name_len = rest;
    }
    if (name_len > 0u) {
        (void)memcpy(fuzz_name, body, name_len);
    }
    fuzz_facts.bytes = disk_fuzz_u64(head);
    fuzz_facts.rebuild_bytes = disk_fuzz_u64(head + 8u);
    fuzz_facts.newest_us = (int64_t)disk_fuzz_u64(head + 16u);
    fuzz_facts.now_us = (int64_t)disk_fuzz_u64(head + 24u);
    fuzz_facts.place = head[32u];
    fuzz_facts.whole = (head[33u] & 1u) != 0u;
    fuzz_facts.changed = (head[33u] & 2u) != 0u;
    fuzz_facts.mirror_whole = (head[33u] & 4u) != 0u;
    fuzz_facts.run_preparing = (head[33u] & 8u) != 0u;
    fuzz_facts.name = (core_str_t){.ptr = fuzz_name, .len = name_len};
}

static void disk_fuzz_fill_run(const uint8_t *head) {
    fuzz_run.run_id = (head[33u] & 16u) != 0u ? disk_rules_run(&fuzz_facts) : disk_fuzz_u64(head + 8u);
    fuzz_run.asked_us = (int64_t)disk_fuzz_u64(head + 24u);
    fuzz_run.pull = disk_fuzz_u32(head + 36u);
    fuzz_run.pull_state = head[36u] % 5u;
    fuzz_run.stage = head[37u] % 8u;
}

static void disk_fuzz_fill_input(const uint8_t *data, size_t size, uint8_t *reason_out) {
    static uint8_t head[FUZZ_HEAD_BYTES];
    size_t head_len = size < FUZZ_HEAD_BYTES ? size : FUZZ_HEAD_BYTES;
    size_t rest = size - head_len;
    (void)memset(head, 0, sizeof head);
    (void)memset(&fuzz_facts, 0, sizeof fuzz_facts);
    if (head_len > 0u) {
        (void)memcpy(head, data, head_len);
    }
    disk_fuzz_fill_facts(head, data + head_len, rest);
    disk_fuzz_fill_run(head);
    *reason_out = head[35u];
}

static bool disk_fuzz_garbage_place(uint8_t place) {
    if (place == DISK_PLACE_RUNS || place == DISK_PLACE_CACHES) {
        return true;
    }
    return place == DISK_PLACE_WORK;
}

static bool disk_fuzz_rebuild_place(uint8_t place) {
    return place == DISK_PLACE_WORK || place == DISK_PLACE_OTHER;
}

static void disk_fuzz_garbage_guard(void) {
    if (!fuzz_facts.whole || fuzz_facts.changed || !disk_fuzz_garbage_place(fuzz_facts.place)) {
        abort();
    }
}

static void disk_fuzz_check_verdict(disk_verdict got) {
    if (got.label > DISK_LABEL_KEEP) {
        abort();
    }
    if (got.label == DISK_LABEL_GARBAGE) {
        disk_fuzz_garbage_guard();
    }
    if (got.label == DISK_LABEL_REBUILD) {
        if (!disk_fuzz_rebuild_place(fuzz_facts.place) || fuzz_facts.bytes == 0u || !fuzz_facts.whole) {
            abort();
        }
    }
    if (got.label == DISK_LABEL_KEEP && fuzz_facts.place == DISK_PLACE_OTHER) {
        abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t reason = 0u;
    disk_verdict got;
    core_str_t words;
    disk_fuzz_fill_input(data, size, &reason);
    got = disk_rules_judge(&fuzz_facts, &fuzz_run);
    disk_fuzz_check_verdict(got);
    words = disk_rules_words(got.reason);
    if (words.len == 0u || words.len > 60u) {
        abort();
    }
    words = disk_rules_words(reason);
    if (words.len == 0u || words.len > 60u) {
        abort();
    }
    return 0;
}
