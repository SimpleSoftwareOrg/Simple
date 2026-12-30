#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/posting/channels/chan_keys/src/chan_keys_internal.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

enum { CHAN_KEYS_SHOWN_GROUPS = 2, CHAN_KEYS_SHOWN_GROUP_BYTES = 2 };

_Static_assert(CHAN_KEYS_SHOWN_GROUPS * CHAN_KEYS_SHOWN_GROUP_BYTES <= CHANNELS_KEY_FINGERPRINT_BYTES, "only bytes of the fingerprint are shown");

static void chan_keys_put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void chan_keys_put_two(core_buf_t *text, uint64_t value) {
    if (value < CORE_DECIMAL_BASE) core_buf_put_char(text, '0');
    core_buf_put_u64(text, value);
}

static bool chan_keys_day_of(int64_t utc, int32_t *day) {
    int64_t wide = utc / CORE_SECONDS_PER_DAY;
    if (utc <= 0 || wide > INT32_MAX) return false;
    memcpy(day, &wide, sizeof *day);
    return true;
}

static void chan_keys_put_time(core_buf_t *text, int64_t utc) {
    char day_text[EUTIME_DAY_TEXT_BYTES];
    int32_t day = 0;
    uint64_t minutes = (uint64_t)(utc % CORE_SECONDS_PER_DAY) / CORE_SECONDS_PER_MINUTE;
    size_t used = 0u;
    if (chan_keys_day_of(utc, &day)) used = eutime_day_to_text(day, day_text, sizeof day_text);
    if (used == 0u) {
        chan_keys_put(text, "an unknown time");
        return;
    }
    core_buf_put(text, day_text, used);
    core_buf_put_char(text, ' ');
    chan_keys_put_two(text, minutes / CORE_MINUTES_PER_HOUR);
    core_buf_put_char(text, ':');
    chan_keys_put_two(text, minutes % CORE_MINUTES_PER_HOUR);
    chan_keys_put(text, " UTC");
}

static void chan_keys_put_by(core_buf_t *text, const chan_keys_row *row) {
    if (row->person == 0u) {
        chan_keys_put(text, " by the server on ");
    } else {
        chan_keys_put(text, " by person ");
        core_buf_put_u64(text, row->person);
        chan_keys_put(text, " on ");
    }
    chan_keys_put_time(text, row->at_utc);
}

static void chan_keys_put_fingerprint(core_buf_t *text, const chan_keys_row *row) {
    char shown[CHAN_KEYS_SHOWN_GROUP_BYTES * CORE_HEX_SIGNS_OF_BYTE];
    chan_keys_put(text, "; fingerprint");
    for (size_t group = 0u; group < CHAN_KEYS_SHOWN_GROUPS; group++) {
        core_hex_write(shown, row->fingerprint + group * CHAN_KEYS_SHOWN_GROUP_BYTES, CHAN_KEYS_SHOWN_GROUP_BYTES);
        core_buf_put_char(text, ' ');
        core_buf_put(text, shown, sizeof shown);
    }
}

static void chan_keys_put_set(core_buf_t *text, const chan_keys_row *row) {
    chan_keys_put(text, "set");
    if (row->action == CHANNELS_KEY_BACK) chan_keys_put(text, ", previous value brought back");
    if (row->action == CHANNELS_KEY_RENEWED) chan_keys_put(text, ", renewed");
    chan_keys_put_by(text, row);
    chan_keys_put_fingerprint(text, row);
    chan_keys_put(text, row->has_previous != 0u ? "; previous value kept: yes" : "; previous value kept: no");
}

static void chan_keys_put_missing(core_buf_t *text, const chan_keys_row *row) {
    chan_keys_put(text, "missing on this server: it was set");
    chan_keys_put_by(text, row);
    chan_keys_put(text, " and is no longer there since the start of ");
    chan_keys_put_time(text, row->missing_utc);
    chan_keys_put(text, ". The key store may have been lost or damaged. Enter the key again");
}

static void chan_keys_put_state(core_buf_t *text, const chan_keys_row *row) {
    if (row->missing != 0u) {
        chan_keys_put_missing(text, row);
    } else if (row->is_set != 0u) {
        chan_keys_put_set(text, row);
    } else if (row->action != 0u) {
        chan_keys_put(text, "removed");
        chan_keys_put_by(text, row);
    } else {
        chan_keys_put(text, "not set");
    }
}

static void chan_keys_put_row(core_buf_t *text, const keybook_rule *rule, const chan_keys_row *row) {
    core_buf_put_u64(text, rule->number);
    core_buf_put_char(text, ' ');
    chan_keys_put(text, rule->service);
    chan_keys_put(text, ", ");
    chan_keys_put(text, rule->title);
    if (rule->account == KEYBOOK_ACCOUNT_TEST) chan_keys_put(text, ", test");
    if (rule->account == KEYBOOK_ACCOUNT_LIVE) chan_keys_put(text, ", live");
    if (rule->account == KEYBOOK_ACCOUNT_STAFF) chan_keys_put(text, ", staff group only");
    chan_keys_put(text, ": ");
    chan_keys_put_state(text, row);
    chan_keys_put(text, ".\n");
}

static void chan_keys_put_page(core_buf_t *text, core_str_t page) {
    if (page.len == 0u) {
        chan_keys_put(text, "For now keys are entered on the server itself. There is no page and no link for it.\n");
    } else {
        chan_keys_put(text, "Page to enter keys: ");
        core_buf_put_str(text, page);
        chan_keys_put(text, "\nOpen this address only.\n");
    }
    chan_keys_put(text, "Never write a key in the chat. A key written in the chat is not used and must be replaced "
                        "at the provider.\n");
}

void chan_keys_write_list(core_buf_t *text, const chan_keys_state *state) {
    chan_keys_put(text, "Posting keys. Values are never shown.\n");
    for (size_t index = 0u; index < POSTING_KEYS_ROWS; index++) {
        const keybook_rule *rule = &posting_keys_rules[index];
        const chan_keys_row *row = chan_keys_row_of(state, rule->number);
        if (row != NULL) chan_keys_put_row(text, rule, row);
    }
    chan_keys_put(text, "Not set can also mean that the key stands only in the server's credentials file.\n");
    chan_keys_put_page(text, chan_keys_page_of(state));
}
