#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/piecerule/piecerule.h"

enum {
    WHOLE_MILLI = 1000,
    CANDIDATES = 5,
    KNOWN_DAYS = 3,
    LINES_MOD = 16,
    DAYS_MOD = 32,
    MILLI_MOD = 3000,
    SMALL_SHAPE = 1,
    NO_USE_BIT = 2,
    NO_START_BIT = 4,
};

typedef struct fuzz_input {
    piecerule_piece piece;
    piecerule_limits limits;
    uint32_t today;
    uint32_t shape;
} fuzz_input;

typedef struct candidate {
    piecerule_answer answer;
    bool holds;
} candidate;

static fuzz_input g_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void shape_input(void) {
    if ((g_input.shape & SMALL_SHAPE) != 0) {
        g_input.piece.agreed_lines %= LINES_MOD;
        g_input.piece.lines %= LINES_MOD;
        g_input.piece.start_day %= DAYS_MOD;
        g_input.piece.used_day %= DAYS_MOD;
        g_input.today %= DAYS_MOD;
        g_input.limits.stop_days %= LINES_MOD;
        g_input.limits.soon_days %= LINES_MOD;
        g_input.limits.stop_milli %= MILLI_MOD;
    }
    if ((g_input.shape & NO_USE_BIT) != 0) g_input.piece.used_day = PIECERULE_NO_DAY;
    if ((g_input.shape & NO_START_BIT) != 0) g_input.piece.start_day = PIECERULE_NO_DAY;
}

static bool plain_refused(const piecerule_piece *piece, uint32_t today) {
    uint32_t known[KNOWN_DAYS];
    uint32_t count = 0;
    if (today == PIECERULE_NO_DAY) return true;
    if (piece->used_day != PIECERULE_NO_DAY && piece->start_day == PIECERULE_NO_DAY) return true;
    if (piece->start_day != PIECERULE_NO_DAY) known[count++] = piece->start_day;
    if (piece->used_day != PIECERULE_NO_DAY) known[count++] = piece->used_day;
    known[count++] = today;
    for (uint32_t index = 1; index < count; index++) {
        if (known[index - 1] > known[index]) return true;
    }
    return false;
}

static piecerule_answer plain_answer(const piecerule_piece *piece, const piecerule_limits *limits, uint32_t today) {
    bool open_piece = piece->start_day != PIECERULE_NO_DAY && piece->used_day == PIECERULE_NO_DAY;
    uint64_t stop_limit = (uint64_t)piece->agreed_lines * limits->stop_milli / WHOLE_MILLI;
    candidate list[CANDIDATES] = {
        {{PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}, open_piece && (uint64_t)piece->start_day + limits->stop_days <= today},
        {{PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}, piece->lines > stop_limit},
        {{PIECERULE_SOON, PIECERULE_NO_FIRST_USE}, open_piece && (uint64_t)piece->start_day + limits->soon_days <= today},
        {{PIECERULE_SOON, PIECERULE_LARGE}, (uint64_t)piece->lines + 1 > piece->agreed_lines},
        {{PIECERULE_GOES_ON, PIECERULE_NO_REASON}, true},
    };
    if (piece->agreed_lines == 0) return (piecerule_answer){PIECERULE_MAY_NOT_START, PIECERULE_NO_SIZE};
    for (uint32_t index = 0; index < CANDIDATES; index++) {
        if (list[index].holds) return list[index].answer;
    }
    return list[CANDIDATES - 1].answer;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    piecerule_answer answer = {PIECERULE_SOON, PIECERULE_NO_SIZE};
    bool accepted;
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    shape_input();
    accepted = piecerule_judge(&g_input.piece, &g_input.limits, g_input.today, &answer);
    if (plain_refused(&g_input.piece, g_input.today)) {
        require(!accepted);
        require(answer.verdict == PIECERULE_SOON && answer.reason == PIECERULE_NO_SIZE);
        return 0;
    }
    piecerule_answer expected = plain_answer(&g_input.piece, &g_input.limits, g_input.today);
    require(accepted);
    require(answer.verdict == expected.verdict && answer.reason == expected.reason);
    require((answer.verdict == PIECERULE_MAY_NOT_START) == (answer.reason == PIECERULE_NO_SIZE));
    require((answer.verdict == PIECERULE_GOES_ON) == (answer.reason == PIECERULE_NO_REASON));
    return 0;
}
