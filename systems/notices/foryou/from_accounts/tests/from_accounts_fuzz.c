#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/notices/foryou/from_accounts/from_accounts.h"

typedef struct fuzz_data {
    uint64_t account;
    uint64_t source;
    uint32_t owner;
    uint32_t window;
    uint32_t group;
    uint32_t forecast_permille;
    uint32_t goal_permille;
    uint32_t until_s;
    uint32_t now_s;
    uint32_t holds_up;
    uint16_t over_kind;
    uint8_t source_system;
    uint8_t state;
    uint8_t flags;
    uint8_t verdict;
    uint64_t fits_ppm;
    uint64_t needed_ppm;
    uint32_t guessed;
    int64_t reset_ms;
} fuzz_data;

static fuzz_data fuzz_raw;
static from_accounts_out fuzz_out;
static from_accounts_fact fuzz_fact;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_raise_out(const from_accounts_fact *fact) {
    notice_raise raise;
    notice_texts texts;
    require(evcat_layout(&notice_raise_entry, fuzz_out.bytes, fuzz_out.bytes_len) == EVCAT_VALID);
    require(evcat_values(&notice_raise_entry, fuzz_out.bytes, fuzz_out.bytes_len) == EVCAT_VALID);
    memcpy(&raise, fuzz_out.bytes, sizeof raise);
    require(notice_raise_holds(&raise));
    require(raise.person == fact->owner);
    require(raise.opens == NOTICE_KINDS_OPEN_ACCOUNT);
    require(raise.opens_number == fact->account);
    ev_bytes tail = {.bytes = fuzz_out.bytes + sizeof raise, .len = fuzz_out.bytes_len - (uint32_t)sizeof raise};
    require(notice_texts_read(&raise, tail, &texts));
}

static void build_fuzz_fact(void) {
    fuzz_fact = (from_accounts_fact){
        .account = fuzz_raw.account, .source = fuzz_raw.source, .owner = fuzz_raw.owner,
        .window = fuzz_raw.window, .group = fuzz_raw.group,
        .forecast_permille = fuzz_raw.forecast_permille, .goal_permille = fuzz_raw.goal_permille,
        .until_s = fuzz_raw.until_s, .now_s = fuzz_raw.now_s, .holds_up = fuzz_raw.holds_up,
        .over_kind = fuzz_raw.over_kind, .source_system = fuzz_raw.source_system,
        .state = (from_accounts_state)fuzz_raw.state,
        .forecast_known = (fuzz_raw.flags & 1u) != 0, .goal_known = (fuzz_raw.flags & 2u) != 0,
        .until_known = (fuzz_raw.flags & 4u) != 0, .holds_up_known = (fuzz_raw.flags & 8u) != 0,
        .is_longest_window = (fuzz_raw.flags & 16u) != 0, .account_answered = (fuzz_raw.flags & 32u) != 0,
        .empty = {.verdict = (emptyrule_verdict)fuzz_raw.verdict, .guessed = fuzz_raw.guessed,
                  .fits_ppm = fuzz_raw.fits_ppm, .needed_ppm = fuzz_raw.needed_ppm,
                  .reset = {(fuzz_raw.flags & 64u) != 0, fuzz_raw.reset_ms}},
    };
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&fuzz_raw, 0, sizeof fuzz_raw);
    memcpy(&fuzz_raw, data, size < sizeof fuzz_raw ? size : sizeof fuzz_raw);
    build_fuzz_fact();
    from_accounts_rc result = from_accounts_make(&fuzz_fact, &fuzz_out);
    if (result != FROM_ACCOUNTS_OK) {
        require(fuzz_out.event == FROM_ACCOUNTS_EVENT_NONE);
        require(fuzz_out.bytes_len == 0);
        return 0;
    }
    if (fuzz_out.event == FROM_ACCOUNTS_EVENT_RAISE) {
        check_raise_out(&fuzz_fact);
        return 0;
    }
    require(fuzz_out.event == FROM_ACCOUNTS_EVENT_OVER);
    require(evcat_layout(&notice_over_entry, fuzz_out.bytes, fuzz_out.bytes_len) == EVCAT_VALID);
    require(evcat_values(&notice_over_entry, fuzz_out.bytes, fuzz_out.bytes_len) == EVCAT_VALID);
    return 0;
}
