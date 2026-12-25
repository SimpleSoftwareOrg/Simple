#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

typedef struct fuzz_input {
    uint16_t number;
    uint32_t facts;
    uint32_t choices;
} fuzz_input;

static fuzz_input input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_live(const notice_kind_row *row) {
    require(row->rule.at_once_by_day);
    require(row->rule.may_claim == 0);
    require(!row->has_end && !row->may_propose);
    require(row->ladder.steps[0] == NOTICELADDER_PERSON);
    require(row->ladder.steps[1] == NOTICELADDER_NOBODY);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&input, 0, sizeof input);
    memcpy(&input, data, size < sizeof input ? size : sizeof input);
    const notice_kind_row *row = notice_kinds_by_number(input.number);
    if (row == NULL) return 0;
    require(row->number == input.number);
    require(notice_kinds_row_ok(row));
    require(noticeladder_row_ok(&row->ladder));
    noticerule_loudness level = noticerule_level(&row->rule, input.facts, input.choices);
    require(level >= NOTICERULE_NOW && level <= NOTICERULE_NEWS);
    if (row->rule.may_claim == 0) require(level != NOTICERULE_NOW);
    if (row->number == NOTICE_KIND_LIVE_ONLY_FOR_YOU) check_live(row);
    return 0;
}
