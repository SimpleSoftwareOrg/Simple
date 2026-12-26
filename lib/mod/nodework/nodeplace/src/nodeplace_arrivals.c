#include <stddef.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/src/nodeplace_glue.h"

static nodeplace_arrival *row_of(nodeplace_arrivals *arrivals, uint64_t job) {
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        if (arrivals->rows[index].job == job) return &arrivals->rows[index];
    }
    return NULL;
}

static void forget(nodeplace_arrivals *arrivals, uint64_t job) {
    nodeplace_arrival *row = row_of(arrivals, job);
    if (row != NULL) *row = (nodeplace_arrival){0};
}

void nodeplace_arrivals_on_job_wanted(nodeplace_arrivals *arrivals, const ev_head *head, const nodework_job_wanted *event) {
    nodeplace_arrival *row = row_of(arrivals, 0);
    (void)event;
    if (row != NULL) *row = (nodeplace_arrival){.job = head->seq, .time_us = head->time_us};
}

void nodeplace_arrivals_on_ended(nodeplace_arrivals *arrivals, const ev_head *head, const nodework_ended *event) {
    (void)head;
    if (event->is_result != 0) forget(arrivals, event->job);
}

void nodeplace_arrivals_on_job_dropped(nodeplace_arrivals *arrivals, const ev_head *head, const nodework_job_dropped *event) {
    (void)head;
    forget(arrivals, event->job);
}
