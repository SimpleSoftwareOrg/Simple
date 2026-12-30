#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

enum { STATUS_WORD_BYTES = 16, STATUS_LINE_BYTES = 1016, STATUS_COUNT_BYTES = 10, STATUS_TIME_BYTES = 20 };

static const char *const CHAN_SETUP_STATUS_KEYS[1] = {"channel"};
static const char CHAN_SETUP_STATUS_MODES[4][STATUS_WORD_BYTES] = {"none", "api", "manual", "desk"};
static const char CHAN_SETUP_STATUS_RESULTS[10][STATUS_WORD_BYTES] = {
    "none", "live", "retry", "rate_limited", "queue_busy",
    "content_refused", "auth_refused", "unknown", "container_ready", "refreshed"};
static const char CHAN_SETUP_STATUS_OUTCOMES[11][STATUS_WORD_BYTES] = {
    "ok", "refused", "unreachable", "timeout", "bad_answer", "too_large",
    "unauthorized", "limited", "not_configured", "unknown", "lost"};

enum {
    STATUS_MODE_LAST = sizeof CHAN_SETUP_STATUS_MODES / sizeof CHAN_SETUP_STATUS_MODES[0] - 1,
    STATUS_RESULT_LAST = sizeof CHAN_SETUP_STATUS_RESULTS / sizeof CHAN_SETUP_STATUS_RESULTS[0] - 1,
    STATUS_OUTCOME_LAST = sizeof CHAN_SETUP_STATUS_OUTCOMES / sizeof CHAN_SETUP_STATUS_OUTCOMES[0] - 1
};

static const args_field CHAN_SETUP_STATUS_CHANNEL = {
    .name = "channel", .wrong = "Refused: channel must be an integer between 1 and 16.\n",
    .bad = "Refused: channel must be between 1 and 16.\n", .low = 1, .high = CHANNELS_CHANNELS_MAX};

static const char STATUS_FIRST[] = "Before a channel goes on, look at `alerts` first.\n";
static const char STATUS_STOPPED[] = " (waiting, the channel is stopped: ";
static const char STATUS_OFF[] = " (waits, the channel is switched off) do=switch the channel on, or withdraw the posts";
static const char STATUS_LOCKED[] = " (waits, the key store is locked)";
static const char STATUS_AWAY[] = " (waits, the key store gives no answer)";
static const char STATUS_DISABLED[] = " (waits, the channel is disabled) do=enable the channel with channel_set, then switch it on with"
                                      " switch_set, or withdraw the posts";
static const char STATUS_NO_PLACE[] = " no default destination: set it with route_ids_set, route_id 0";

enum {
    STATUS_STOP_BYTES = sizeof STATUS_STOPPED + POSTING_HALT_WORD_BYTES + sizeof ") do=" + POSTING_HALT_STEP_BYTES +
                        POSTING_HALT_NEXT_BYTES + POSTING_HALT_BOT_BYTES,
    STATUS_HELD_BYTES = sizeof " held= or more" + STATUS_COUNT_BYTES
};

_Static_assert(sizeof STATUS_OFF <= STATUS_STOP_BYTES && sizeof STATUS_DISABLED <= STATUS_STOP_BYTES && sizeof STATUS_LOCKED <= sizeof STATUS_AWAY,
               "a stopped channel has the longest words about its waiting posts");
_Static_assert(sizeof "ch= mode= switch=off halted=yes why= ok_utc= ok_id= fail_utc= fail_class= fail_reason= fail_status= missed=\n" +
                       4u * STATUS_COUNT_BYTES + 3u * STATUS_WORD_BYTES + POSTING_HALT_WORD_BYTES + 2u * STATUS_TIME_BYTES + CHANNELS_REMOTE_ID_MAX +
                       2u * STATUS_HELD_BYTES + STATUS_STOP_BYTES + sizeof STATUS_AWAY + sizeof STATUS_NO_PLACE <= STATUS_LINE_BYTES,
               "the longest line of a channel fits its share of the answer");
_Static_assert(sizeof STATUS_FIRST + CHANNELS_CHANNELS_MAX * STATUS_LINE_BYTES <= CHAN_SETUP_REPLY_TEXT_MAX,
               "the longest line of every channel fits the answer");

static const char *chan_setup_status_word(const char table[][STATUS_WORD_BYTES], uint8_t limit, uint8_t value) {
    return value <= limit ? table[value] : table[0];
}

static bool chan_setup_status_present(const chan_setup_facts *facts, uint8_t channel) {
    const posting_content_channel *slot = &facts->content->channels[channel - 1u];
    const chan_sync_channel *sync = chan_sync_channel_of(facts->sync, channel);
    if (slot->has_desc != 0u || slot->has_set != 0u) return true;
    if (sync == NULL) return false;
    return sync->has_desc != 0u || sync->switch_on != 0u || sync->halted != 0u ||
           sync->last_ok_set != 0u || sync->last_fail_set != 0u;
}

static uint8_t chan_setup_status_mode(const chan_setup_facts *facts, uint8_t channel) {
    const posting_content_channel *slot = &facts->content->channels[channel - 1u];
    const chan_sync_channel *sync = chan_sync_channel_of(facts->sync, channel);
    if (sync != NULL && sync->has_desc != 0u) return sync->mode;
    if (slot->has_desc != 0u) return slot->desc.mode;
    return slot->mode;
}

static void chan_setup_status_append_ok(chan_setup_buf *buf, const chan_sync_book *sync, uint8_t channel) {
    int64_t time_utc = 0;
    const char *remote = NULL;
    uint16_t bytes;
    if (!chan_sync_last_success(sync, channel, &time_utc)) {
        chan_setup_buf_cstr(buf, " ok_utc=none ok_id=none");
        return;
    }
    bytes = chan_sync_last_success_remote(sync, channel, &remote);
    chan_setup_buf_cstr(buf, " ok_utc=");
    chan_setup_buf_i64(buf, time_utc);
    chan_setup_buf_cstr(buf, " ok_id=");
    if (bytes > 0u && remote != NULL) chan_setup_buf_plain(buf, remote, bytes);
    else chan_setup_buf_cstr(buf, "none");
}

static const char *chan_setup_status_fail_word(const chan_sync_failure *failure) {
    if (failure->result == CHANNELS_RESULT_CONTENT_REFUSED && failure->outcall_outcome == 0u && failure->http_status == 0u) {
        return "never_sent";
    }
    return chan_setup_status_word(CHAN_SETUP_STATUS_OUTCOMES, STATUS_OUTCOME_LAST, failure->outcall_outcome);
}

static void chan_setup_status_append_fail(chan_setup_buf *buf, const chan_sync_book *sync, uint8_t channel) {
    chan_sync_failure failure;
    if (!chan_sync_last_failure(sync, channel, &failure)) {
        chan_setup_buf_cstr(buf, " fail_utc=none fail_class=none fail_reason=none fail_status=0");
        return;
    }
    chan_setup_buf_cstr(buf, " fail_utc=");
    chan_setup_buf_i64(buf, failure.time_utc);
    chan_setup_buf_cstr(buf, " fail_class=");
    chan_setup_buf_cstr(buf, chan_setup_status_word(CHAN_SETUP_STATUS_RESULTS, STATUS_RESULT_LAST, failure.result));
    chan_setup_buf_cstr(buf, " fail_reason=");
    chan_setup_buf_cstr(buf, chan_setup_status_fail_word(&failure));
    chan_setup_buf_kv(buf, " fail_status=", failure.http_status);
}

static bool chan_setup_takes_token(const chan_sync_book *sync, uint8_t channel) {
    const chan_sync_channel *slot = chan_sync_channel_of(sync, channel);
    return slot != NULL && chan_sync_takes_token(slot->service);
}

static uint16_t chan_setup_halt_status(const chan_sync_book *sync, uint8_t channel) {
    chan_sync_failure failure;
    if (!chan_sync_last_failure(sync, channel, &failure)) return 0u;
    if (failure.result != CHANNELS_RESULT_AUTH_REFUSED) return 0u;
    return failure.http_status == HTTP_STATUS_BAD_REQUEST && chan_setup_takes_token(sync, channel) ? 0u : failure.http_status;
}

const char *chan_setup_halt_word(const chan_sync_book *sync, uint8_t channel) {
    const chan_sync_channel *slot = chan_sync_channel_of(sync, channel);
    return posting_halt_word(slot != NULL ? slot->halt_reason : 0u, chan_setup_halt_status(sync, channel));
}

static bool chan_setup_is_test(const chan_setup_facts *facts, uint8_t channel) {
    return posting_route_account_of(&facts->content->places, channel) == EDITORIAL_ACCOUNT_TEST;
}

static void put_stop_step(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t channel, uint8_t halt_reason) {
    const bool ends_with_key = chan_sync_stop_ends_with_its_key(facts->sync, channel);
    const uint8_t reason = ends_with_key ? POSTING_HALT_NOT_IN_STORE : halt_reason;
    chan_setup_buf_cstr(buf, ends_with_key ? "put the key in place in the key store"
                                           : posting_halt_step(halt_reason, chan_setup_halt_status(facts->sync, channel)));
    chan_setup_buf_cstr(buf, posting_halt_next_words(posting_halt_next_of(reason, chan_sync_switch_is_on(facts->sync, channel))));
}

static void chan_setup_status_append_stop(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t channel) {
    const chan_sync_channel *sync = chan_sync_channel_of(facts->sync, channel);
    uint32_t held;
    if (sync == NULL || sync->halted == 0u || chan_sync_refresh_due(sync)) return;
    held = chan_sync_waiting(facts->sync, channel).total;
    if (held > 0u) {
        chan_setup_buf_kv(buf, " held=", held);
        if (sync->no_room != 0u) chan_setup_buf_cstr(buf, " or more");
        chan_setup_buf_cstr(buf, STATUS_STOPPED);
        chan_setup_buf_cstr(buf, chan_setup_halt_word(facts->sync, channel));
        chan_setup_buf_cstr(buf, ")");
    }
    chan_setup_buf_cstr(buf, " do=");
    put_stop_step(buf, facts, channel, sync->halt_reason);
    chan_setup_buf_cstr(buf, posting_halt_bot(sync->halt_reason, chan_setup_is_test(facts, channel)));
}

static void chan_setup_status_put_held(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t channel, const char *said) {
    const chan_sync_channel *sync = chan_sync_channel_of(facts->sync, channel);
    const uint32_t held = chan_sync_waiting(facts->sync, channel).total;
    if (held == 0u) return;
    chan_setup_buf_kv(buf, " held=", held);
    if (sync != NULL && sync->no_room != 0u) chan_setup_buf_cstr(buf, " or more");
    chan_setup_buf_cstr(buf, said);
}

static void chan_setup_status_append_off(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t channel) {
    const chan_sync_channel *sync = chan_sync_channel_of(facts->sync, channel);
    if (sync == NULL || sync->halted != 0u || sync->switch_on != 0u) return;
    chan_setup_status_put_held(buf, facts, channel, STATUS_OFF);
}

static void chan_setup_status_append_key(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t channel) {
    const chan_sync_wait_reason reason = chan_sync_waiting(facts->sync, channel).reason;
    if (reason == CHAN_WAIT_KEY_LOCKED) chan_setup_status_put_held(buf, facts, channel, STATUS_LOCKED);
    if (reason == CHAN_WAIT_KEY_AWAY) chan_setup_status_put_held(buf, facts, channel, STATUS_AWAY);
}

static bool chan_setup_is_disabled(const chan_setup_facts *facts, uint8_t channel) {
    const chan_sync_channel *sync = chan_sync_channel_of(facts->sync, channel);
    return sync != NULL && sync->has_desc != 0u && sync->enabled == 0u;
}

static void chan_setup_status_append_missed(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t channel) {
    uint32_t missed = chan_setup_missed_count(facts, channel);
    if (missed > 0u) chan_setup_buf_kv(buf, " missed=", missed);
}

static void chan_setup_status_append_waiting(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t channel) {
    chan_setup_status_append_missed(buf, facts, channel);
    if (chan_setup_is_disabled(facts, channel)) {
        chan_setup_status_put_held(buf, facts, channel, STATUS_DISABLED);
        return;
    }
    chan_setup_status_append_stop(buf, facts, channel);
    chan_setup_status_append_off(buf, facts, channel);
    chan_setup_status_append_key(buf, facts, channel);
}

void chan_setup_put_no_place(chan_setup_buf *buf, const posting_content_state *content, uint8_t channel) {
    const posting_content_channel *slot = &content->channels[channel - 1u];
    if (slot->has_desc == 0u || slot->desc.mode != EDITORIAL_MODE_API) return;
    if (posting_route_names_place(posting_route_channel_ids(&content->places, channel))) return;
    chan_setup_buf_cstr(buf, STATUS_NO_PLACE);
}

static void chan_setup_status_one(chan_setup_buf *buf, const chan_setup_facts *facts,
                                  uint8_t channel, bool forced) {
    const chan_sync_channel *sync;
    if (!forced && !chan_setup_status_present(facts, channel)) return;
    sync = chan_sync_channel_of(facts->sync, channel);
    chan_setup_buf_kv(buf, "ch=", channel);
    chan_setup_buf_cstr(buf, " mode=");
    chan_setup_buf_cstr(buf, chan_setup_status_word(CHAN_SETUP_STATUS_MODES, STATUS_MODE_LAST,
                                                     chan_setup_status_mode(facts, channel)));
    chan_setup_buf_cstr(buf, " switch=");
    chan_setup_buf_cstr(buf, sync != NULL && sync->switch_on != 0u ? "on" : "off");
    chan_setup_buf_cstr(buf, " halted=");
    chan_setup_buf_cstr(buf, sync != NULL && sync->halted != 0u ? "yes" : "no");
    chan_setup_buf_cstr(buf, " why=");
    chan_setup_buf_cstr(buf, chan_setup_halt_word(facts->sync, channel));
    chan_setup_status_append_ok(buf, facts->sync, channel);
    chan_setup_status_append_fail(buf, facts->sync, channel);
    chan_setup_status_append_waiting(buf, facts, channel);
    chan_setup_put_no_place(buf, facts->content, channel);
    chan_setup_buf_raw(buf, "\n", 1u);
}

void chan_setup_put_no_channel(chan_setup_buf *buf) {
    chan_setup_buf_cstr(buf, "No channel is set up yet. An owner starts with posting_channel_set, then posting_channel_desc_set.\n");
}

static bool chan_setup_is_closed(const chan_setup_facts *facts, uint8_t channel) {
    const chan_sync_channel *sync = chan_sync_channel_of(facts->sync, channel);
    if (sync == NULL || !chan_setup_status_present(facts, channel)) return false;
    return sync->halted != 0u || sync->switch_on == 0u || chan_setup_is_disabled(facts, channel);
}

static void chan_setup_status_put_first(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t filter) {
    bool is_closed = false;
    for (uint8_t channel = 1u; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        if (filter == 0u || filter == channel) is_closed |= chan_setup_is_closed(facts, channel);
    }
    if (is_closed) chan_setup_buf_cstr(buf, STATUS_FIRST);
}

static void chan_setup_status_all(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t filter) {
    size_t before = buf->used;
    if (filter > 0u) {
        chan_setup_status_one(buf, facts, filter, true);
        return;
    }
    for (uint8_t channel = 1u; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        chan_setup_status_one(buf, facts, channel, false);
    }
    if (buf->used == before) chan_setup_put_no_channel(buf);
}

void chan_setup_do_status(chan_setup_run *run) {
    args_keys keys = {.names = CHAN_SETUP_STATUS_KEYS, .count = 1u};
    uint64_t raw_ch = 0u;
    uint8_t filter = 0u;
    args_rc got_ch;
    chan_setup_buf buf = {.data = run->scratch->reply_buf, .cap = CHAN_SETUP_REPLY_TEXT_MAX};
    chan_setup_audit_spec spec = {.outcome = CHANNELS_SETUP_OUTCOME_ALLOWED, .text = run->scratch->reply_buf};
    args_known(run->reader, &keys);
    got_ch = args_u64(run->reader, &CHAN_SETUP_STATUS_CHANNEL, &raw_ch);
    if (args_failing(run->reader) || (got_ch == ARGS_GIVEN && !core_narrow_u8(raw_ch, &filter))) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_INVALID, CHAN_SETUP_REASON_BAD_ARGS,
                               "Refused: channel must be between 1 and 16.\n");
        return;
    }
    chan_setup_status_put_first(&buf, &run->facts, filter);
    chan_setup_status_all(&buf, &run->facts, filter);
    buf.data[buf.used] = '\0';
    chan_setup_finish(run, &spec);
}
