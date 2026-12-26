#include <stddef.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/src/nodeplace_internal.h"

enum { MICROSECONDS = 1000 };

uint64_t nodeplace_waited_ms(const nodeplace_request *request, uint64_t job) {
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        const nodeplace_arrival *arrival = &request->arrivals->rows[index];
        if (arrival->job != job) continue;
        if (arrival->time_us == INT64_MIN || request->now_us <= arrival->time_us) return 0;
        return ((uint64_t)request->now_us - (uint64_t)arrival->time_us) / MICROSECONDS;
    }
    return 0;
}

static uint32_t short_wait_ms(const nodeplace_request *request, uint64_t job) {
    uint64_t waited = nodeplace_waited_ms(request, job);
    if (waited > UINT32_MAX) return UINT32_MAX;
    return waited & UINT32_MAX;
}

uint32_t nodeplace_queue_fill(const nodeplace_request *request) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        const nodebook_job *job = &request->book->jobs[index];
        if (job->phase != NODEBOOK_JOB_OPEN) continue;
        request->jobs[count] = (nodeplace_job){.number = job->number, .processor_ms = job->processor_ms,
                                               .waited_ms = short_wait_ms(request, job->number)};
        count++;
    }
    return count;
}

const nodebook_job *nodeplace_queue_take(const nodeplace_request *request, uint32_t *count) {
    nodeplace_job *jobs = request->jobs;
    uint32_t next = 0;
    uint64_t number;
    if (*count == 0) return NULL;
    for (uint32_t index = 1; index < *count; index++) {
        if (request->before(&jobs[index], &jobs[next])) next = index;
    }
    number = jobs[next].number;
    *count -= 1u;
    jobs[next] = jobs[*count];
    return nodebook_find_job(request->book, number);
}
