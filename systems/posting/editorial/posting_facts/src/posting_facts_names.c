#include <string.h>

#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static int64_t names_start_utc(const posting_view_facts *facts, const posts_entry *entry) {
    const posting_content_event *event = posting_lines_event(facts->content, entry->event_id);
    if (event != NULL && event->has_core != 0) return event->start_utc;
    return entry->event_start_utc;
}

static const rules_zone_set NAMES_UTC = {0};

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

void posting_names_append_tail(posting_view_buf *buf, const posting_view_facts *facts,
                                   const posts_entry *entry, const char *channel_label) {
    core_str_t channel;
    posting_part channel_part;
    if (entry == NULL) return;
    channel = post_names_channel(facts->drafting, entry->channel);
    channel_part = strcmp(channel_label, " channel=") == 0 ? POSTING_PART_CHANNEL : POSTING_PART_OTHER;
    if (channel.len > 0) {
        posting_view_buf_part(buf, channel_part, channel_label);
        posting_view_buf_plain(buf, channel.ptr, channel.len);
    }
    if (posting_route_account_of(&facts->content->places, entry->channel) == EDITORIAL_ACCOUNT_TEST) {
        posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, " bot=", "TEST");
    }
    posting_view_buf_part_end(buf);
    (void)posting_names_append_time(buf, facts, names_start_utc(facts, entry), " date=");
    posting_view_buf_part(buf, POSTING_PART_OTHER, " title=");
    posting_view_buf_plain(buf, post_names_title(facts->content, entry).ptr, post_names_title(facts->content, entry).len);
}

void posting_names_append_show(posting_view_buf *buf, const posting_view_facts *facts,
                                    const posts_entry *entry) {
    core_str_t channel = post_names_channel(facts->drafting, entry->channel);
    posting_lines_put_text(buf, "title: ", post_names_title(facts->content, entry));
    posting_view_buf_raw(buf, "\n", 1u);
    if (posting_names_append_time(buf, facts, names_start_utc(facts, entry), "date: ")) posting_view_buf_raw(buf, "\n", 1u);
    if (channel.len == 0) return;
    posting_lines_put_text(buf, "channel_name: ", channel);
    posting_view_buf_raw(buf, "\n", 1u);
}
