#include <string.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

_Static_assert(POSTING_WATCH_PLANNED_REASONS == GOES_OUT_WHYS + 1, "planned reasons cover every goes_out_why plus key unknown");
_Static_assert(POSTS_CAP < UINT16_MAX, "post slots and counts fit uint16_t");

enum { POSTING_WATCH_PLANNED_KEY_UNKNOWN = GOES_OUT_WHYS };

typedef struct planned_step {
    const char *action;
    const char *todo;
    uint8_t by_channel;
    uint8_t reserved[7];
} planned_step;

static const planned_step PLANNED_STEPS[POSTING_WATCH_PLANNED_REASONS] = {
    [GOES_OUT_DISABLED] = {"show", "switch the channel on in its settings, or withdraw it", 0u, {0}},
    [GOES_OUT_OFF] = {"switch_set", "switch publishing on with switch_set, or withdraw it", 1u, {0}},
    [GOES_OUT_STOPPED] = {"switch_set", "switch the channel on again with switch_set, or withdraw it", 1u, {0}},
    [GOES_OUT_PAUSED] = {"show", "wait for the pause to end, or withdraw it", 0u, {0}},
    [GOES_OUT_NO_YES] = {"show", "look at it with show", 0u, {0}},
    [GOES_OUT_TOO_LONG] = {"edit", "shorten the text with edit, then approve and schedule it", 0u, {0}},
    [GOES_OUT_NO_KEY] = {"show", "put the key for this channel in place on the server", 0u, {0}},
    [GOES_OUT_AT_THE_DESK] = {"show", "post it at the desk", 0u, {0}},
    [POSTING_WATCH_PLANNED_KEY_UNKNOWN] = {"show", "check whether the key for this channel is set on the server", 0u, {0}},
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
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || entry->channel == 0u || entry->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (posting_facts_own_pub(facts, entry) != NULL || posting_rows_closed(facts, entry, NULL)) return false;
    if (posting_view_missed(facts, entry) != NULL) return false;
    return !posting_watch_alerts_nowhere(facts, entry) && !posting_facts_alerts_held_back(facts, entry);
}

static void planned_fill_answer(const posting_view_facts *facts, const posts_entry *entry,
                                char room[256], stands_now_answer *out) {
    posting_view_buf buf = {.data = room, .cap = 255u};
    const goes_out_facts goes = {.content = facts->content,
                                 .held = {.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc}};
    const goes_out_plan plan = {.post_id = entry->post_id, .due_utc = entry->due_utc, .channel = entry->channel,
                                .is_quiet = posting_facts_waits_for_its_day(facts, entry) ? 1u : 0u};
    const stands_now_ask ask = {.facts = &goes, .plan = &plan, .for_schedule = true, .allow_own_pub = true};
    (void)stands_now_answer_of(&buf, &ask, out);
}

static bool planned_has_key_halt(const posting_alert_record *stop) {
    if (stop == NULL || stop->kind != POSTING_ALERT_CHANNEL_HALTED) return false;
    return stop->reason == POSTING_HALT_KEY_REFUSED || stop->reason == POSTING_HALT_NOT_CONFIGURED;
}

static bool planned_is_suppressed(const posting_view_facts *facts, const posts_entry *entry, uint8_t reason) {
    const posting_alert_record *stop = posting_alerts_stop_of(facts->alerts, entry->channel);
    if (reason == GOES_OUT_STOPPED) return stop != NULL;
    if (reason == GOES_OUT_NO_KEY) return planned_has_key_halt(stop);
    if (reason == GOES_OUT_NO_YES) return posting_alerts_lost_of(facts->alerts, entry->post_id) != NULL;
    return false;
}

static bool planned_reason_of(const posting_view_facts *facts, const posts_entry *entry,
                              const stands_now_answer *answer, uint8_t *out_reason) {
    if (answer->promise == GOES_OUT_SAY_GOES || answer->promise == GOES_OUT_SAY_UNCHECKED) return false;
    if (answer->promise == GOES_OUT_SAY_PLANNED) {
        *out_reason = POSTING_WATCH_PLANNED_KEY_UNKNOWN;
        return true;
    }
    if (answer->why == GOES_OUT_QUIET_DAY || answer->why == GOES_OUT_BY_HAND) return false;
    if (answer->why == GOES_OUT_NO_PLACE || answer->why == GOES_OUT_OLD_ONLINE) return false;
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
    const posts_entry *entry = &facts->posts->entries[slot];
    const uint32_t group = planned_index(entry->channel, reason);
    const uint16_t before = ctx->scratch->planned_count[group];
    ctx->scratch->planned_count[group] = planned_short(before + 1u);
    if (slot < UINT16_MAX && (before == 0u || planned_is_earlier(facts, entry, ctx->scratch->planned_leader[group]))) {
        ctx->scratch->planned_leader[group] = planned_short(slot);
    }
    if (planned_is_suppressed(facts, entry, reason)) return;
    ctx->scratch->planned_rank[group] = posting_names_rank(facts, &facts->posts->entries[ctx->scratch->planned_leader[group]],
                                                           facts->now_utc);
}

static void planned_reset(posting_watch_scratch *scratch) {
    for (uint32_t group = 0u; group < POSTING_WATCH_PLANNED_GROUPS; group++) {
        scratch->planned_rank[group] = POSTING_ORDER_HIDDEN;
        scratch->planned_count[group] = 0u;
        scratch->planned_leader[group] = 0u;
    }
}

uint32_t posting_watch_rank_planned(const posting_watch_ctx *ctx) {
    const posting_view_facts *facts = &ctx->facts;
    uint32_t shown = 0u;
    planned_reset(ctx->scratch);
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        stands_now_answer answer;
        uint8_t reason = 0u;
        if (!planned_entry_applies(facts, entry)) continue;
        planned_fill_answer(facts, entry, ctx->scratch->planned_words, &answer);
        if (!planned_reason_of(facts, entry, &answer, &reason)) continue;
        planned_record_group(ctx, slot, reason);
    }
    for (uint32_t group = 0u; group < POSTING_WATCH_PLANNED_GROUPS; group++) {
        shown += ctx->scratch->planned_rank[group] != POSTING_ORDER_HIDDEN ? 1u : 0u;
    }
    return shown;
}

void posting_watch_planned_next(const posting_watch_ctx *ctx, uint32_t first_slot,
                                const posting_order_key *cursor, posting_order_key *best) {
    for (uint32_t group = 0u; group < POSTING_WATCH_PLANNED_GROUPS; group++) {
        const uint32_t leader = ctx->scratch->planned_leader[group];
        const posts_entry *entry = &ctx->facts.posts->entries[leader];
        posting_order_key cand = {.rank = ctx->scratch->planned_rank[group], .stamp = -entry->due_utc * 1000000,
                                  .slot = first_slot + group, .kind = POSTING_ALERT_POST_MISSED, .active = 1u};
        if (cand.rank == POSTING_ORDER_HIDDEN) continue;
        memcpy(cand.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, best);
    }
}

static void planned_put_reason(posting_view_buf *buf, const posting_watch_ctx *ctx,
                               const posts_entry *entry, uint8_t reason) {
    stands_now_answer answer;
    if (reason == POSTING_WATCH_PLANNED_KEY_UNKNOWN) {
        posting_view_buf_cstr(buf, stands_now_key_unknown_words());
        return;
    }
    planned_fill_answer(&ctx->facts, entry, ctx->scratch->planned_words, &answer);
    if (answer.words.len > 0u) posting_view_buf_raw(buf, answer.words.ptr, answer.words.len);
    else posting_view_buf_cstr(buf, goes_out_words((goes_out_why)reason));
}

static void planned_put_action(posting_view_buf *buf, const posts_entry *entry, uint8_t reason) {
    const planned_step *step = &PLANNED_STEPS[reason];
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, step->action != NULL ? step->action : "show");
    if (step->by_channel != 0u) {
        posting_view_buf_cstr(buf, " channel=");
        posting_view_buf_u64(buf, entry->channel);
    } else {
        posting_view_buf_id(buf, " post_id=", entry->post_id);
    }
    posting_view_buf_cstr(buf, " do=");
    posting_view_buf_cstr(buf, step->todo != NULL ? step->todo : "look at it with show");
}

void posting_watch_put_planned_alert(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t group) {
    const uint8_t reason = planned_byte(group % POSTING_WATCH_PLANNED_REASONS);
    const posts_entry *entry = &ctx->facts.posts->entries[ctx->scratch->planned_leader[group]];
    const bool unknown = reason == POSTING_WATCH_PLANNED_KEY_UNKNOWN;
    posting_view_buf_cstr(buf, unknown ? "alert kind=planned_key_unknown channel=" : "alert kind=planned_not_going channel=");
    posting_view_buf_u64(buf, entry->channel);
    posting_view_buf_cstr(buf, " severity=person reason=");
    planned_put_reason(buf, ctx, entry, reason);
    (void)posting_names_append_time(buf, &ctx->facts, entry->due_utc, " planned=");
    posting_view_buf_cstr(buf, " first_utc=");
    posting_view_buf_i64(buf, entry->due_utc);
    posting_view_buf_cstr(buf, " count=");
    posting_view_buf_u64(buf, ctx->scratch->planned_count[group]);
    planned_put_action(buf, entry, reason);
    posting_names_append_tail(buf, &ctx->facts, entry, " channel_name=");
    posting_view_buf_raw(buf, "\n", 1u);
}

uint32_t posting_watch_stopped_planned_count(const posting_watch_scratch *scratch,
                                             const posting_alert_record *record) {
    uint32_t count;
    if (record->channel == 0u || record->channel > EDITORIAL_CHANNELS_MAX) return 0u;
    count = scratch->planned_count[planned_index(record->channel, GOES_OUT_STOPPED)];
    if (planned_has_key_halt(record)) count += scratch->planned_count[planned_index(record->channel, GOES_OUT_NO_KEY)];
    return count;
}
