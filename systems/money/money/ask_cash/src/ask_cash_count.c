#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static const char *const ask_cash_count_names[] = {"date", "pieces", "coins", "total", "book_difference", "note"};
static const char *const ask_cash_denominations[] = {"500", "200", "100", "50", "20", "10", "5", "2", "1"};

static const args_keys ask_cash_denomination_keys = {.names = ask_cash_denominations, .count = MONEY_DENOMINATIONS,
                                                     .echo = ARGS_ECHO_NONE, .before = NULL, .after = NULL};

static const args_field ask_cash_pieces_field = {
    .name = "pieces", .missing = NULL,
    .wrong = "pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a whole number of "
             "pieces from 0 to 9999.",
    .bad = NULL, .low = 0, .high = MONEY_PIECES_MAX};

static const args_field ask_cash_coins_field = {
    .name = "coins", .missing = NULL, .wrong = "coins: give euro as a number from 0 to 100000 with at most two decimals.",
    .bad = NULL, .low = 0, .high = MONEY_COUNT_MAX_CENTS};

static const args_field ask_cash_total_field = {
    .name = "total", .missing = NULL, .wrong = "total: give euro as a number from 0 to 100000 with at most two decimals.",
    .bad = NULL, .low = 0, .high = MONEY_COUNT_MAX_CENTS};

static const args_field ask_cash_settle_field = {.name = "book_difference", .missing = NULL,
                                                 .wrong = "book_difference: give true or false.", .bad = NULL,
                                                 .low = 0, .high = 0};

static const args_field ask_cash_count_note_field = {
    .name = "note", .missing = NULL, .wrong = "note: give at most 768 bytes of text without line breaks.", .bad = NULL,
    .low = 0, .high = MONEY_NOTE_MAX};

typedef struct ask_cash_counted {
    bool pieces_given;
    bool coins_given;
    bool total_given;
    bool settle;
    int32_t total_cents;
    core_str_t note;
} ask_cash_counted;

static bool ask_cash_pieces(const ask_cash_run *run, money_ledger_count *request, ask_cash_counted *counted) {
    argpick_map map = {.keys = &ask_cash_denomination_keys};
    args_rc got = argpick_pieces(run->reader, &ask_cash_pieces_field, &map);
    if (got != ARGS_GIVEN) return got != ARGS_FAILED;
    counted->pieces_given = true;
    for (uint32_t index = 0; index < map.used; index++) {
        uint8_t slot = map.pairs[index].index;
        if (slot < MONEY_DENOMINATIONS && core_narrow_u16((uint64_t)map.pairs[index].amount, &request->pieces[slot])) continue;
        args_fail(run->reader, ask_cash_pieces_field.wrong);
        return false;
    }
    return true;
}

static bool ask_cash_amounts(const ask_cash_run *run, money_ledger_count *request, ask_cash_counted *counted) {
    args_rc coins = ask_cash_cents(run, &ask_cash_coins_field, &request->coins_cents);
    args_rc total = ask_cash_cents(run, &ask_cash_total_field, &counted->total_cents);
    counted->coins_given = coins == ARGS_GIVEN;
    counted->total_given = total == ARGS_GIVEN;
    counted->settle = true;
    return coins != ARGS_FAILED && total != ARGS_FAILED && ask_cash_flag(run, &ask_cash_settle_field, &counted->settle) &&
           argtext_printable(run->reader, &ask_cash_count_note_field, &counted->note) != ARGS_FAILED;
}

static int64_t ask_cash_pieces_sum(const money_ledger_count *request) {
    int64_t sum = request->coins_cents;
    for (uint8_t slot = 0; slot < MONEY_DENOMINATIONS; slot++) {
        sum += (int64_t)request->pieces[slot] * money_ledger_shared_denomination_cents[slot];
    }
    return sum;
}

static void ask_cash_mismatch(const ask_cash_run *run, int64_t total, int64_t sum) {
    char storage[ASK_CASH_LINE_BYTES];
    core_buf_t line;
    CORE_BUF_START(&line, storage);
    ask_cash_put(&line, "total: ");
    ask_cash_put_cents(&line, total);
    ask_cash_put(&line, " does not match the pieces and coins, which make ");
    ask_cash_put_cents(&line, sum);
    ask_cash_put(&line, ".");
    ask_cash_fail_line(run, &line);
}

static bool ask_cash_settle(const ask_cash_run *run, money_ledger_count *request, const ask_cash_counted *counted) {
    int64_t sum = ask_cash_pieces_sum(request);
    if (!counted->pieces_given && !counted->coins_given && !counted->total_given) {
        args_fail(run->reader, "give pieces, coins or total.");
    } else if (!counted->pieces_given && !counted->coins_given) {
        request->counted_cents = counted->total_cents;
    } else if (sum > MONEY_COUNT_MAX_CENTS || !core_narrow_i32(sum, &request->counted_cents)) {
        args_fail(run->reader, "pieces, coins: together above 100000.00.");
    } else if (counted->total_given && counted->total_cents != sum) {
        ask_cash_mismatch(run, counted->total_cents, sum);
    } else {
        request->flags = LEDGER_SHARED_COUNT_HAS_PIECES;
    }
    return !args_failing(run->reader);
}

static bool ask_cash_count_night(const ask_cash_run *run, int32_t *night) {
    args_rc dated = ask_cash_write_date(run, NULL, night);
    if (dated == ARGS_ABSENT) *night = run->tonight;
    return dated != ARGS_FAILED && ask_cash_write_night_ok(run, *night);
}

void ask_cash_count(ask_cash_run *run) {
    money_ledger_count request;
    ask_cash_counted counted = {.settle = true};
    memset(&request, 0, sizeof request);
    if (!ask_cash_keys(run, ask_cash_count_names, sizeof ask_cash_count_names / sizeof ask_cash_count_names[0]) ||
        !ask_cash_count_night(run, &request.night) || !ask_cash_pieces(run, &request, &counted) ||
        !ask_cash_amounts(run, &request, &counted) || !ask_cash_settle(run, &request, &counted)) {
        ask_cash_refuse(run);
        return;
    }
    if (counted.settle) request.flags |= LEDGER_SHARED_COUNT_SETTLE;
    ask_cash_send_count(run, &request, counted.note);
}
