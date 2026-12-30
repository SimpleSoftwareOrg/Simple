#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/costbook/tests/costbook_kit.h"

enum { RECORD = 8, KINDS = 24, CLASSES = 3, SPEED_STEP = 100, SHIFT_MASK = 31 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t wide(uint8_t low, uint8_t shift) {
    uint32_t value = (uint32_t)low << (shift & SHIFT_MASK);
    return shift > SHIFT_MASK * 7 ? DEMAND_UNKNOWN - low : value;
}

static void check_safe(uint32_t safe, uint32_t expected, uint32_t stopped_at, costbook_from from) {
    require((from == COSTBOOK_FROM_NOTHING) == (safe == DEMAND_UNKNOWN));
    require(expected == DEMAND_UNKNOWN || safe >= expected);
    if (from == COSTBOOK_FROM_STOP) require(stopped_at != 0 && stopped_at != DEMAND_UNKNOWN);
}

static void ask(const uint8_t *record) {
    costbook_question question = costbook_kit_question(record[0] % KINDS);
    uint32_t stopped_memory = wide(record[2], record[3]);
    uint32_t stopped_space = wide(record[4], record[3]);
    kit_answer answer;
    question.job_class = record[1] % CLASSES;
    question.stopped_at_memory_kib = stopped_memory;
    question.stopped_at_space_kib = stopped_space;
    question.largest_memory_kib = wide(record[5], record[6]);
    question.largest_space_kib = wide(record[7], record[6]);
    answer = costbook_kit_ask(&question);
    check_safe(answer.value.safe_memory_kib, answer.value.memory_kib, stopped_memory, answer.source.of[COSTBOOK_SAFE_MEMORY]);
    check_safe(answer.value.safe_space_kib, answer.value.space_kib, stopped_space, answer.source.of[COSTBOOK_SAFE_SPACE]);
}

static void add(const uint8_t *record) {
    costbook_end end = costbook_kit_end(record[0] % KINDS, kit_nothing());
    uint32_t before = kit_used_rows();
    bool pushed_out;
    end.job_class = record[1] % CLASSES;
    end.speed_milli = (uint32_t)record[2] * SPEED_STEP;
    end.stop = record[3] % KINDS == 0 ? COSTBOOK_STOPPED_FOR_MEMORY : COSTBOOK_NOT_STOPPED;
    end.used.run_ms = wide(record[4], record[5]);
    end.used.memory_kib = wide(record[6], record[7]);
    end.used.space_kib = wide(record[7], record[6]);
    pushed_out = costbook_kit_add(&end);
    require(kit_used_rows() >= before && (end.stop == COSTBOOK_NOT_STOPPED || (!pushed_out && kit_used_rows() == before)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    costbook_kit_begin(size == 0 ? 1 : data[0] % KINDS);
    for (size_t at = 1; at + RECORD <= size; at += RECORD) {
        add(data + at);
        ask(data + at);
    }
    require(kit_outside_untouched());
    return 0;
}
