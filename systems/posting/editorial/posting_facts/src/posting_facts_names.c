#include <string.h>

#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

static const rules_zone_set NAMES_UTC = {0};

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
    const post_known_books books = posting_facts_books(facts);
    bool is_test;
    if (entry == NULL) return;
    is_test = posting_route_account_of(&facts->content->places, entry->channel) == EDITORIAL_ACCOUNT_TEST &&
              !posting_content_by_hand(facts->content, entry->channel);
    posting_answer_lines_put_tail_parts(buf, channel_label, post_names_channel(facts->drafting, entry->channel),
                                        is_test);
    (void)posting_names_append_time(buf, facts, post_known_event_start(&books, entry), " date=");
    posting_view_buf_part(buf, POSTING_PART_OTHER, " title=");
    posting_view_buf_plain(buf, post_names_title(facts->content, entry).ptr, post_names_title(facts->content, entry).len);
}

void posting_names_append_show(posting_view_buf *buf, const posting_view_facts *facts,
                               const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    posting_lines_put_text(buf, "title: ", post_names_title(facts->content, entry));
    posting_view_buf_raw(buf, "\n", 1u);
    if (posting_names_append_time(buf, facts, post_known_event_start(&books, entry), "date: ")) posting_view_buf_raw(buf, "\n", 1u);
    posting_answer_lines_put_show_channel(buf, post_names_channel(facts->drafting, entry->channel));
}
