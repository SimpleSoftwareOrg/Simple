#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_crew/work/limits/tests/limits_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 8, OPS_MOST = 48, ACCOUNTS = 4, VENDORS = 3 };

typedef bool (*fuzz_op)(const uint8_t *code);

static const char *const windows[] = {"five_hour", "seven_day", "seven_day_overage_included", "gemini-5h",
                                      "gemini-weekly", "3p-5h", "3p-weekly", "other"};
static const char *const states[] = {"empty", "stale", "no-rate", "unknown-reset", "lasts", "may-empty", "empties", "?"};

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t account_of(uint8_t code) {
    return BENCH_FIRST + code % (ACCOUNTS + 1u);
}

static int64_t time_of(uint8_t code) {
    int64_t now = limits_bench_now() < 0 ? 0 : limits_bench_now();
    int64_t time_us = now + ((int64_t)code * code * 60 - 7200) * BENCH_SECOND_US;
    return code == 0 || time_us < 0 ? 0 : time_us;
}

static bool op_line(const uint8_t *code) {
    bench_line line = {.account = account_of(code[1]), .window = windows[code[2] % 8u], .state = states[code[3] % 8u],
                       .used_ppm = code[4] * 5000u, .pace_ppm = code[5] * 200u, .reset_us = time_of(code[6]),
                       .age_s = code[7] * 30u};
    if (limits_bench_now() >= 0) limits_bench_line(&line);
    return true;
}

static bool op_read(const uint8_t *code) {
    (void)code;
    return limits_bench_read();
}

static bool op_text(const uint8_t *code) {
    limits_bench_text((const char *)code + 1, code[1] % OP_BYTES);
    return true;
}

static bool op_ask(const uint8_t *code) {
    if (limits_bench_now() < 0) return limits_bench_tick();
    return code[1] > 32 ? limits_bench_ask() : limits_bench_tick();
}

static bool op_time(const uint8_t *code) {
    if (code[1] == 255) limits_bench_lose_time();
    if (limits_bench_now() >= 0) limits_bench_pass(((int64_t)code[1] - 16) * code[2]);
    return limits_bench_restart();
}

static bool op_refuse(const uint8_t *code) {
    return limits_bench_refuse(account_of(code[1]), time_of(code[2]));
}

static bool op_hold(const uint8_t *code) {
    crew_asked note = {.person = 1u + code[1] % 2u, .about = account_of(code[2]), .value = code[3] % 36u,
                       .until_us = time_of(code[4])};
    return limits_bench_hold(&note) != 0;
}

static bool op_change(const uint8_t *code) {
    static const uint8_t what[] = {CREW_CHANGED_GOAL, CREW_CHANGED_WORD, CREW_CHANGED_CLOSED};
    static const uint32_t most[] = {CREW_WHOLE_MILLI + 1, CREW_WORD_MORE + 1, 1};
    uint32_t pick = code[2] % 16u == 0 ? 2 : code[2] % 2u;
    return limits_bench_change(account_of(code[1]), what[pick], code[3] * 7u % most[pick], time_of(code[4]));
}

static const fuzz_op ops[] = {op_line, op_line, op_line, op_read, op_ask, op_text, op_time, op_refuse, op_hold, op_change};

static void check_row(const limits_account *account, const limits_row *row, int64_t now_us) {
    uint8_t pace = limits_pace(account, row, now_us);
    if (row->seen.account == 0) return;
    require(limits_row_of(account, row->seen.window, row->seen.limit_group) == row);
    require(row->seen.account == account->number && account->is_closed == 0);
    require(pace <= CREW_PACE_SLOW && row->pace <= CREW_PACE_SLOW);
    if (now_us - row->seen.read_us > BENCH_HOUR_S * BENCH_SECOND_US) require(pace == CREW_PACE_NOT_KNOWN);
    if (row->seen.state == CREW_LIMIT_STALE) require(pace == CREW_PACE_NOT_KNOWN);
}

static void check_book(const limits_book *book) {
    int64_t now_us = limits_bench_now();
    if (now_us < 0) return;
    for (uint32_t index = 0; index < LIMITS_ACCOUNTS * LIMITS_ROWS; index++) {
        const limits_account *account = &book->accounts[index / LIMITS_ROWS];
        check_row(account, &account->rows[index % LIMITS_ROWS], now_us);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t steps = 0;
    require(limits_bench_open());
    for (uint32_t index = 0; index < ACCOUNTS; index++) {
        require(limits_bench_add(BENCH_FIRST + index, 1 + index % 2, (uint8_t)(1 + index % VENDORS)));
    }
    require(limits_bench_ask());
    for (size_t offset = 0; offset + OP_BYTES <= size && steps < OPS_MOST; offset += OP_BYTES) {
        require(ops[data[offset] % (sizeof ops / sizeof ops[0])](data + offset));
        check_book(limits_bench_book());
        steps++;
    }
    require(limits_bench_folds_again());
    return 0;
}
