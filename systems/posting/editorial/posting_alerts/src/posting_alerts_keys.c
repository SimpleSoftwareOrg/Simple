#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

_Static_assert(POSTING_ALERTS_KEYS == POSTING_KEYS_ROWS, "alert key table matches posting_keys");
_Static_assert(POSTING_KEYS_TELEGRAM_BOT_TEST == 1, "test bot key number is 1");
_Static_assert(POSTING_KEYS_TELEGRAM_BOT_LIVE == 2, "live bot key number is 2");
_Static_assert(POSTING_KEYS_TELEGRAM_BOT_STAFF == 3, "staff bot key number is 3");

static void posting_alerts_key_mark_missing(posting_alerts_key_row *row) {
    row->change = 0u;
    if (row->state == POSTING_ALERTS_KEY_THERE) row->state = POSTING_ALERTS_KEY_MISSING;
}

static bool posting_alerts_key_is_older(const posting_alerts_key_row *row, const channels_key_changed *event) {
    return event->change < row->change && event->at_utc <= row->at_utc;
}

static void posting_alerts_key_store(posting_alerts_key_row *row, const channels_key_changed *event) {
    row->at_utc = event->at_utc;
    row->change = event->change;
    row->state = POSTING_ALERTS_KEY_THERE;
    if (event->is_set == 0u) row->state = POSTING_ALERTS_KEY_MISSING;
}

void posting_alerts_list_on_key_changed(posting_alerts_state *state, const ev_head *head,
                                        const channels_key_changed *event) {
    posting_alerts_key_row *row;
    if (state == NULL || head == NULL || event == NULL) return;
    if (head->len != CHANNELS_KEY_CHANGED_BYTES || !channels_key_changed_valid(event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    if (posting_keys_rule(event->key) == NULL || event->key > POSTING_ALERTS_KEYS) return;
    row = &state->keys[event->key - 1u];
    if (event->action == CHANNELS_KEY_MISSING_AT_START) {
        posting_alerts_key_mark_missing(row);
        return;
    }
    if (!posting_alerts_key_is_older(row, event)) posting_alerts_key_store(row, event);
}
