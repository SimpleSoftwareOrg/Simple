#include <string.h>

#include "lib/mod/notice/keep/src/notice_keep_inner.h"

static bool begins_step(const notice_keep_heard *heard, const ev_head *head) {
    if (head->cause == 0 || head->cause >= head->seq || head->cause < heard->least) return true;
    return head->cause <= heard->last && head->time_us != heard->time_us;
}

static uint32_t settled_before(const notice_keep_heard *heard, const ev_head *head, uint64_t number) {
    uint32_t settled = 0;
    if (begins_step(heard, head)) return heard->count;
    while (settled < heard->count && heard->requests[settled].seq < number) settled++;
    return settled;
}

static void forget(notice_keep_heard *heard, uint32_t settled) {
    uint32_t left = heard->count - settled;
    if (settled == 0) return;
    memmove(heard->requests, &heard->requests[settled], left * sizeof heard->requests[0]);
    memset(&heard->requests[left], 0, settled * sizeof heard->requests[0]);
    heard->count = left;
}

uint32_t notice_keep_settled(const notice_keep_heard *heard, const ev_head *head) {
    return settled_before(heard, head, head->cause);
}

void notice_keep_settle(notice_keep_heard *heard, const ev_head *head) {
    forget(heard, settled_before(heard, head, head->cause));
}

void notice_keep_settle_with(notice_keep_heard *heard, const ev_head *head) {
    forget(heard, settled_before(heard, head, head->cause + 1));
}

void notice_keep_settle_all(notice_keep_heard *heard) {
    forget(heard, heard->count);
}

notice_keep_request *notice_keep_next_request(notice_keep_heard *heard, const ev_head *head) {
    notice_keep_request *request = NULL;
    notice_keep_settle(heard, head);
    heard->least = begins_step(heard, head) ? head->seq : head->cause;
    heard->last = head->seq;
    heard->time_us = head->time_us;
    if (heard->count >= NOTICE_KEEP_IN_ONE_STEP) return NULL;
    request = &heard->requests[heard->count];
    heard->count++;
    request->seq = head->seq;
    return request;
}

const notice_keep_request *notice_keep_request_of(const notice_keep_heard *heard, uint64_t number) {
    for (uint32_t index = 0; index < heard->count; index++) {
        if (heard->requests[index].seq == number) return &heard->requests[index];
    }
    return NULL;
}
