#ifndef SYSTEMS_POSTING_EDITORIAL_NOTICES_NOTICE_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_NOTICES_NOTICE_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"

enum {
    NOTICE_WORDS_LINES_MAX = 5,
    NOTICE_WORDS_TITLE_CHARS = 40,
    NOTICE_WORDS_TEXT_MAX = 1200,
    NOTICE_WORDS_END_ROOM = 96,
    NOTICE_WORDS_PART_MAX = 1024
};

typedef struct notice_words_list {
    uint16_t slots[POSTING_ALERTS_CAP];
    uint32_t count;
    uint32_t open_total;
    uint32_t unsure;
} notice_words_list;

typedef struct notice_words_group {
    int64_t first_start;
    uint32_t sum;
    uint32_t count;
    uint32_t waiting;
    uint16_t slot;
    uint8_t rank;
    uint8_t used;
    uint8_t is_line;
    uint8_t reserved[7];
} notice_words_group;

typedef struct notice_words_room {
    notice_words_group groups[POSTING_ALERTS_CAP];
    uint32_t group_count;
    uint32_t reserved;
    char part[NOTICE_WORDS_PART_MAX];
} notice_words_room;

__attribute__((warn_unused_result)) int64_t notice_words_start(const posting_view_facts *facts, const posting_alert_record *record);
void notice_words_put_title(posting_view_buf *buf, const posting_content_event *event);
void notice_words_put_place(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void notice_words_put_time(posting_view_buf *buf, const posting_view_facts *facts, int64_t utc);
void notice_words_put_channel(posting_view_buf *buf, const posting_view_facts *facts, uint8_t channel);
void notice_words_put_what(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void notice_words_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void notice_words_put_planned(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void notice_words_put_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void notice_words_write(posting_view_buf *buf, const posting_view_facts *facts, const notice_words_list *list,
                        notice_words_room *room);

#endif
