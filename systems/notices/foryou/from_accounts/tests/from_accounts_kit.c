#include "systems/notices/foryou/from_accounts/tests/from_accounts_kit.h"

#include <string.h>

#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"

static const uint32_t RAISE_BYTES = sizeof(notice_raise);

from_accounts_fact from_accounts_kit_fact(from_accounts_state state) {
    return (from_accounts_fact){
        .account = FROM_ACCOUNTS_KIT_ACCOUNT, .source = FROM_ACCOUNTS_KIT_SOURCE, .owner = FROM_ACCOUNTS_KIT_OWNER,
        .window = FROM_ACCOUNTS_WINDOW_WEEK, .group = 1, .source_system = FROM_ACCOUNTS_KIT_SYSTEM,
        .state = state, .forecast_known = true, .forecast_permille = 1200,
        .goal_known = true, .goal_permille = 900, .until_known = true, .until_s = FROM_ACCOUNTS_KIT_TIME,
        .holds_up_known = true, .holds_up = 4, .is_longest_window = true,
    };
}

static bool valid_entry(const ev_entry *entry, const from_accounts_out *out) {
    return evcat_layout(entry, out->bytes, out->bytes_len) == EVCAT_VALID && evcat_values(entry, out->bytes, out->bytes_len) == EVCAT_VALID;
}

bool from_accounts_kit_read_raise(const from_accounts_out *out, notice_raise *raise, notice_texts *texts) {
    if (out->event != FROM_ACCOUNTS_EVENT_RAISE || !valid_entry(&notice_raise_entry, out)) return false;
    memcpy(raise, out->bytes, sizeof *raise);
    ev_bytes tail = {.bytes = out->bytes + sizeof *raise, .len = out->bytes_len - RAISE_BYTES};
    return out->kind == raise->kind && notice_raise_holds(raise) && notice_texts_read(raise, tail, texts);
}

bool from_accounts_kit_read_over(const from_accounts_out *out, notice_over *over) {
    if (out->event != FROM_ACCOUNTS_EVENT_OVER || !valid_entry(&notice_over_entry, out)) return false;
    memcpy(over, out->bytes, sizeof *over);
    return out->kind == over->kind && over->how == NOTICE_HOW_OVER;
}

bool from_accounts_kit_text_is(ev_bytes text, const char *want) {
    size_t length = strlen(want);
    return text.len == length && (length == 0 || memcmp(text.bytes, want, length) == 0);
}
