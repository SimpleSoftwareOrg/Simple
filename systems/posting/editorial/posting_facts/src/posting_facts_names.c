#include <string.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static int64_t names_start_utc(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_content_event *event = posting_lines_event(facts->content, entry->event_id);
    if (event != NULL && event->has_core != 0) return event->start_utc;
    return entry->event_start_utc;
}

static const rules_zone_set NAMES_UTC = {0};

static core_str_t names_channel(const posting_view_facts *facts, uint8_t channel) {
    for (uint32_t slot = 0; slot < DRAFTING_CHANNELS_CAP; slot++) {
        const drafting_channel *found = &facts->drafting->channels[slot];
        if (found->used == 0 || found->channel != channel) continue;
        if (found->name_bytes > EDITORIAL_CHANNEL_NAME_MAX) break;
        return (core_str_t){found->name, found->name_bytes};
    }
    return (core_str_t){NULL, 0};
}

static core_str_t names_title(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_lines_named post = {.event_id = entry->event_id, .is_withdrawn = entry->state == EDITORIAL_POST_WITHDRAWN_STATE ? 1u : 0u,
                                      .reason = entry->reason, .origin = entry->origin};
    return posting_lines_title(facts->content, &post);
}

int64_t posting_names_rank(const posting_view_facts *facts, const posts_entry *entry, int64_t now_utc) {
    const posting_content_event *event;
    posting_order_event span;
    if (entry == NULL) return POSTING_ORDER_UNDATED;
    span.start_utc = names_start_utc(facts, entry);
    event = posting_lines_event(facts->content, entry->event_id);
    span.end_utc = event != NULL && event->has_core != 0 ? event->end_utc : span.start_utc;
    if (posting_phase_never_starts(entry->event_id)) span.end_utc = INT64_MAX;
    return posting_order_rank(span, now_utc);
}

uint8_t posting_names_phase(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_content_event *event = posting_lines_event(facts->content, entry->event_id);
    if (event == NULL || event->has_core == 0) {
        return posting_phase_of(posting_phase_start_of(entry->event_id, entry->event_start_utc), 0, facts->now_utc);
    }
    return posting_phase_of(event->start_utc, event->end_utc, facts->now_utc);
}

bool posting_names_append_time(posting_view_buf *buf, const posting_view_facts *facts, int64_t utc,
                               const char *label) {
    rules_local_time when;
    bool local = facts->rules->zone_set != 0;
    if (utc <= 0) return false;
    if (!rules_utc_to_local(local ? &facts->rules->zone : &NAMES_UTC, utc, &when)) return false;
    posting_view_buf_cstr(buf, label);
    posting_view_buf_day(buf, when.year, when.month, when.day);
    posting_view_buf_clock(buf, when.hour, when.minute);
    if (!local) posting_view_buf_raw(buf, "Z", 1u);
    return true;
}

static void names_text(posting_view_buf *buf, const char *label, core_str_t value) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_plain(buf, value.ptr, value.len);
}

void posting_names_append_tail(posting_view_buf *buf, const posting_view_facts *facts,
                                   const posts_entry *entry, const char *channel_label) {
    core_str_t channel;
    if (entry == NULL) return;
    channel = names_channel(facts, entry->channel);
    if (channel.len > 0) names_text(buf, channel_label, channel);
    if (posting_route_account_of(&facts->content->places, entry->channel) == EDITORIAL_ACCOUNT_TEST) posting_view_buf_cstr(buf, " bot=TEST");
    (void)posting_names_append_time(buf, facts, names_start_utc(facts, entry), " date=");
    names_text(buf, " title=", names_title(facts, entry));
}

void posting_names_append_show(posting_view_buf *buf, const posting_view_facts *facts,
                                    const posts_entry *entry) {
    core_str_t channel = names_channel(facts, entry->channel);
    names_text(buf, "title: ", names_title(facts, entry));
    posting_view_buf_raw(buf, "\n", 1u);
    if (posting_names_append_time(buf, facts, names_start_utc(facts, entry), "date: ")) posting_view_buf_raw(buf, "\n", 1u);
    if (channel.len == 0) return;
    names_text(buf, "channel_name: ", channel);
    posting_view_buf_raw(buf, "\n", 1u);
}
