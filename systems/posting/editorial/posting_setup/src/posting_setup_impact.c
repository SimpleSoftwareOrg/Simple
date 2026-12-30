#include <string.h>

#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"
#include "systems/posting/shared/posting_book/posting_book.h"

enum { IMPACT_TIME_ROOM = 32 };

typedef struct posting_setup_impact_hit {
    uint32_t count;
    const posts_entry *first;
    int64_t first_due_utc;
} posting_setup_impact_hit;

typedef struct posting_setup_impact_sum {
    posting_setup_impact_hit held;
    posting_setup_impact_hit online;
} posting_setup_impact_sum;

static bool posting_setup_impact_breaks(const posting_setup_facts *facts, const rules_state *after,
                                        const posts_entry *entry) {
    core_str_t text = posts_text_of(facts->posts, entry->post_id);
    rules_post_text_req request;
    rules_text_answer before_ans;
    rules_text_answer after_ans;
    if (text.ptr == NULL) return false;
    request = (rules_post_text_req){.bytes = (const uint8_t *)text.ptr, .length = text.len, .channel = entry->channel};
    rules_check_post_text(facts->rules, &request, &before_ans);
    if (before_ans.allowed != 1u) return false;
    rules_check_post_text(after, &request, &after_ans);
    return after_ans.allowed != 1u;
}

static bool posting_setup_impact_is_online(const posting_content_state *content, const posts_entry *entry) {
    const posting_book_pub *pub = posting_book_online(content->pubs, entry->post_id);
    return pub != NULL && pub->revision == entry->revision;
}

static bool posting_setup_impact_is_planned(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static void posting_setup_impact_note(posting_setup_impact_hit *hit, const posts_entry *entry, int64_t due_utc) {
    if (hit->count == 0u) {
        hit->first = entry;
        hit->first_due_utc = due_utc;
    }
    hit->count += 1u;
}

static int64_t posting_setup_impact_due(const posting_setup_facts *facts, const posts_entry *entry) {
    int64_t due_utc = 0;
    if (facts->schedule != NULL && schedule_due_utc(facts->schedule, entry->post_id, &due_utc)) {
        return due_utc;
    }
    return entry->due_utc;
}

static void posting_setup_impact_scan(const posting_setup_facts *facts, const rules_state *after,
                                      uint8_t channel, posting_setup_impact_sum *sum) {
    uint32_t count = facts->posts->count > POSTS_CAP ? POSTS_CAP : facts->posts->count;
    for (uint32_t slot = 0u; slot < count; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        bool is_online;
        if (entry->state == 0u || (channel != 0u && entry->channel != channel)) continue;
        is_online = posting_setup_impact_is_online(facts->content, entry);
        if (!is_online && !posting_setup_impact_is_planned(entry)) continue;
        if (!posting_setup_impact_breaks(facts, after, entry)) continue;
        if (is_online) posting_setup_impact_note(&sum->online, entry, 0);
        else posting_setup_impact_note(&sum->held, entry, posting_setup_impact_due(facts, entry));
    }
}

static posting_answer_lines_impact posting_setup_impact_info(const posting_setup_facts *facts,
                                                             const posting_setup_impact_hit *hit, core_str_t when) {
    if (hit->count == 0u || hit->first == NULL) return (posting_answer_lines_impact){0};
    return (posting_answer_lines_impact){.count = hit->count, .channel = hit->first->channel,
                                         .post_id = hit->first->post_id,
                                         .channel_name = post_names_channel(facts->drafting, hit->first->channel),
                                         .when = when};
}

static core_str_t posting_setup_impact_when(const rules_state *after, int64_t due_utc, char room[IMPACT_TIME_ROOM]) {
    posting_view_buf time_buf = {.data = room, .cap = IMPACT_TIME_ROOM};
    if (due_utc <= 0) return core_str_from_cstr("no time");
    posting_setup_switch_put_time(&time_buf, after, due_utc);
    return (core_str_t){.ptr = time_buf.data, .len = time_buf.used};
}

void posting_setup_impact_put(posting_view_buf *buf, const posting_setup_facts *facts, const rules_state *after,
                              uint8_t channel) {
    posting_setup_impact_sum sum = {0};
    char time_room[IMPACT_TIME_ROOM];
    posting_answer_lines_impact held_info;
    posting_answer_lines_impact online_info;
    if (buf == NULL || facts == NULL || after == NULL || facts->rules == NULL || facts->posts == NULL ||
        facts->content == NULL) return;
    posting_setup_impact_scan(facts, after, channel, &sum);
    held_info = posting_setup_impact_info(facts, &sum.held,
                                          posting_setup_impact_when(after, sum.held.first_due_utc, time_room));
    online_info = posting_setup_impact_info(facts, &sum.online, (core_str_t){0});
    posting_answer_lines_held_by_it(buf, &held_info);
    posting_answer_lines_online_with_it(buf, &online_info);
}
