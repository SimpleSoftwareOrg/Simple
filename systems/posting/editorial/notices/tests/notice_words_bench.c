#include "systems/posting/editorial/notices/tests/notice_words_bench.h"

#include <stdlib.h>
#include <string.h>

void notice_bench_open(notice_words_bench *bench) {
    drafting_channel *channel;
    if (!posting_view_bench_open(&bench->tool)) abort();
    memset(&bench->list, 0, sizeof bench->list);
    channel = &posting_view_bench_drafting()->channels[0];
    *channel = (drafting_channel){.channel = NOTICE_BENCH_CHANNEL, .used = 1u, .name_bytes = 6u};
    memcpy(channel->name, "test_a", 6u);
    posting_view_bench_rules()->zone_set = 1u;
}

void notice_bench_clear(notice_words_bench *bench) {
    for (uint32_t place = 0u; place < bench->list.count; place++) posting_view_bench_alerts()->records[place].active = 0u;
    memset(&bench->list, 0, sizeof bench->list);
    posting_view_bench_posts()->count = 0u;
}

posting_view_facts notice_bench_facts(void) {
    return (posting_view_facts){.alerts = posting_view_bench_alerts(), .content = posting_view_bench_content(),
                                .posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .rules = posting_view_bench_rules(),
                                .follow = posting_view_bench_follow(), .marks = posting_view_bench_marks(),
                                .now_utc = posting_view_utc(POSTING_VIEW_BENCH_BASE_US)};
}

posting_content_event *notice_bench_event(uint32_t num, const char *title) {
    posting_content_event *event = &posting_view_bench_content()->events[num];
    size_t len = strlen(title);
    *event = (posting_content_event){.used = 1u, .has_core = 1u, .has_name = 1u, .status = POSTING_CONTENT_STATUS_PUBLISHED,
                                     .start_utc = NOTICE_BENCH_START_S, .end_utc = NOTICE_BENCH_START_S + 3600};
    if (len > sizeof event->name) len = sizeof event->name;
    memcpy(event->name, title, len);
    memcpy(&event->name_len, &len, sizeof event->name_len);
    posting_view_bench_id(event->event_id, 0x20u, num);
    return event;
}

posting_alert_record *notice_bench_add(notice_words_bench *bench, uint32_t num, uint8_t kind, uint8_t reason) {
    posting_view_bench_post_spec post = {.num = num, .channel = NOTICE_BENCH_CHANNEL, .state = EDITORIAL_POST_STALE_STATE,
                                         .text = "words of a post", .stamp_us = POSTING_VIEW_BENCH_BASE_US,
                                         .event_start_utc = NOTICE_BENCH_START_S};
    uint32_t place = bench->list.count % POSTING_ALERTS_CAP;
    posting_alert_record *record = &posting_view_bench_alerts()->records[place];
    posting_view_bench_seed_post(&post);
    *record = (posting_alert_record){.first_us = POSTING_VIEW_BENCH_BASE_US, .last_us = POSTING_VIEW_BENCH_BASE_US,
                                     .count = 1u, .channel = NOTICE_BENCH_CHANNEL, .kind = kind, .reason = reason,
                                     .severity = POSTING_ALERT_SEVERITY_PERSON, .active = 1u, .site_id = 3u};
    posting_view_bench_id(record->post_id, 0x10u, num);
    posting_view_bench_id(record->subject, 0x30u, num);
    memcpy(&bench->list.slots[place], &place, sizeof bench->list.slots[place]);
    bench->list.count += 1u;
    bench->list.open_total += 1u;
    return record;
}

const char *notice_bench_step(notice_words_bench *bench, const posting_alert_record *record) {
    posting_view_facts facts = notice_bench_facts();
    posting_view_buf buf = {.data = bench->text, .cap = sizeof bench->text - 1u};
    posting_approve_reset(&bench->approve_ask);
    facts.approve_ask = &bench->approve_ask;
    memset(bench->text, 0, sizeof bench->text);
    notice_words_put_step(&buf, &facts, record);
    bench->text[buf.used] = '\0';
    return bench->text;
}

const char *notice_bench_write(notice_words_bench *bench) {
    posting_view_facts facts = notice_bench_facts();
    posting_view_buf buf = {.data = bench->text, .cap = NOTICE_WORDS_TEXT_MAX};
    posting_approve_reset(&bench->approve_ask);
    facts.approve_ask = &bench->approve_ask;
    memset(bench->text, 0, sizeof bench->text);
    notice_words_write(&buf, &facts, &bench->list, &bench->room);
    bench->text[buf.used] = '\0';
    return buf.overflow ? "overflow" : bench->text;
}

const char *notice_bench_tool(notice_words_bench *bench) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = POSTING_TOOL_ALERTS, .outcome = 1, .count = 16u};
    if (posting_view_bench_render(&bench->tool, &ans, NULL, 0) != EVTEST_OK) abort();
    return bench->tool.rendered;
}
