#ifndef LIB_MOD_NOTICE_KEEP_SRC_NOTICE_KEEP_INNER_H
#define LIB_MOD_NOTICE_KEEP_SRC_NOTICE_KEEP_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/notice/keep/notice_keep.h"
#include "lib/rt/evcontract/evcontract.h"

typedef enum { NOTICE_KEEP_HEARD_NEW = 0, NOTICE_KEEP_HEARD_LATE, NOTICE_KEEP_HEARD_AGAIN } notice_keep_verdict;

typedef struct notice_keep_ask {
    const notice_raise *raise;
    const notice_over *over;
    ev_bytes tail;
    uint8_t heard;
} notice_keep_ask;

typedef struct notice_keep_job {
    const notice_keep_table *table;
    notice_book *book;
    ev_out *out;
    ev_head head;
    uint32_t now_s;
    uint8_t system;
} notice_keep_job;

__attribute__((warn_unused_result)) uint32_t notice_keep_now(const notice_book *book, const ev_head *head);
__attribute__((warn_unused_result)) uint32_t notice_keep_age(uint32_t now_s, uint32_t then_s);
__attribute__((warn_unused_result)) bool notice_keep_is_old_news(const notice_row *row, uint32_t now_s);
__attribute__((warn_unused_result)) bool notice_keep_holds_place(const notice_row *row, uint32_t now_s);
__attribute__((warn_unused_result)) uint32_t notice_keep_held(const notice_book *book, uint16_t full_kind, uint32_t now_s);
__attribute__((warn_unused_result)) uint32_t notice_keep_oldest_news(const notice_book *book, uint32_t now_s);
__attribute__((warn_unused_result)) uint32_t notice_keep_next_place(const notice_book *book);
void notice_keep_drop_over(notice_book *book, uint32_t now_s, uint64_t but_number);

__attribute__((warn_unused_result)) uint8_t notice_keep_judge_raise(const notice_keep_heard *heard, const notice_raise *raise);
__attribute__((warn_unused_result)) uint8_t notice_keep_judge_over(const notice_keep_heard *heard, const notice_over *over);
__attribute__((warn_unused_result)) bool notice_keep_ended_past_room(const notice_keep_heard *heard, const notice_over *over);

__attribute__((warn_unused_result)) uint32_t notice_keep_settled(const notice_keep_heard *heard, const ev_head *head);
void notice_keep_settle(notice_keep_heard *heard, const ev_head *head);
void notice_keep_settle_with(notice_keep_heard *heard, const ev_head *head);
void notice_keep_settle_all(notice_keep_heard *heard);
__attribute__((warn_unused_result)) notice_keep_request *notice_keep_next_request(notice_keep_heard *heard, const ev_head *head);
__attribute__((warn_unused_result)) const notice_keep_request *notice_keep_request_of(const notice_keep_heard *heard, uint64_t number);

__attribute__((warn_unused_result)) const noticerule_row *notice_keep_rule(const notice_keep_table *table, uint16_t kind);
__attribute__((warn_unused_result)) uint8_t notice_keep_fault(const noticerule_row *rule, const notice_raise *raise, ev_bytes tail);

void notice_keep_take(notice_keep_job *job, const notice_keep_ask *ask);
void notice_keep_refuse(notice_keep_job *job, const notice_raise *raise, uint8_t reason);

#endif
