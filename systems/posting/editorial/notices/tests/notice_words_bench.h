#ifndef SYSTEMS_POSTING_EDITORIAL_NOTICES_TESTS_NOTICE_WORDS_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_NOTICES_TESTS_NOTICE_WORDS_BENCH_H

#include "systems/posting/editorial/notices/notice_words.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { NOTICE_BENCH_CHANNEL = 2, NOTICE_BENCH_START_S = 1801000000, NOTICE_BENCH_TEXT = 4096 };

typedef struct notice_words_bench {
    posting_view_bench tool;
    notice_words_room room;
    notice_words_list list;
    posting_approve_ask approve_ask;
    char text[NOTICE_BENCH_TEXT];
} notice_words_bench;

void notice_bench_open(notice_words_bench *bench);
void notice_bench_clear(notice_words_bench *bench);
__attribute__((warn_unused_result)) posting_view_facts notice_bench_facts(void);
__attribute__((warn_unused_result)) posting_alert_record *notice_bench_add(notice_words_bench *bench, uint32_t num, uint8_t kind, uint8_t reason);
__attribute__((warn_unused_result)) posting_content_event *notice_bench_event(uint32_t num, const char *title);
__attribute__((warn_unused_result)) const char *notice_bench_step(notice_words_bench *bench, const posting_alert_record *record);
__attribute__((warn_unused_result)) const char *notice_bench_write(notice_words_bench *bench);
__attribute__((warn_unused_result)) const char *notice_bench_tool(notice_words_bench *bench);

#endif
