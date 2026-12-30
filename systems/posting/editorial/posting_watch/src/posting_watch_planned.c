#include <string.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

_Static_assert(POSTING_WATCH_PLANNED_REASONS == GOES_OUT_WHYS + 1, "planned reasons cover every goes_out_why plus key unknown");
_Static_assert(POSTS_CAP < UINT16_MAX, "post slots and counts fit uint16_t");

enum { POSTING_WATCH_PLANNED_KEY_UNKNOWN = GOES_OUT_WHYS };

typedef struct planned_step {
    const char *todo;
    uint8_t step;
    uint8_t by_channel;
    uint8_t sends;
    uint8_t reserved[5];
} planned_step;

static const planned_step PLANNED_STEPS[POSTING_WATCH_PLANNED_REASONS] = {
    [GOES_OUT_DISABLED] = {"switch the channel on in its settings, or withdraw it", POSTING_ALERT_STEP_SHOW, 0u, POSTING_SENDS_NAMES_DISABLED, {0}},
    [GOES_OUT_OFF] = {"switch publishing on with switch_set, or withdraw it", POSTING_ALERT_STEP_SWITCH_SET, 1u, POSTING_SENDS_NAMES_OFF, {0}},
    [GOES_OUT_STOPPED] = {"switch the channel on again with switch_set, or withdraw it", POSTING_ALERT_STEP_SWITCH_SET, 1u, POSTING_SENDS, {0}},
    [GOES_OUT_QUIET_DAY] = {"withdraw it, or schedule it for a day that is not quiet", POSTING_ALERT_STEP_WITHDRAW, 0u, POSTING_SENDS, {0}},
    [GOES_OUT_PAUSED] = {"wait for the pause to end, or withdraw it", POSTING_ALERT_STEP_SHOW, 0u, POSTING_SENDS, {0}},
    [GOES_OUT_NO_YES] = {"look at it with show", POSTING_ALERT_STEP_SHOW, 0u, 0u, {0}},
    [GOES_OUT_TOO_LONG] = {"withdraw it, shorten the text with edit, then approve and schedule it", POSTING_ALERT_STEP_WITHDRAW, 0u, POSTING_SENDS, {0}},
    [GOES_OUT_NO_KEY] = {"put the key for this channel in place on the server", POSTING_ALERT_STEP_SHOW, 0u, POSTING_SENDS_NAMES_KEY, {0}},
    [GOES_OUT_AT_THE_DESK] = {"post it at the desk", POSTING_ALERT_STEP_SHOW, 0u, 0u, {0}},
    [GOES_OUT_NOT_ALLOWED] = {"withdraw it, change the text with edit, then approve and schedule it", POSTING_ALERT_STEP_WITHDRAW, 0u, POSTING_SENDS, {0}},
    [POSTING_WATCH_PLANNED_KEY_UNKNOWN] = {"check whether the key for this channel is set on the server", POSTING_ALERT_STEP_SHOW,
                                         0u, POSTING_SENDS_NAMES_KEY, {0}},
};

static uint8_t planned_byte(uint32_t value) {
    if (value > UINT8_MAX) return UINT8_MAX;
    return value & UINT8_MAX;
}

static uint16_t planned_short(uint32_t value) {
    if (value > UINT16_MAX) return UINT16_MAX;
    return value & UINT16_MAX;
}

static uint32_t planned_index(uint8_t channel, uint8_t reason) {
    return (uint32_t)(channel - 1u) * POSTING_WATCH_PLANNED_REASONS + reason;
}

static bool planned_entry_applies(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || entry->channel == 0u || entry->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (post_known_own_pub(&books, entry) != NULL || posting_rows_closed(facts, entry, NULL)) return false;
    if (post_known_missed_of(&books, entry) != NULL) return false;
    return !posting_watch_alerts_nowhere(facts, entry) && !posting_facts_alerts_held_back(facts, entry);
}

enum { PLANNED_ROOM = 256 };

static void planned_fill_answer(const posting_view_facts *facts, const posts_entry *entry,
                                char room[PLANNED_ROOM], stands_now_answer *out) {
    posting_view_buf buf = {.data = room, .cap = PLANNED_ROOM - 1u};
    const goes_out_facts goes = {.content = facts->content,
                                 .held = {.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc},
                                 .rules = facts->rules, .refuses = rules_refuse_text};
    const goes_out_plan plan = {.post_id = entry->post_id, .due_utc = entry->due_utc, .channel = entry->channel,
                                .is_quiet = posting_facts_waits_for_its_day(facts, entry) ? 1u : 0u};
    const stands_now_ask ask = {.facts = &goes, .plan = &plan, .for_schedule = true, .allow_own_pub = true};
    (void)stands_now_answer_of(&buf, &ask, out);
}

static bool planned_has_key_halt(const posting_alert_record *stop) {
    if (stop == NULL || stop->kind != POSTING_ALERT_CHANNEL_HALTED) return false;
    return stop->reason == POSTING_HALT_KEY_REFUSED || stop->reason == POSTING_HALT_NOT_CONFIGURED ||
           posting_halt_ends_by_itself(stop->reason);
}

static bool planned_is_suppressed(const posting_view_facts *facts, const posts_entry *entry, uint8_t reason) {
    const posting_alert_record *stop = posting_alerts_stop_of(facts->alerts, entry->channel);
    if (reason == GOES_OUT_STOPPED) return stop != NULL;
    if (reason == GOES_OUT_NO_KEY) return planned_has_key_halt(stop);
    if (reason == GOES_OUT_NO_YES) return posting_alerts_lost_of(facts->alerts, entry->post_id) != NULL;
    return false;
}

static bool planned_is_said_elsewhere(goes_out_why why) {
    return why == GOES_OUT_QUIET_DAY || why == GOES_OUT_BY_HAND || why == GOES_OUT_NO_PLACE || why == GOES_OUT_OLD_ONLINE ||
           why == GOES_OUT_HANDED_OVER;
}

static bool planned_is_held_there(const posting_view_facts *facts, uint8_t channel) {
    const change_held_facts held = {.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    return change_held_by_channel(&held, channel) != CHANGE_HELD_NOT ||
           (posting_facts_send_gate(facts, channel) & POSTING_SHUT_NO_KEY) != 0u;
}

static bool planned_reason_of(const posting_view_facts *facts, const posts_entry *entry,
                              const stands_now_answer *answer, uint8_t *out_reason) {
    if (answer->promise == GOES_OUT_SAY_GOES || answer->promise == GOES_OUT_SAY_UNCHECKED) return false;
    if (answer->promise == GOES_OUT_SAY_PLANNED) {
        *out_reason = POSTING_WATCH_PLANNED_KEY_UNKNOWN;
        return true;
    }
    if (planned_is_said_elsewhere(answer->why) && !(answer->why == GOES_OUT_QUIET_DAY && planned_is_held_there(facts, entry->channel))) return false;
    if (answer->why == GOES_OUT_NO_YES && posting_alerts_lost_of(facts->alerts, entry->post_id) != NULL) return false;
    *out_reason = planned_byte(answer->why);
    return true;
}

static bool planned_is_earlier(const posting_view_facts *facts, const posts_entry *cand, uint32_t current_slot) {
    const posts_entry *prev = &facts->posts->entries[current_slot];
    if (cand->due_utc != prev->due_utc) return cand->due_utc < prev->due_utc;
    return memcmp(cand->post_id, prev->post_id, EDITORIAL_ID_BYTES) < 0;
}

static void planned_record_group(const posting_watch_ctx *ctx, uint32_t slot, uint8_t reason) {
    const posting_view_facts *facts = &ctx->facts;
    const post_known_books books = posting_facts_books(facts);
    posting_watch_planned *planned = ctx->work.planned;
    const posts_entry *entry = &facts->posts->entries[slot];
    const uint32_t group = planned_index(entry->channel, reason);
    const uint16_t before = planned->count[group];
    planned->count[group] = planned_short(before + 1u);
    if (slot < UINT16_MAX && (before == 0u || planned_is_earlier(facts, entry, planned->leader[group]))) {
        planned->leader[group] = planned_short(slot);
    }
    if (planned_is_suppressed(facts, entry, reason)) return;
    planned->rank[group] = post_known_rank(&books, &facts->posts->entries[planned->leader[group]], facts->now_utc);
}

static void planned_reset(posting_watch_planned *planned) {
    for (uint32_t group = 0u; group < POSTING_WATCH_PLANNED_GROUPS; group++) {
        planned->rank[group] = POSTING_ORDER_HIDDEN;
        planned->count[group] = 0u;
        planned->leader[group] = 0u;
    }
}

uint32_t posting_watch_rank_planned(const posting_watch_ctx *ctx) {
    const posting_view_facts *facts = &ctx->facts;
    posting_watch_planned *planned = ctx->work.planned;
    uint32_t shown = 0u;
    planned_reset(planned);
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        stands_now_answer answer;
        uint8_t reason = 0u;
        if (!planned_entry_applies(facts, entry)) continue;
        planned_fill_answer(facts, entry, planned->words, &answer);
        if (!planned_reason_of(facts, entry, &answer, &reason)) continue;
        planned_record_group(ctx, slot, reason);
    }
    for (uint32_t group = 0u; group < POSTING_WATCH_PLANNED_GROUPS; group++) {
        shown += planned->rank[group] != POSTING_ORDER_HIDDEN ? 1u : 0u;
    }
    return shown;
}

bool posting_watch_planned_is_unknown(uint32_t group) {
    return (group % POSTING_WATCH_PLANNED_REASONS) == POSTING_WATCH_PLANNED_KEY_UNKNOWN;
}

posting_alert_step posting_watch_planned_step(uint32_t group) {
    const uint32_t reason = group % POSTING_WATCH_PLANNED_REASONS;
    return PLANNED_STEPS[reason].step;
}

static void planned_put_reason(posting_view_buf *buf, const posting_watch_ctx *ctx,
                               const posts_entry *entry, uint8_t reason) {
    stands_now_answer answer;
    if (reason == POSTING_WATCH_PLANNED_KEY_UNKNOWN) {
        posting_view_buf_cstr(buf, stands_now_key_unknown_words());
        return;
    }
    planned_fill_answer(&ctx->facts, entry, ctx->work.planned->words, &answer);
    if (answer.words.len > 0u) posting_view_buf_raw(buf, answer.words.ptr, answer.words.len);
    else posting_view_buf_cstr(buf, goes_out_words(reason));
}

static const char *planned_todo_of(const posting_view_facts *facts, const posts_entry *entry, uint8_t reason) {
    if (reason == GOES_OUT_QUIET_DAY) return posting_facts_quiet_step(facts, entry).todo;
    if ((reason == GOES_OUT_NOT_ALLOWED || reason == GOES_OUT_TOO_LONG) &&
        posting_facts_all_days_quiet(facts, entry)) {
        return posting_answer_lines_planned_all_quiet_todo(reason == GOES_OUT_TOO_LONG);
    }
    return PLANNED_STEPS[reason].todo != NULL ? PLANNED_STEPS[reason].todo : "look at it with show";
}

static uint8_t planned_sends_of(const posting_view_facts *facts, const posts_entry *entry, uint8_t reason) {
    if (reason == GOES_OUT_QUIET_DAY) return posting_facts_quiet_step(facts, entry).sends;
    if ((reason == GOES_OUT_NOT_ALLOWED || reason == GOES_OUT_TOO_LONG) && posting_facts_all_days_quiet(facts, entry)) return 0u;
    return PLANNED_STEPS[reason].sends;
}

static bool planned_asks_to_open(uint8_t reason) {
    return reason == GOES_OUT_DISABLED || reason == GOES_OUT_OFF || reason == GOES_OUT_STOPPED || reason == GOES_OUT_NO_KEY ||
           reason == POSTING_WATCH_PLANNED_KEY_UNKNOWN;
}

static void planned_put_action(posting_view_buf *buf, const posting_view_facts *facts,
                               const posts_entry *entry, uint8_t reason) {
    const planned_step *step = &PLANNED_STEPS[reason];
    posting_alert_step kind = step->step;
    if (planned_asks_to_open(reason) && posting_view_buf_put_read_step(buf)) return;
    const uint8_t *unread = posting_view_buf_unread(buf);
    if (unread != NULL && memcmp(entry->post_id, unread, EDITORIAL_ID_BYTES) == 0) buf->shut = 0u;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=",
                               kind != POSTING_ALERT_STEP_NONE ? posting_alerts_step_name(kind) : "show");
    if (step->by_channel != 0u) {
        posting_view_buf_cstr(buf, " channel=");
        posting_view_buf_u64(buf, entry->channel);
    } else {
        posting_view_buf_id(buf, " post_id=", entry->post_id);
    }
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, planned_todo_of(facts, entry, reason));
    posting_view_buf_put_shut(buf, planned_sends_of(facts, entry, reason));
}

void posting_watch_put_planned_alert(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t group) {
    const posting_watch_planned *planned = ctx->work.planned;
    const uint8_t reason = planned_byte(group % POSTING_WATCH_PLANNED_REASONS);
    const posts_entry *entry = &ctx->facts.posts->entries[planned->leader[group]];
    const bool unknown = reason == POSTING_WATCH_PLANNED_KEY_UNKNOWN;
    buf->shut = posting_facts_send_gate(&ctx->facts, entry->channel);
    posting_facts_mark_unread(buf, &ctx->facts, entry->channel);
    posting_view_buf_cstr(buf, unknown ? "alert kind=planned_key_unknown channel=" : "alert kind=planned_not_going channel=");
    posting_view_buf_u64(buf, entry->channel);
    posting_view_buf_cstr(buf, " severity=person reason=");
    planned_put_reason(buf, ctx, entry, reason);
    (void)posting_names_append_time(buf, &ctx->facts, entry->due_utc, " planned=");
    posting_view_buf_cstr(buf, " first_utc=");
    posting_view_buf_i64(buf, entry->due_utc);
    posting_view_buf_cstr(buf, " count=");
    posting_view_buf_u64(buf, planned->count[group]);
    planned_put_action(buf, &ctx->facts, entry, reason);
    posting_names_append_tail(buf, &ctx->facts, entry, " channel_name=");
    posting_view_buf_raw(buf, "\n", 1u);
}

uint32_t posting_watch_stopped_planned_count(const posting_watch_planned *planned,
                                             const posting_alert_record *record) {
    uint32_t count;
    if (record->channel == 0u || record->channel > EDITORIAL_CHANNELS_MAX) return 0u;
    count = planned->count[planned_index(record->channel, GOES_OUT_STOPPED)];
    if (planned_has_key_halt(record)) count += planned->count[planned_index(record->channel, GOES_OUT_NO_KEY)];
    return count;
}
