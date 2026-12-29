#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/notices/src/notices_internal.h"

typedef struct sending {
    const notices_facts *facts;
    notices_scratch *room;
    ev_out *out;
    uint8_t is_daily;
    uint8_t reserved[7];
} sending;

static const char FIRST_TEXT[] = "Simple will write here from now on. If this is not your staff group, switch it off.";

_Static_assert(sizeof FIRST_TEXT <= NOTICES_FIRST_BYTES, "the first message fits the room that the header promises");

const char *notices_first_text(void) {
    return FIRST_TEXT;
}

static uint16_t small_count(size_t value) {
    uint16_t small = UINT16_MAX;
    if (value < UINT16_MAX) memcpy(&small, &value, sizeof small);
    return small;
}

static bool send_told(const sending *item, uint32_t number) {
    uint32_t count = notices_rows(item->facts, &item->room->list, item->room->rows);
    const editorial_notices_told told = {.number = number, .count = small_count(count)};
    uint32_t bytes = told.count * EDITORIAL_NOTICES_ROW_BYTES;
    unsigned char *tail = notices_emit_notices_told(item->out, &told, bytes);
    if (tail == NULL) return false;
    memcpy(tail, item->room->rows, bytes);
    ev_commit(item->out);
    return true;
}

static bool send_text(const sending *item, uint32_t number) {
    posting_view_buf text = {.data = item->room->text, .cap = sizeof item->room->text};
    posting_view_facts words = item->facts->words;
    notices_moment now = notices_now(item->facts);
    editorial_notice_wanted wanted = {.number = number, .local_day = now.local_day, .is_daily = item->is_daily};
    unsigned char *tail;
    posting_approve_reset(&item->room->approve_ask);
    words.approve_ask = &item->room->approve_ask;
    notice_words_write(&text, &words, &item->room->list, &item->room->room);
    wanted.alerts = small_count(item->room->list.count);
    wanted.text_bytes = small_count(text.used <= sizeof item->room->text ? text.used : 0u);
    tail = notices_emit_notice_wanted(item->out, &wanted, wanted.text_bytes);
    if (tail == NULL) return false;
    memcpy(tail, item->room->text, wanted.text_bytes);
    ev_commit(item->out);
    return true;
}

static bool send_notice(const notices_facts *facts, uint8_t is_daily, ev_out *out) {
    uint32_t bytes = 0u;
    sending item = {.facts = facts, .room = ev_scratch(out, &bytes), .out = out, .is_daily = is_daily};
    uint32_t number = facts->state->number + 1u;
    if (item.room == NULL || bytes < sizeof *item.room) return false;
    notices_pick(facts, is_daily != 0 ? NOTICES_CLASS_DAILY : NOTICES_CLASS_AT_ONCE, &item.room->list);
    if (item.room->list.count == 0u && item.room->list.unsure == 0u) return false;
    return send_told(&item, number) && send_text(&item, number);
}

static bool send_first(const notices_facts *facts, ev_out *out) {
    editorial_notice_wanted wanted = {.number = facts->state->number + 1u, .local_day = notices_now(facts).local_day, .is_first = 1u,
                                      .text_bytes = sizeof FIRST_TEXT - 1u};
    unsigned char *tail = notices_emit_notice_wanted(out, &wanted, wanted.text_bytes);
    if (tail == NULL) return false;
    memcpy(tail, FIRST_TEXT, wanted.text_bytes);
    ev_commit(out);
    return true;
}

static bool send_planned(const notices_facts *facts, const notices_plan *plan, ev_out *out) {
    return plan->is_first != 0 ? send_first(facts, out) : send_notice(facts, plan->is_daily, out);
}

static bool load(const ev_view *view, const ev_head *head, notices_facts *facts) {
    facts->words = (posting_view_facts){.alerts = notices_read_alerts(view), .content = notices_read_content(view),
                                        .posts = notices_read_posts(view), .pubs = notices_read_pubs(view),
                                        .drafting = notices_read_drafting(view), .rules = notices_read_rules(view),
                                        .follow = notices_read_follow(view), .marks = notices_read_marks(view)};
    facts->access = notices_read_access(view);
    facts->state = notices_read_notices(view);
    facts->now_us = ev_time_known(head) ? head->time_us : 0;
    facts->words.now_utc = posting_view_utc(facts->now_us);
    return notices_ready(facts);
}

static bool comes_on(const ev_view *view, ev_out *out) {
    const notices_state *state = notices_read_notices(view);
    editorial_notices_set again;
    if (state == NULL || state->comes_back != NOTICES_COMES_NOW || state->settings.enabled != 0u) return false;
    again = state->settings;
    again.enabled = 1u;
    again.person = 0u;
    return notices_emit_notices_set(out, &again);
}

void notices_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    notices_facts facts;
    notices_plan plan;
    uint32_t wait_s;
    if (comes_on(view, out)) return;
    if (!load(view, head, &facts) || facts.state->settings.enabled == 0) return;
    plan = notices_plan_of(&facts);
    wait_s = plan.wait_s != 0u ? plan.wait_s : CLOCKWAKE_DATA_MAX_S;
    if (plan.is_due != 0 && send_planned(&facts, &plan, out)) wait_s = NOTICES_GAP_S;
    clockwake_after_tick(out, EDITORIAL_CLOCK_WAKE, clockwake_data(wait_s, ev_time_known(head)), event);
}
